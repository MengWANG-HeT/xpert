#pragma once

/**
 * @brief xpert 贝叶斯引擎：推理（定位 cell → 归一化 → argmax → 门控 → 掩码）。
 *
 * argmax tie-break 契约：alpha 全相等时取最小索引（A1）。空 cell 回退 m0_alpha（H1）。
 * 维度缺失回退 m0_alpha（§3.9）。运行时零分配：只读已加载数组。
 *
 * @since 0.1
 */

#include <cstdint>
#include <string>
#include <vector>

#include "xpert/core/error.hpp"
#include "xpert/engine/bayes/model.hpp"

namespace xpert::bayes {

/** 多维索引 → 线性 cell 索引（行主序 C-order）。 */
inline std::int64_t ravel(const std::vector<std::int64_t>& idxs, const std::vector<std::int64_t>& sizes) {
    std::int64_t cell = 0;
    for (std::size_t i = 0; i < idxs.size(); ++i) {
        cell = cell * sizes[i] + idxs[i];
    }
    return cell;
}

/** 连续值落箱；edges 为 B+1 个边界（B 箱）。 */
inline int bin_index(float v, const std::vector<float>& edges) {
    for (std::size_t b = 0; b + 1 < edges.size(); ++b) {
        if (v >= edges[b] && v < edges[b + 1]) {
            return static_cast<int>(b);
        }
    }
    if (!edges.empty() && v >= edges.back()) {
        return static_cast<int>(edges.size()) - 2;
    }
    return -1;
}

/** 一维数组尺寸（alpha/mask/m0_alpha 的 K）。 */
inline std::int64_t dist_size(const Array& a) {
    return a.shape.empty() ? 0 : a.shape.back();
}

/** 属性的可选值列表（categories 或 bin 中点）。 */
inline std::vector<Json> support_values(const Attribute& attr) {
    std::vector<Json> out;
    if (attr.support.contains("categories")) {
        for (const auto& c : attr.support.at("categories").arr) {
            out.push_back(c);
        }
        return out;
    }
    if (attr.support.contains("bin_edges")) {
        const auto& edges = attr.support.at("bin_edges").arr;
        for (std::size_t b = 0; b + 1 < edges.size(); ++b) {
            const double lo = edges[b].get_float();
            const double hi = edges[b + 1].get_float();
            Json v;
            v.kind = Json::Kind::Float;
            v.as_float = (lo + hi) / 2.0;
            out.push_back(v);
        }
        return out;
    }
    return out;
}

/** 空 cell 判定：alpha[cell,:] 全相等（== 无证据）。 */
inline bool is_empty_cell(const Array& alpha, std::int64_t cell) {
    const std::int64_t k = dist_size(alpha);
    if (k == 0) {
        return true;
    }
    const float first = alpha.shape.size() == 2 ? alpha.f2(cell, 0) : alpha.f1(0);
    for (std::int64_t i = 1; i < k; ++i) {
        const float v = alpha.shape.size() == 2 ? alpha.f2(cell, i) : alpha.f1(i);
        if (v != first) {
            return false;
        }
    }
    return true;
}

/** cell 的归一化分布：空 cell 回退 m0_alpha，mask 过滤后重归一（两态回退）。 */
inline Expected<std::vector<float>> cell_dist(const Attribute& attr, std::int64_t cell) {
    const auto alpha_it = attr.arrays.find("alpha");
    if (alpha_it == attr.arrays.end()) {
        return fail(XPERT_ERR_MODEL_SHAPE);
    }
    const Array& alpha = alpha_it->second;
    const std::int64_t k = dist_size(alpha);
    if (k == 0) {
        return fail(XPERT_ERR_MODEL_SHAPE);
    }

    std::vector<float> dist(static_cast<std::size_t>(k), 0.0f);
    const bool empty = is_empty_cell(alpha, cell);
    const bool has_m0 = attr.arrays.count("m0_alpha") != 0;

    float sum = 0.0f;
    if (empty && has_m0) {
        const Array& m0 = attr.arrays.at("m0_alpha");
        for (std::int64_t i = 0; i < k; ++i) {
            dist[static_cast<std::size_t>(i)] = m0.f1(i);
            sum += dist[static_cast<std::size_t>(i)];
        }
    } else {
        for (std::int64_t i = 0; i < k; ++i) {
            dist[static_cast<std::size_t>(i)] = alpha.shape.size() == 2 ? alpha.f2(cell, i) : alpha.f1(i);
            sum += dist[static_cast<std::size_t>(i)];
        }
    }
    if (sum <= 0.0f) {
        return fail(XPERT_ERR_STATE_CORRUPT);
    }
    for (std::int64_t i = 0; i < k; ++i) {
        dist[static_cast<std::size_t>(i)] /= sum;
    }

    if (attr.arrays.count("mask") != 0) {
        const Array& mask = attr.arrays.at("mask");
        float s = 0.0f;
        for (std::int64_t i = 0; i < k; ++i) {
            const float m = mask.shape.size() == 2 ? static_cast<float>(mask.i2(cell, i))
                                                   : static_cast<float>(mask.i1(i));
            dist[static_cast<std::size_t>(i)] *= m;
            s += dist[static_cast<std::size_t>(i)];
        }
        if (s <= 0.0f) {
            return fail(XPERT_ERR_STATE_CORRUPT);
        }
        for (std::int64_t i = 0; i < k; ++i) {
            dist[static_cast<std::size_t>(i)] /= s;
        }
    }
    return dist;
}

/** argmax：严格大于比较（tie-break 取最小索引，A1）。 */
inline std::int64_t argmax_index(const std::vector<float>& p) {
    std::int64_t best = 0;
    for (std::size_t i = 1; i < p.size(); ++i) {
        if (p[i] > p[best]) {
            best = static_cast<std::int64_t>(i);
        }
    }
    return best;
}

/** 条件维度尺寸（类别数或箱数）。 */
inline std::int64_t dim_size(const Model& model, const Json& dim) {
    if (dim.contains("binarize_members")) {
        return 2;
    }
    const std::string domain = dim.contains("domain") ? dim.at("domain").get_string() : std::string{};
    const std::string value_type = dim.contains("value_type") ? dim.at("value_type").get_string() : "categorical";
    if (value_type == "binned") {
        return static_cast<std::int64_t>(model.shared.at("condition_binning").at(domain).size()) - 1;
    }
    return static_cast<std::int64_t>(model.shared.at("condition_binning").at(domain).size());
}

/** 观测包装 → 分类维度索引；缺失返回 -1。 */
inline int locate_categorical_dim(const Model& model, const Json& obs, const Json& dim) {
    const std::string name = dim.contains("name") ? dim.at("name").get_string() : std::string{};
    if (!obs.contains(name)) {
        return -1;
    }
    const Json& wrap = obs.at(name);
    const int available = wrap.contains("available") ? static_cast<int>(wrap.at("available").get_int()) : 1;
    if (available == 0) {
        return -1;
    }
    const std::string value = wrap.contains("value") ? wrap.at("value").get_string() : wrap.get_string();
    if (value.empty()) {
        return -1;
    }
    const std::string domain = dim.contains("domain") ? dim.at("domain").get_string() : std::string{};
    const auto& cats = model.shared.at("condition_binning").at(domain).arr;
    for (std::size_t i = 0; i < cats.size(); ++i) {
        if (cats[i].get_string() == value) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

/** 观测 → 全部条件维度索引；任一项缺失返回错误（触发 m0 回退）。 */
inline Expected<std::vector<std::int64_t>> locate_condition(const Model& model, const Json& obs,
                                                           const Attribute& attr) {
    std::vector<std::int64_t> idxs;
    for (const auto& dim : attr.condition_schema.arr) {
        const std::string value_type = dim.contains("value_type") ? dim.at("value_type").get_string() : "categorical";
        if (value_type == "binned") {
            const std::string name = dim.contains("name") ? dim.at("name").get_string() : std::string{};
            if (!obs.contains(name)) {
                return fail(XPERT_ERR_FEEDBACK_RANGE);
            }
            const float v = obs.at(name).get_float();
            const std::string domain = dim.contains("domain") ? dim.at("domain").get_string() : std::string{};
            std::vector<float> edges;
            for (const auto& e : model.shared.at("condition_binning").at(domain).arr) {
                edges.push_back(e.get_float());
            }
            const int b = bin_index(v, edges);
            if (b < 0) {
                return fail(XPERT_ERR_FEEDBACK_RANGE);
            }
            idxs.push_back(b);
        } else {
            const int i = locate_categorical_dim(model, obs, dim);
            if (i < 0) {
                return fail(XPERT_ERR_FEEDBACK_RANGE);
            }
            idxs.push_back(i);
        }
    }
    return idxs;
}

/** 确定性门判定（positive_when：[path, op, value]）。 */
inline bool json_equal(const Json& a, const Json& b) {
    if (a.kind != b.kind) {
        if (a.is_number() && b.is_number()) {
            return a.get_float() == b.get_float();
        }
        return false;
    }
    switch (a.kind) {
        case Json::Kind::Null:
            return true;
        case Json::Kind::Bool:
            return a.as_bool == b.as_bool;
        case Json::Kind::Int:
            return a.as_int == b.as_int;
        case Json::Kind::Float:
            return a.as_float == b.as_float;
        case Json::Kind::Str:
            return a.as_str == b.as_str;
        default:
            return false;
    }
}

/** 确定性门判定（对齐 reference 的 split_path + not_in/== 语义）。 */
inline bool eval_deterministic_gate(const Json& obs, const Json& gate) {
    const Json& pw = gate.at("positive_when");
    const std::string path = pw.at(0).get_string();
    const std::string op = pw.at(1).get_string();
    const Json& rhs = pw.at(2);

    // 点路径 "section.field"：只用 field 段在扁平 obs 顶层查找（reference split_path 后忽略 section）
    const std::size_t dot = path.find('.');
    const std::string field = (dot == std::string::npos) ? path : path.substr(dot + 1);

    if (op == "not_in") {
        // wrapper 对象：available != 1 或 value 在禁止列表里 → gate 关
        if (!obs.contains(field)) {
            return false;
        }
        const Json& wrap = obs.at(field);
        if (!wrap.is_object() || wrap.at("available").get_int() != 1) {
            return false;
        }
        const Json& v = wrap.at("value");
        for (const auto& x : rhs.arr) {
            if (json_equal(v, x)) {
                return false;  // 在禁止列表 → gate 关
            }
        }
        return true;
    }
    if (op == "==") {
        if (!obs.contains(field)) {
            return false;
        }
        return json_equal(obs.at(field), rhs);
    }
    return false;
}

/** 目标属性值 = support 第 idx 项。 */
inline Json value_at(const Attribute& attr, std::int64_t idx) {
    if (attr.support.contains("categories")) {
        return attr.support.at("categories").at(static_cast<std::size_t>(idx));
    }
    const auto& edges = attr.support.at("bin_edges").arr;
    const double lo = edges[static_cast<std::size_t>(idx)].get_float();
    const double hi = edges[static_cast<std::size_t>(idx) + 1].get_float();
    Json v;
    v.kind = Json::Kind::Float;
    v.as_float = (lo + hi) / 2.0;
    return v;
}

/** 单属性推理：门控 → cell → 归一化 → argmax → 值。 */
inline Expected<Json> infer_attribute(const Model& model, const Json& obs, const Attribute& attr) {
    if (!attr.gate.is_null()) {
        const std::string gate_type = attr.gate.contains("type") ? attr.gate.at("type").get_string() : "deterministic";
        if (gate_type == "deterministic") {
            if (!eval_deterministic_gate(obs, attr.gate)) {
                return attr.gate.contains("else_value") ? attr.gate.at("else_value") : Json::null();
            }
        } else {
            return attr.gate.contains("else_value") ? attr.gate.at("else_value") : Json::null();
        }
    }

    std::int64_t cell = 0;
    if (!attr.condition_schema.is_null() && !attr.condition_schema.empty()) {
        auto idxs = locate_condition(model, obs, attr);
        if (idxs.has_value()) {
            std::vector<std::int64_t> sizes;
            for (const auto& dim : attr.condition_schema.arr) {
                sizes.push_back(dim_size(model, dim));
            }
            cell = ravel(idxs.value(), sizes);
        }
        // 维度缺失 → cell 保持 0，空 cell 判定会回退 m0_alpha
    }

    auto dist = cell_dist(attr, cell);
    if (!dist.has_value()) {
        return fail(dist.error());
    }
    const std::int64_t best = argmax_index(dist.value());
    return value_at(attr, best);
}

/** 全属性推理（按 topology_order）。 */
inline Expected<Recommendation> infer(const Model& model, const InferenceRequest& request) {
    Recommendation out;
    out.values.kind = Json::Kind::Object;
    out.options.kind = Json::Kind::Object;
    for (const auto& target : model.topology_order) {
        const auto it = model.attributes.find(target);
        if (it == model.attributes.end()) {
            return fail(XPERT_ERR_MODEL_SHAPE);
        }
        auto v = infer_attribute(model, request, it->second);
        if (!v.has_value()) {
            return fail(v.error());
        }
        out.values.obj[target] = v.value();
    }
    return out;
}

}  // namespace xpert::bayes
