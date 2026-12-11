#pragma once

/**
 * @ingroup group_bayes
 * @file update.hpp
 *
 * @brief [en] The posterior update a feedback performs: counts go up, or the record is refused.
 * @brief [zh] 一条反馈所做的后验更新：计数加一，或整条记录被拒绝。
 * @warning [en] `structural_conflicts` is written against five washing-machine field names, so a selection set from any other domain produces an empty conflict list and no structural refusal, while the same contradiction expressed in those five keys is caught.
 * @warning [zh] `structural_conflicts` 是针对五个洗衣机字段名写死的，所以别的域的选值集合得到的是空的冲突列表、不会触发结构拒绝，而同样的矛盾换成那五个键就能被抓到。
 * @warning [en] `apply_feedback` edits the model as it iterates and has no rollback: an error on a later attribute leaves the earlier ones already incremented, so a call that returns `XPERT_ERR_FEEDBACK_RANGE` can still have changed the posterior.
 * @warning [zh] `apply_feedback` 边遍历边修改模型，而且没有回滚：后面的属性报错时，前面的属性已经被加过，所以一次返回 `XPERT_ERR_FEEDBACK_RANGE` 的调用照样可能改变了后验。
 * @note [en] An `m0_frozen` attribute skips the `m0_alpha` increment while `alpha` still learns, and every increment is exactly `1.0f` per attribute per call.
 * @note [zh] 声明了 `m0_frozen` 的属性跳过 `m0_alpha` 的加一，而 `alpha` 照常学习；每次调用每个属性的增量都恰好是 `1.0f`。
 * @since 0.1.0
 */

#include <cstdint>
#include <string>
#include <vector>

#include "xpert/core/error.hpp"
#include "xpert/engine/bayes/infer.hpp"
#include "xpert/engine/bayes/model.hpp"

namespace xpert::bayes {

/**
 * @brief [en] One piece of feedback: the observation, plus the value chosen for each attribute.
 * @brief [zh] 一次反馈：观测，加上每个属性被选中的值。
 */
struct BayesFeedback {
    InferenceRequest observed; // the conditions observed, each dimension wrapped the way infer expects
    Json selections;           // attribute_id -> user_value
    Json recommended;          // attribute id mapped to the value that was recommended, kept for tracing
};

/**
 * @brief [en] Turn a `user_value` into an index into the attribute's support: an exact match on a category, or a clipped bin for a binned attribute. An illegal value answers -1.
 * @brief [zh] 把 user_value 变成该属性 support 的下标：类别精确匹配，binned 则裁剪后落箱；非法值返回 -1。
 */
inline int support_index(const Attribute& attr, const Json& value) {
    if (attr.support.contains("categories")) {
        if (value.is_bool()) {
            return -1;
        }
        const auto& cats = attr.support.at("categories").arr;
        if (cats.empty()) {
            return -1;
        }
        // The type of a category is decided by the data, not hardcoded to an integer here. The old
        // implementation demanded `value.kind == Int`, which holds for a trained model.bin (it encodes
        // categories as 0/1/2) but never matches a domain that declares human-readable categories such
        // as "immediate" or "trickle": adapt then returned XPERT_ERR_FEEDBACK_RANGE in silence, and the
        // domain compiled while it could not learn. The comparison now follows the support's own type:
        // characters against characters, integers against integers.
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

/**
 * @brief [en] Turn an upstream `user_value`, as a point value, into a cell's dimension index; this serves the online update rather than marginalising.
 * @brief [zh] 把上游 user_value 按点值变成 cell 的维度索引；用于在线更新，不做边缘化。
 */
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

/**
 * @brief [en] Check the structural constraints for a contradiction, aligned with the record-level refusals on the training side.
 * @brief [zh] 检查结构约束是否矛盾，与训练侧的记录级拒绝对齐。
 */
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

/**
 * @brief [en] Apply one piece of feedback as an in-place update: `m0_alpha` takes +1 unconditionally, and `alpha[cell, bin]` takes +1 when the cell can be located. Returns an `xpert_err_t`.
 * @brief [zh] 把一次反馈原地更新：m0_alpha 无条件 +1；alpha[cell, bin] 在能定位到 cell 时 +1。返回 xpert_err_t。
 */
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

        // The gate sentinel: a sentinel value means this attribute is not recorded
        if (!attr.gate.is_null() && attr.gate.contains("else_value") &&
            json_equal(attr.gate.at("else_value"), user_value)) {
            continue;
        }

        const int bin = support_index(attr, user_value);
        if (bin < 0) {
            return XPERT_ERR_FEEDBACK_RANGE;
        }

        // m0_alpha is the distribution a missing observation falls back to. It follows feedback by
        // default, which matches the training side incrementing m0_count[k] before locating the cell.
        // An attribute that declares `m0_frozen` does not update it: otherwise a few rounds of learning
        // would quietly break "unknown input means the safest output", which is exactly what the rule
        // that a safety value is never learnable (D-09) exists to prevent. alpha[cell] keeps learning, so the
        // loop is unaffected.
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

        // Locating the cell, from the observation and the upstream point values
        std::vector<std::int64_t> idxs;
        bool skip_cell = false;
        for (const auto& d : attr.condition_schema.arr) {
            const std::string kind = d.contains("kind") ? d.at("kind").get_string() : "observed";
            if (kind == "observed") {
                const int idx = locate_observed_dim(model, feedback.observed, d);
                if (idx < 0) {
                    skip_cell = true; // a missing observation touches m0 only, never alpha
                    break;
                }
                idxs.push_back(idx);
            } else {
                const std::string domain = d.contains("domain") ? d.at("domain").get_string() : std::string{};
                const Json up_value =
                    feedback.selections.contains(domain) ? feedback.selections.at(domain) : Json::null();
                const int idx = upstream_value_index(model, d, up_value);
                if (idx < 0) {
                    skip_cell = true; // an invalid upstream value touches m0 only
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
