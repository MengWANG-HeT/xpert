#pragma once

/**
 * @brief xpert 贝叶斯引擎：后验更新（adapt = alpha[cell, bin] += 1，level-1）。
 *
 * 逐字段对齐参考实现 `washing_inference.update`：
 * - 门控哨兵（user_value == else_value）不记账；
 * - m0_alpha[k] 无条件 +1，alpha[cell,k] 在 cell 可定位时 +1；
 * - 观测缺失 → 不进 alpha（只进 m0）；上游维用 user_value 点值定位（非边缘化）；
 * - 结构约束矛盾（prewash↔soak、dry↔dry_temp/dry_minutes）→ 拒绝整次。
 *
 * 仅更新内存中的当前后验；was_modified 由上层统计（确认偏置可观测）。
 *
 * @since 0.1
 */

#include <cstdint>
#include <string>
#include <vector>

#include "xpert/core/error.hpp"
#include "xpert/engine/bayes/infer.hpp"
#include "xpert/engine/bayes/model.hpp"

namespace xpert::bayes {

/** 一次反馈（观测 + 每属性选值）。 */
struct BayesFeedback {
    InferenceRequest observed; // 观测条件（material/garment_type/stain 包装 + weight_kg）
    Json selections;           // attribute_id -> user_value
    Json recommended;          // attribute_id -> recommended_value（追溯用）
};

/** user_value → support 索引（categories 精确匹配 / binned clip 落箱）；非法返回 -1。 */
inline int support_index(const Attribute& attr, const Json& value) {
    if (attr.support.contains("categories")) {
        if (value.is_bool()) {
            return -1;
        }
        const auto& cats = attr.support.at("categories").arr;
        if (cats.empty()) {
            return -1;
        }
        // 类别取值类型由数据决定，**不是**由这里硬编码成整数。原来的实现要求
        // `value.kind == Int`，那对训练出来的 model.bin 成立（它把类别编码成 0/1/2），
        // 但一个声明了人类可读类别（"immediate"/"trickle"）的域包就永远匹配不上，
        // 于是 adapt 静默返回 XPERT_ERR_FEEDBACK_RANGE —— 域"能编译"但学不动。
        // 现在按 support 自己的类型去比：字符类别比字符，整数类别比整数。
        const Json::Kind want = cats.front().kind;
        if (value.kind != want) {
            return -1;
        }
        for (std::size_t i = 0; i < cats.size(); ++i) {
            if (json_equal(cats[i], value)) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }
    const auto& edges_arr = attr.support.at("bin_edges").arr;
    if (value.is_null() || value.is_bool() || !value.is_number()) {
        return -1;
    }
    if (value.kind == Json::Kind::Str && value.get_string() == "not_applicable") {
        return -1;
    }
    std::vector<float> edges;
    edges.reserve(edges_arr.size());
    for (const auto& e : edges_arr) {
        edges.push_back(e.get_float());
    }
    float v = static_cast<float>(value.get_float());
    if (v < edges.front()) {
        v = edges.front();
    }
    if (v > edges.back()) {
        v = edges.back();
    }
    return bin_index(v, edges);
}

/** 上游 user_value（点值）→ cell 维索引；用于在线更新（非边缘化）。 */
inline int upstream_value_index(const Model& model, const Json& dim, const Json& value) {
    const std::string value_type = dim.contains("value_type") ? dim.at("value_type").get_string() : "categorical";
    const std::string domain = dim.contains("domain") ? dim.at("domain").get_string() : std::string{};
    if (value_type == "categorical") {
        const auto full = upstream_full_values(model, domain);
        for (std::size_t i = 0; i < full.size(); ++i) {
            if (json_equal(full[i], value)) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }
    const auto edges = upstream_bin_edges(model, domain);
    if (value.is_null() || value.is_bool() || !value.is_number()) {
        return -1;
    }
    return bin_index(static_cast<float>(value.get_float()), edges);
}

/** 结构约束矛盾检查（与训练侧记录级拒绝对齐）。 */
inline std::vector<std::string> structural_conflicts(const Json& selections) {
    std::vector<std::string> conflicts;
    if (selections.contains("execution_plan.prewash") && selections.contains("execution_plan.soak_minutes")) {
        const std::int64_t prewash = selections.at("execution_plan.prewash").get_int();
        const std::int64_t soak = selections.at("execution_plan.soak_minutes").get_int();
        if (prewash == 0 && soak != 0) {
            conflicts.push_back("execution_plan.soak_minutes");
        } else if (prewash == 1 && soak == 0) {
            conflicts.push_back("execution_plan.soak_minutes");
        }
    }
    if (selections.contains("execution_plan.dry_enabled")) {
        const std::int64_t dry = selections.at("execution_plan.dry_enabled").get_int();
        for (const char* dt : {"execution_plan.dry_temperature_c", "execution_plan.dry_minutes"}) {
            if (selections.contains(dt)) {
                const Json& v = selections.at(dt);
                if (dry == 1 && v.get_string() == "not_applicable") {
                    conflicts.push_back(dt);
                } else if (dry == 0 && v.get_string() != "not_applicable") {
                    conflicts.push_back(dt);
                }
            }
        }
    }
    return conflicts;
}

/** 反馈 → 原地更新（m0_alpha 无条件 +1 + alpha[cell,bin] 可定位时 +1）。返回 xpert_err_t。 */
inline xpert_err_t apply_feedback(Model& model, const BayesFeedback& feedback) {
    const xpert_err_t verr = validate_request(model, feedback.observed);
    if (verr != XPERT_OK) {
        return verr;
    }

    if (!structural_conflicts(feedback.selections).empty()) {
        return XPERT_ERR_FEEDBACK_INCONSISTENT;
    }

    for (const auto& kv : feedback.selections.obj) {
        const std::string& target = kv.first;
        const Json& user_value = kv.second;

        auto attr_it = model.attributes.find(target);
        if (attr_it == model.attributes.end()) {
            return XPERT_ERR_MODEL_SHAPE;
        }
        Attribute& attr = attr_it->second;

        // 门控哨兵：选哨兵值 → 该属性不记账
        if (!attr.gate.is_null() && attr.gate.contains("else_value") &&
            json_equal(attr.gate.at("else_value"), user_value)) {
            continue;
        }

        const int bin = support_index(attr, user_value);
        if (bin < 0) {
            return XPERT_ERR_FEEDBACK_RANGE;
        }

        // m0_alpha 是"观测缺失"落回的那个分布。它默认随反馈更新（与训练侧
        // m0_count[k] += w 先于 cell 定位一致）；但声明了 `m0_frozen` 的属性不更新它 ——
        // 否则学几次之后，「未知输入 → 最安全输出」（DoD 4）会悄悄失效，而这正是
        // Safety 永不可学习（D-09）防的事。alpha[cell] 照常学，所以闭环不受影响。
        if (!attr.m0_frozen) {
            auto m0_it = attr.arrays.find("m0_alpha");
            if (m0_it != attr.arrays.end()) {
                m0_it->second.f32[static_cast<std::size_t>(bin)] += 1.0f;
            }
        }

        auto alpha_it = attr.arrays.find("alpha");
        if (alpha_it == attr.arrays.end()) {
            return XPERT_ERR_MODEL_SHAPE;
        }
        Array& alpha = alpha_it->second;

        // cell 定位（观测 + 上游 user_value 点值）
        std::vector<std::int64_t> idxs;
        bool skip_cell = false;
        for (const auto& d : attr.condition_schema.arr) {
            const std::string kind = d.contains("kind") ? d.at("kind").get_string() : "observed";
            if (kind == "observed") {
                const int idx = locate_observed_dim(model, feedback.observed, d);
                if (idx < 0) {
                    skip_cell = true; // 观测缺失 → 不进 alpha（只进 m0）
                    break;
                }
                idxs.push_back(idx);
            } else {
                const std::string domain = d.contains("domain") ? d.at("domain").get_string() : std::string{};
                const Json up_value =
                    feedback.selections.contains(domain) ? feedback.selections.at(domain) : Json::null();
                const int idx = upstream_value_index(model, d, up_value);
                if (idx < 0) {
                    skip_cell = true; // 上游值无效 → 不进 alpha
                    break;
                }
                idxs.push_back(idx);
            }
        }
        if (skip_cell) {
            continue;
        }

        std::vector<std::int64_t> sizes;
        sizes.reserve(idxs.size());
        for (const auto& d : attr.condition_schema.arr) {
            sizes.push_back(dim_size(model, d));
        }
        const std::int64_t cell = ravel(idxs, sizes);
        if (alpha.shape.size() == 2) {
            const std::int64_t k = alpha.shape[1];
            alpha.f32[static_cast<std::size_t>(cell * k + bin)] += 1.0f;
        } else {
            alpha.f32[static_cast<std::size_t>(bin)] += 1.0f;
        }
    }
    return XPERT_OK;
}

} // namespace xpert::bayes
