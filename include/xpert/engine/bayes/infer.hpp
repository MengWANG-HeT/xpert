#pragma once

/**
 * @ingroup group_bayes
 * @file infer.hpp
 *
 * @brief [en] The Bayesian decision pipeline: cell, marginalisation, gate, mask, argmax.
 * @brief [zh] 贝叶斯管道：定位 cell、边缘化、门控、掩码，最后取 argmax。
 * @warning [en] `validate_request` does not hold every dimension to the same standard: it returns `XPERT_ERR_FEEDBACK_RANGE` for a hard dimension that is absent or outside its vocabulary, but skips the check entirely for a `m0_fallback` or `binarize_members` dimension, so the same out-of-vocabulary value is refused on one attribute and accepted on another.
 * @warning [zh] `validate_request` 并不用同一把尺子衡量所有维：硬维缺失或超出词表时它返回 `XPERT_ERR_FEEDBACK_RANGE`，而对 `m0_fallback` 或 `binarize_members` 维直接跳过校验，于是同一个词表外的取值在一个属性上被拒绝、在另一个属性上被接受。
 * @warning [en] `locate_observed_dim` answers `-1` for four different facts -- the field is absent, the wrapper says unavailable, a binned value falls below the first edge, or a category is not in the vocabulary -- and every caller folds them into one `missing` list, so "was not sent" and "was sent but cannot be placed" are the same state.
 * @warning [zh] `locate_observed_dim` 对四种不同的事实都回答 `-1`：字段缺失、包装对象说自己不可用、分箱值低于第一个边界、类别不在词表里；而每个调用方都把它们并进同一个 `missing` 列表，于是「没有送」与「送了但放不进去」是同一个状态。
 * @note [en] Every function here is `inline`, and each call builds its distributions and candidate lists in `std::vector` and `std::map` -- no fixed-size array appears in the file.
 * @note [zh] 本头文件的函数全是 `inline`，每次调用都用 `std::vector` 与 `std::map` 构造分布与候选集；文件里没有任何固定尺寸数组。
 * @since 0.1.0
 */

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "xpert/core/error.hpp"
#include "xpert/engine/bayes/model.hpp"

namespace xpert::bayes {

/**
 * @brief [en] A multi-dimensional index as one linear cell index, in row-major (C) order.
 * @brief [zh] 多维索引 → 线性 cell 索引（行主序 C-order）。
 */
inline std::int64_t ravel(const std::vector<std::int64_t>& idxs, const std::vector<std::int64_t>& sizes) {
    std::int64_t cell = 0;
    for (std::size_t i = 0; i < idxs.size(); ++i) {
        cell = cell * sizes[i] + idxs[i];
    }
    return cell;
}

/**
 * @brief [en] Place a continuous value in a bin. `edges` holds B+1 boundaries for B bins, and the last bin includes its upper edge.
 * @brief [zh] 连续值落箱；edges 为 B+1 个边界（B 箱），末箱闭区间。
 */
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

/**
 * @brief [en] The size of the last axis: the K of `alpha`, `mask` and `m0_alpha`.
 * @brief [zh] 末维尺寸，也就是 alpha / mask / m0_alpha 的 K。
 */
inline std::int64_t dist_size(const Array& a) { return a.shape.empty() ? 0 : a.shape.back(); }

/**
 * @brief [en] The values an attribute can take: its categories, or the midpoints of its bins.
 * @brief [zh] 属性的可选值列表（categories 或 bin 中点）。
 */
inline std::vector<Json> support_values(const Attribute& attr) {
    std::vector<Json> out;
    if (attr.support.contains("categories")) {
        const auto& cats = attr.support.at("categories").arr;
        out.reserve(cats.size());
        for (const auto& c : cats) {
            out.push_back(c);
        }
        return out;
    }
    if (attr.support.contains("bin_edges")) {
        const auto& edges = attr.support.at("bin_edges").arr;
        out.reserve(edges.size() > 0 ? edges.size() - 1 : 0);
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

/**
 * @brief [en] Whether a cell is empty: every entry of `alpha[cell, :]` is equal, which is what no evidence looks like.
 * @brief [zh] 空 cell 判定：alpha[cell, :] 全相等（== 无证据）。
 */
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

/**
 * @brief [en] One cell's normalised distribution: an empty cell falls back to `m0_alpha`, and the mask filters then renormalises, so there are two fallback states rather than one.
 * @brief [zh] cell 的归一化分布：空 cell 回退 m0_alpha，mask 过滤后重归一（两种回退状态）。
 */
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
            const float m =
                mask.shape.size() == 2 ? static_cast<float>(mask.i2(cell, i)) : static_cast<float>(mask.i1(i));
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

/**
 * @brief [en] The highest-probability index, compared with a strict greater-than so a tie keeps the lowest index.
 * @brief [zh] 概率最高的下标；比较用严格大于，因此并列时保留最小下标。
 */
inline std::int64_t argmax_index(const std::vector<float>& p) {
    std::int64_t best = 0;
    for (std::size_t i = 1; i < p.size(); ++i) {
        if (p[i] > p[best]) {
            best = static_cast<std::int64_t>(i);
        }
    }
    return best;
}

/**
 * @brief [en] Whether two JSON values are equal, with numbers compared across the `Int` and `Float` kinds.
 * @brief [zh] JSON 值相等判定（跨 Int/Float 数值兼容）。
 */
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

/**
 * @brief [en] The full output domain of an upstream discrete attribute: concrete sentinel values are included and the `not_applicable` sentinel is not.
 * @brief [zh] 上游离散属性的完整输出域：具体的哨兵值（如 soak 的 0）在内，not_applicable 哨兵不在内。
 */
inline std::vector<Json> upstream_full_values(const Model& model, const std::string& target) {
    std::vector<Json> cats;
    const auto it = model.attributes.find(target);
    if (it == model.attributes.end()) {
        return cats;
    }
    const Attribute& attr = it->second;
    if (attr.support.contains("categories")) {
        const auto& cs = attr.support.at("categories").arr;
        cats.reserve(cs.size());
        for (const auto& c : cs) {
            cats.push_back(c);
        }
    }
    if (!attr.gate.is_null() && attr.gate.contains("else_value")) {
        const Json& ev = attr.gate.at("else_value");
        if (!ev.is_null() && ev.get_string() != "not_applicable") {
            cats.insert(cats.begin(), ev);
        }
    }
    return cats;
}

/**
 * @brief [en] The `bin_edges` of an upstream continuous attribute, which is what its values are binned with.
 * @brief [zh] 上游连续属性的 bin_edges，也就是它的取值落箱所用的边界。
 */
inline std::vector<float> upstream_bin_edges(const Model& model, const std::string& target) {
    std::vector<float> edges;
    const auto it = model.attributes.find(target);
    if (it == model.attributes.end()) {
        return edges;
    }
    if (!it->second.support.contains("bin_edges")) {
        return edges;
    }
    const auto& bes = it->second.support.at("bin_edges").arr;
    edges.reserve(bes.size());
    for (const auto& e : bes) {
        edges.push_back(e.get_float());
    }
    return edges;
}

/**
 * @brief [en] How many values one condition dimension takes: the four quadrants of categorical or binned by observed or upstream, plus `binarize_members`.
 * @brief [zh] 条件维度的取值数：categorical/binned 与 observed/upstream 构成的四个象限，外加 binarize_members。
 */
inline std::int64_t dim_size(const Model& model, const Json& dim) {
    if (dim.contains("binarize_members")) {
        return 2;
    }
    const std::string domain = dim.contains("domain") ? dim.at("domain").get_string() : std::string{};
    const std::string value_type = dim.contains("value_type") ? dim.at("value_type").get_string() : "categorical";
    const std::string kind = dim.contains("kind") ? dim.at("kind").get_string() : "observed";
    if (value_type == "categorical") {
        if (kind == "upstream") {
            return static_cast<std::int64_t>(upstream_full_values(model, domain).size());
        }
        return static_cast<std::int64_t>(model.shared.at("vocabularies").at(domain).size());
    }
    // binned
    if (kind == "upstream") {
        return static_cast<std::int64_t>(upstream_bin_edges(model, domain).size()) - 1;
    }
    return static_cast<std::int64_t>(model.shared.at("condition_binning").at(domain).size()) - 1;
}

/**
 * @brief [en] `observed_attributes.material` becomes `material`: an observation is keyed by the last segment of its source.
 * @brief [zh] observed_attributes.material 取成 material，即观测用 source 的末段做键。
 */
inline std::string split_field(const std::string& source) {
    const std::size_t dot = source.rfind('.');
    return (dot == std::string::npos) ? source : source.substr(dot + 1);
}

/**
 * @brief [en] Locate an observed dimension and return its index; an absent field, a value outside the vocabulary and an unplaceable value all answer -1.
 * @brief [zh] 观测条件维度定位 → 索引；缺失、词表之外、放不进去，一律回答 -1。
 */
inline int locate_observed_dim(const Model& model, const Json& obs, const Json& dim) {
    const std::string source = dim.contains("source") ? dim.at("source").get_string() : std::string{};
    const std::string field = split_field(source);
    if (field.empty() || !obs.contains(field)) {
        return -1;
    }
    const Json& obj = obs.at(field);

    if (dim.contains("binarize_members")) {
        // absorbent: 1 when garment_type is one of the members, 0 otherwise
        if (!obj.is_object() || obj.at("available").get_int() != 1) {
            return -1;
        }
        const Json& v = obj.at("value");
        for (const auto& m : dim.at("binarize_members").arr) {
            if (json_equal(v, m)) {
                return 1;
            }
        }
        return 0;
    }

    const std::string value_type = dim.contains("value_type") ? dim.at("value_type").get_string() : "categorical";
    const std::string domain = dim.contains("domain") ? dim.at("domain").get_string() : std::string{};

    if (value_type == "binned") {
        // weight_kg as a bare number
        if (obj.is_null() || obj.is_bool() || !obj.is_number()) {
            return -1;
        }
        const auto& bes = model.shared.at("condition_binning").at(domain).arr;
        std::vector<float> edges;
        edges.reserve(bes.size());
        for (const auto& e : bes) {
            edges.push_back(e.get_float());
        }
        return bin_index(static_cast<float>(obj.get_float()), edges);
    }

    // a wrapped categorical object
    if (!obj.is_object() || obj.at("available").get_int() != 1) {
        return -1;
    }
    const Json& v = obj.at("value");
    if (v.is_null()) {
        return -1;
    }
    const auto& vocab = model.shared.at("vocabularies").at(domain).arr;
    for (std::size_t i = 0; i < vocab.size(); ++i) {
        if (vocab[i].get_string() == v.get_string()) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

/**
 * @brief [en] The conservative mask: the minimum along an absent soft dimension, which keeps only the values that are legal under every possible reading.
 * @brief [zh] 保守掩码：沿缺失的软维取最小值，只保留「所有可能取值下都合法」的档位。
 */
inline std::vector<float> conservative_mask(const Model& model, const Attribute& attr,
                                            const std::map<std::string, std::int64_t>& obs_idx,
                                            const std::vector<std::string>& missing_dims) {
    const auto mask_it = attr.arrays.find("mask");
    const std::int64_t k = dist_size(attr.arrays.at("alpha"));
    std::vector<float> result(static_cast<std::size_t>(k), 1.0f);
    if (mask_it == attr.arrays.end()) {
        return result;
    }
    const Array& mask = mask_it->second;
    const auto& dims = attr.condition_schema.arr;

    std::vector<std::int64_t> sizes;
    sizes.reserve(dims.size());
    for (const auto& d : dims) {
        sizes.push_back(dim_size(model, d));
    }

    // For every missing dimension, walk all of its values and take the element-wise min of the mask
    std::vector<std::int64_t> idxs(dims.size(), 0);
    // Iterative, over the full product of the missing dimensions
    std::vector<const Json*> miss;
    for (const auto& d : dims) {
        const std::string name = d.contains("name") ? d.at("name").get_string() : std::string{};
        bool is_missing = false;
        for (const auto& md : missing_dims) {
            if (md == name) {
                is_missing = true;
                break;
            }
        }
        if (is_missing) {
            miss.push_back(&d);
        }
    }

    // Walk the product: each missing dimension takes [0, size) while the others stay at obs_idx
    std::vector<std::int64_t> combo(miss.size(), 0);
    while (true) {
        std::vector<std::int64_t> full(dims.size(), 0);
        std::size_t mi = 0;
        for (std::size_t di = 0; di < dims.size(); ++di) {
            const std::string name = dims[di].contains("name") ? dims[di].at("name").get_string() : std::string{};
            bool is_missing = false;
            for (const auto& md : missing_dims) {
                if (md == name) {
                    is_missing = true;
                    break;
                }
            }
            if (is_missing) {
                full[di] = combo[mi];
                ++mi;
            } else {
                full[di] = obs_idx.at(name);
            }
        }
        const std::int64_t cell = ravel(full, sizes);
        for (std::int64_t i = 0; i < k; ++i) {
            const float m =
                mask.shape.size() == 2 ? static_cast<float>(mask.i2(cell, i)) : static_cast<float>(mask.i1(i));
            if (m < result[static_cast<std::size_t>(i)]) {
                result[static_cast<std::size_t>(i)] = m;
            }
        }
        // Step the combination
        std::size_t p = combo.size();
        while (p > 0) {
            --p;
            combo[p]++;
            if (combo[p] < dim_size(model, *miss[p])) {
                break;
            }
            combo[p] = 0;
            if (p == 0) {
                goto done;
            }
        }
        if (combo.empty()) {
            break;
        }
    }
done:
    return result;
}

/**
 * @brief [en] The missing-input fallback: `m0_alpha` intersected with the conservative mask.
 * @brief [zh] 缺失回退：m0_alpha 与保守掩码的交集。
 */
inline Expected<std::vector<float>> m0_fallback(const Model& model, const Attribute& attr,
                                                const std::map<std::string, std::int64_t>& obs_idx,
                                                const std::vector<std::string>& missing_dims) {
    const auto m0_it = attr.arrays.find("m0_alpha");
    if (m0_it == attr.arrays.end()) {
        return fail(XPERT_ERR_MODEL_SHAPE);
    }
    const Array& m0 = m0_it->second;
    const std::int64_t k = dist_size(m0);
    std::vector<float> p(static_cast<std::size_t>(k), 0.0f);
    for (std::int64_t i = 0; i < k; ++i) {
        p[static_cast<std::size_t>(i)] = m0.f1(i);
    }
    if (attr.arrays.count("mask") != 0) {
        const auto cmask = conservative_mask(model, attr, obs_idx, missing_dims);
        float s = 0.0f;
        for (std::int64_t i = 0; i < k; ++i) {
            p[static_cast<std::size_t>(i)] *= cmask[static_cast<std::size_t>(i)];
            s += p[static_cast<std::size_t>(i)];
        }
        if (s <= 0.0f) {
            return fail(XPERT_ERR_STATE_CORRUPT);
        }
        for (std::int64_t i = 0; i < k; ++i) {
            p[static_cast<std::size_t>(i)] /= s;
        }
    } else {
        float s = 0.0f;
        for (auto x : p) {
            s += x;
        }
        if (s <= 0.0f) {
            return fail(XPERT_ERR_STATE_CORRUPT);
        }
        for (auto& x : p) {
            x /= s;
        }
    }
    return p;
}

/**
 * @brief [en] The result for one attribute: a value from the full output domain, its probability, and whether the engine abstained.
 * @brief [zh] 单属性推理结果：完整输出域里的值、对应概率，以及是否弃权。
 */
struct AttrDist {
    std::vector<Json> values;
    std::vector<float> probs;
    bool valid = false;
};

/**
 * @brief [en] An upstream dimension's normalised probability over the values it contributes to a cell, returned as the cell indices and their probabilities.
 * @brief [zh] 上游维度在 cell 取值域上的归一化概率，返回 cell 各维的索引与对应概率。
 */
inline Expected<std::pair<std::vector<std::int64_t>, std::vector<float>>>
upstream_dim_distribution(const Model& model, const Json& dim, const std::map<std::string, AttrDist>& dists) {
    const std::string target = dim.contains("domain") ? dim.at("domain").get_string() : std::string{};
    const auto it = dists.find(target);
    if (it == dists.end() || !it->second.valid) {
        return fail(XPERT_ERR_FEEDBACK_RANGE); // the upstream dimension abstained
    }
    const AttrDist& up = it->second;
    const auto up_attr_it = model.attributes.find(target);
    if (up_attr_it == model.attributes.end()) {
        return fail(XPERT_ERR_MODEL_SHAPE);
    }
    const Attribute& up_attr = up_attr_it->second;

    std::vector<std::int64_t> idxs;
    std::vector<float> probs;
    const std::string value_type = dim.contains("value_type") ? dim.at("value_type").get_string() : "categorical";

    if (value_type == "categorical") {
        // A discrete upstream: the full domain is the categories, plus the concrete-value sentinel
        std::vector<Json> cats;
        if (up_attr.support.contains("categories")) {
            for (const auto& c : up_attr.support.at("categories").arr) {
                cats.push_back(c);
            }
        }
        std::size_t offset = 0;
        if (!up_attr.gate.is_null() && up_attr.gate.contains("else_value")) {
            const Json& ev = up_attr.gate.at("else_value");
            if (!ev.is_null() && ev.get_string() == "not_applicable") {
                offset = 1; // the sentinel is not part of a cell
            } else if (!ev.is_null()) {
                cats.insert(cats.begin(), ev); // the concrete-value sentinel takes the first place in a cell
            }
        }
        for (std::size_t i = offset; i < up.values.size(); ++i) {
            idxs.push_back(static_cast<std::int64_t>(i - offset));
            probs.push_back(up.probs[i]);
        }
    } else {
        // Binned: the bin probabilities are up_probs, with the not_applicable sentinel dropped
        std::size_t offset = 0;
        if (!up_attr.gate.is_null() && up_attr.gate.contains("else_value")) {
            const Json& ev = up_attr.gate.at("else_value");
            if (!ev.is_null() && ev.get_string() == "not_applicable") {
                offset = 1;
            }
        }
        for (std::size_t i = offset; i < up.values.size(); ++i) {
            idxs.push_back(static_cast<std::int64_t>(i - offset));
            probs.push_back(up.probs[i]);
        }
    }

    float total = 0.0f;
    for (auto p : probs) {
        total += p;
    }
    if (total <= 0.0f) {
        return fail(XPERT_ERR_STATE_CORRUPT);
    }
    for (auto& p : probs) {
        p /= total;
    }
    return std::make_pair(idxs, probs);
}

/**
 * @brief [en] Marginalise over the upstream dimensions: `P(b|x) = sum_u prod_i P(u_i|x) * alpha[cell(x,u), b]/Z(u)`.
 * @brief [zh] 对上游维做边缘化：`P(b|x) = Σ_u Π P(u_i|x) · alpha[cell(x,u), b]/Z(u)`。
 */
inline Expected<std::vector<float>> marginalize(const Model& model, const Attribute& attr,
                                                const std::map<std::string, std::int64_t>& obs_idx,
                                                const std::map<std::string, AttrDist>& dists) {
    const auto& dims = attr.condition_schema.arr;
    std::vector<std::int64_t> sizes;
    sizes.reserve(dims.size());
    for (const auto& d : dims) {
        sizes.push_back(dim_size(model, d));
    }
    const std::int64_t k = dist_size(attr.arrays.at("alpha"));

    // The upstream dimension data
    struct UpDim {
        const Json* dim;
        std::vector<std::int64_t> idxs;
        std::vector<float> probs;
    };
    std::vector<UpDim> up_dims;
    for (const auto& d : dims) {
        const std::string kind = d.contains("kind") ? d.at("kind").get_string() : "observed";
        if (kind == "upstream") {
            auto ud = upstream_dim_distribution(model, d, dists);
            if (!ud.has_value()) {
                return fail(ud.error());
            }
            UpDim u;
            u.dim = &d;
            u.idxs = ud.value().first;
            u.probs = ud.value().second;
            up_dims.push_back(u);
        }
    }

    std::vector<float> result(static_cast<std::size_t>(k), 0.0f);
    // Walk the product of the upstream dimensions
    std::vector<std::size_t> combo(up_dims.size(), 0);
    while (true) {
        std::vector<std::int64_t> full(dims.size(), 0);
        float prob = 1.0f;
        std::size_t ui = 0;
        for (std::size_t di = 0; di < dims.size(); ++di) {
            const std::string kind = dims[di].contains("kind") ? dims[di].at("kind").get_string() : "observed";
            if (kind == "upstream") {
                const std::size_t pos = combo[ui];
                full[di] = up_dims[ui].idxs[pos];
                prob *= up_dims[ui].probs[pos];
                ++ui;
            } else {
                const std::string name = dims[di].contains("name") ? dims[di].at("name").get_string() : std::string{};
                full[di] = obs_idx.at(name);
            }
        }
        const std::int64_t cell = ravel(full, sizes);
        auto cd = cell_dist(attr, cell);
        if (!cd.has_value()) {
            return fail(cd.error());
        }
        for (std::int64_t i = 0; i < k; ++i) {
            result[static_cast<std::size_t>(i)] += prob * cd.value()[static_cast<std::size_t>(i)];
        }
        // Step the combination
        std::size_t p = up_dims.size();
        while (p > 0) {
            --p;
            combo[p]++;
            if (combo[p] < up_dims[p].idxs.size()) {
                break;
            }
            combo[p] = 0;
            if (p == 0) {
                goto done;
            }
        }
        if (up_dims.empty()) {
            break;
        }
    }
done:
    float total = 0.0f;
    for (auto x : result) {
        total += x;
    }
    if (total <= 0.0f) {
        return fail(XPERT_ERR_STATE_CORRUPT);
    }
    for (auto& x : result) {
        x /= total;
    }
    return result;
}

/**
 * @brief [en] The distribution over the condition layer: locate the observed dimensions, then marginalise the upstream ones, or take the missing-input fallback.
 * @brief [zh] 条件层分布：定位观测维，再对上游维边缘化；观测缺失时走缺失回退。
 */
inline Expected<std::vector<float>> conditional_dist(const Model& model, const Json& obs, const Attribute& attr,
                                                     const std::map<std::string, AttrDist>& dists) {
    const auto& dims = attr.condition_schema.arr;
    std::map<std::string, std::int64_t> obs_idx;
    std::vector<std::string> missing;
    for (const auto& d : dims) {
        const std::string kind = d.contains("kind") ? d.at("kind").get_string() : "observed";
        if (kind == "observed") {
            const int idx = locate_observed_dim(model, obs, d);
            const std::string name = d.contains("name") ? d.at("name").get_string() : std::string{};
            if (idx < 0) {
                missing.push_back(name);
            } else {
                obs_idx[name] = idx;
            }
        }
    }

    if (!missing.empty()) {
        for (const auto& m : missing) {
            // Find this dimension's missing_rule
            const Json* dim = nullptr;
            for (const auto& d : dims) {
                const std::string name = d.contains("name") ? d.at("name").get_string() : std::string{};
                if (name == m) {
                    dim = &d;
                    break;
                }
            }
            if (dim == nullptr) {
                return fail(XPERT_ERR_MODEL_SHAPE);
            }
            const std::string rule =
                dim->contains("missing_rule") ? dim->at("missing_rule").get_string() : std::string{};
            if (rule == "safe_abstain") {
                return fail(XPERT_ERR_FEEDBACK_RANGE); // safe_abstain, so abstain
            }
            if (rule.empty()) {
                return fail(XPERT_ERR_FEEDBACK_RANGE); // weight_missing, so abstain
            }
            // m0_fallback, so carry on
        }
        return m0_fallback(model, attr, obs_idx, missing);
    }

    // Nothing missing: marginalise over the upstream dimensions, or use the single cell when there are none
    bool has_upstream = false;
    for (const auto& d : dims) {
        const std::string kind = d.contains("kind") ? d.at("kind").get_string() : "observed";
        if (kind == "upstream") {
            has_upstream = true;
            break;
        }
    }
    if (!has_upstream) {
        std::vector<std::int64_t> sizes;
        sizes.reserve(dims.size());
        for (const auto& d : dims) {
            sizes.push_back(dim_size(model, d));
        }
        std::vector<std::int64_t> idxs;
        idxs.reserve(dims.size());
        for (const auto& d : dims) {
            const std::string name = d.contains("name") ? d.at("name").get_string() : std::string{};
            idxs.push_back(obs_idx.at(name));
        }
        return cell_dist(attr, ravel(idxs, sizes));
    }
    return marginalize(model, attr, obs_idx, dists);
}

/**
 * @brief [en] Evaluate the deterministic gate, whose `positive_when` is `[path, op, value]`. An absent observation abstains rather than passing.
 * @brief [zh] 确定性门判定（positive_when 为 [path, op, value]）。观测缺失时弃权，而不是判为通过。
 */
inline Expected<bool> eval_deterministic_gate(const Json& obs, const Json& gate) {
    const Json& pw = gate.at("positive_when");
    const std::string path = pw.at(0).get_string();
    const std::string op = pw.at(1).get_string();
    const Json& rhs = pw.at(2);

    const std::string field = split_field(path);

    if (op == "not_in") {
        if (!obs.contains(field)) {
            return fail(XPERT_ERR_FEEDBACK_RANGE);
        }
        const Json& wrap = obs.at(field);
        if (!wrap.is_object() || wrap.at("available").get_int() != 1) {
            return fail(XPERT_ERR_FEEDBACK_RANGE);
        }
        const Json& v = wrap.at("value");
        for (const auto& x : rhs.arr) {
            if (json_equal(v, x)) {
                return false;
            }
        }
        return true;
    }
    if (op == "==") {
        if (!obs.contains(field)) {
            return fail(XPERT_ERR_FEEDBACK_RANGE);
        }
        return json_equal(obs.at(field), rhs);
    }
    return fail(XPERT_ERR_MODEL_SHAPE);
}

/**
 * @brief [en] Read the target attribute's value: the `idx`-th entry of its support.
 * @brief [zh] 取目标属性的值：support 的第 idx 项。
 */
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

/**
 * @brief [en] Infer one attribute into a value and a probability; an abstention comes back with `valid` false.
 * @brief [zh] 单属性推理 → (完整输出域里的值, 概率)；弃权时 valid 为 false。
 */
inline Expected<AttrDist> infer_attribute(const Model& model, const Json& obs, const std::string& target,
                                          const std::map<std::string, AttrDist>& dists) {
    const auto it = model.attributes.find(target);
    if (it == model.attributes.end()) {
        return fail(XPERT_ERR_MODEL_SHAPE);
    }
    const Attribute& attr = it->second;

    AttrDist out;
    out.valid = false;

    if (attr.gate.is_null()) {
        auto p = conditional_dist(model, obs, attr, dists);
        if (!p.has_value()) {
            out.valid = false;
            return out; // abstain
        }
        out.values = support_values(attr);
        out.probs = p.value();
        out.valid = true;
        return out;
    }

    const std::string gate_type = attr.gate.contains("type") ? attr.gate.at("type").get_string() : "deterministic";

    if (gate_type == "probabilistic") {
        const std::string upstream =
            attr.gate.contains("upstream") ? attr.gate.at("upstream").get_string() : std::string{};
        const auto up_it = dists.find(upstream);
        if (up_it == dists.end() || !up_it->second.valid) {
            out.valid = false;
            return out; // the upstream dimension abstained
        }
        const AttrDist& up = up_it->second;
        const Json& rhs = attr.gate.at("positive_when").at(2);
        float p_pos = 0.0f;
        for (std::size_t i = 0; i < up.values.size(); ++i) {
            if (json_equal(up.values[i], rhs)) {
                p_pos = up.probs[i];
                break;
            }
        }
        const float p_neg = 1.0f - p_pos;
        if (p_pos <= 0.0f) {
            // The gate is fully closed, so the sentinel is the answer
            out.values = {attr.gate.at("else_value")};
            out.probs = {1.0f};
            out.valid = true;
            return out;
        }
        auto p_cond = conditional_dist(model, obs, attr, dists);
        if (!p_cond.has_value()) {
            out.valid = false;
            return out;
        }
        const std::vector<Json> sv = support_values(attr);
        out.values.reserve(sv.size() + 1);
        out.probs.reserve(sv.size() + 1);
        out.values.push_back(attr.gate.at("else_value"));
        out.probs.push_back(p_neg);
        for (std::size_t i = 0; i < sv.size(); ++i) {
            out.values.push_back(sv[i]);
            out.probs.push_back(p_pos * p_cond.value()[i]);
        }
        out.valid = true;
        return out;
    }

    // deterministic
    auto gate_open = eval_deterministic_gate(obs, attr.gate);
    if (!gate_open.has_value()) {
        out.valid = false;
        return out; // the gate observation is missing, so abstain
    }
    if (!gate_open.value()) {
        out.values = {attr.gate.at("else_value")};
        out.probs = {1.0f};
        out.valid = true;
        return out;
    }
    auto p_cond = conditional_dist(model, obs, attr, dists);
    if (!p_cond.has_value()) {
        out.valid = false;
        return out;
    }
    const std::vector<Json> sv = support_values(attr);
    out.values.reserve(sv.size() + 1);
    out.probs.reserve(sv.size() + 1);
    out.values.push_back(attr.gate.at("else_value"));
    out.probs.push_back(0.0f);
    for (std::size_t i = 0; i < sv.size(); ++i) {
        out.values.push_back(sv[i]);
        out.probs.push_back(p_cond.value()[i]);
    }
    out.valid = true;
    return out;
}

/**
 * @brief [en] The list of values a caller may choose: the full output domain intersected with the mask. It is static, so it does not follow what the gate predicts.
 * @brief [zh] 调用方可选的取值列表：完整输出域与 mask 的交集。它是静态的，不随门控的预测变化。
 */
inline std::vector<Json> build_options(const Model& model, const Json& obs, const Attribute& attr) {
    const Json else_value = attr.gate.contains("else_value") ? attr.gate.at("else_value") : Json::null();
    const std::vector<Json> sv = support_values(attr);
    std::vector<Json> base;
    if (!else_value.is_null()) {
        base.push_back(else_value);
    }
    for (const auto& v : sv) {
        base.push_back(v);
    }

    if (attr.arrays.count("mask") == 0) {
        return base;
    }
    const Array& mask = attr.arrays.at("mask");

    // The single-cell mask when every observed dimension was located; anything missing gets the conservative mask
    const auto& dims = attr.condition_schema.arr;
    std::map<std::string, std::int64_t> obs_idx;
    std::vector<std::string> missing;
    bool has_upstream = false;
    for (const auto& d : dims) {
        const std::string kind = d.contains("kind") ? d.at("kind").get_string() : "observed";
        if (kind == "upstream") {
            has_upstream = true;
            continue;
        }
        const int idx = locate_observed_dim(model, obs, d);
        const std::string name = d.contains("name") ? d.at("name").get_string() : std::string{};
        if (idx < 0) {
            missing.push_back(name);
        } else {
            obs_idx[name] = idx;
        }
    }
    if (has_upstream) {
        return base; // the training materialisation already filtered the upstream mask, so base is enough
    }

    std::vector<float> cmask;
    if (!missing.empty()) {
        cmask = conservative_mask(model, attr, obs_idx, missing);
    } else {
        std::vector<std::int64_t> sizes;
        sizes.reserve(dims.size());
        for (const auto& d : dims) {
            sizes.push_back(dim_size(model, d));
        }
        std::vector<std::int64_t> idxs;
        idxs.reserve(dims.size());
        for (const auto& d : dims) {
            const std::string name = d.contains("name") ? d.at("name").get_string() : std::string{};
            idxs.push_back(obs_idx.at(name));
        }
        const std::int64_t cell = ravel(idxs, sizes);
        const std::int64_t k = dist_size(mask);
        cmask.resize(static_cast<std::size_t>(k));
        for (std::int64_t i = 0; i < k; ++i) {
            cmask[static_cast<std::size_t>(i)] =
                mask.shape.size() == 2 ? static_cast<float>(mask.i2(cell, i)) : static_cast<float>(mask.i1(i));
        }
    }

    std::vector<Json> out;
    for (std::size_t i = 0; i < base.size() && i < cmask.size(); ++i) {
        if (cmask[i] > 0.0f) {
            out.push_back(base[i]);
        }
    }
    return out;
}

/**
 * @brief [en] The field name an observed dimension is keyed by: `observed_attributes.material` becomes `material`.
 * @brief [zh] 观测维取键所用的字段名：observed_attributes.material 取成 material。
 *
 * @note [en] Only an `observed` dimension comes from the request; an `upstream` dimension is produced by inference itself and is not part of the check.
 * @note [zh] 只有 observed 维来自请求；upstream 维由推理自己给出，不参与校验。
 */
inline std::string_view observed_field(std::string_view source) {
    const auto dot = source.rfind('.');
    return dot == std::string_view::npos ? source : source.substr(dot + 1);
}

/**
 * @brief [en] Unwrap one observation from the request into a bare value; an absent field, `available` 0 and null all answer false.
 * @brief [zh] 把请求里的一个观测值解包成裸值；字段缺失、available=0、null，三者都回答 false。
 */
inline bool unwrap_observed(const Json& obj, bool binarize, Json& value) {
    if (obj.is_object()) {
        if (obj.at("available").get_int() != 1) {
            return false;
        }
        value = obj.at("value");
        return !value.is_null();
    }
    if (binarize) {
        return false; // a binarised dimension accepts only a wrapped object
    }
    value = obj;
    return value.is_number();
}

/**
 * @brief [en] Whether a request is valid: **derived from the model's `condition_schema`**, with no domain's field names in it.
 * @brief [zh] 请求有效性：从 model 的 condition_schema 派生，不含任何域名字。
 *
 * @warning [en] The old implementation hardcoded the washing machine's contract (it demanded `weight_kg` and `material`), so any other domain calling `infer` got `XPERT_ERR_FEEDBACK_RANGE` -- "changing domain is changing one model.bin" was false inside the engine. Each observed dimension now declares how its absence is handled: `m0_fallback` is a soft dimension, where absence or an out-of-vocabulary value is allowed and the locating code falls back; `safe_abstain` is a hard one, where absence abstains and the whole request fails; and the default (`null`) is physically required, where absence is refused and the value must lie inside the declared domain.
 * @warning [zh] 旧实现把洗衣机的契约写死在引擎里（要求 weight_kg 与 material），于是任何别的域调 infer 都得到 XPERT_ERR_FEEDBACK_RANGE——「换域 = 换一份 model.bin」这句话在引擎里不成立。现在每个观测维自己声明它怎么处理缺失：m0_fallback 是软维，缺失或取值域外都允许，交给定位逻辑回退；safe_abstain 是硬维，缺失即弃权，整个请求失败；缺省（null）则为物理必需，缺失即拒绝，取值必须在声明域内。
 *
 * @note [en] The domain check runs only for a required dimension: a categorical value must lie in `shared.vocabularies[domain]`, and a binned one strictly **inside** `shared.condition_binning[domain]`, so the lower edge itself is not a usable value. That is the washing machine's refusal of a weight of zero or less, and it no longer needs to be called a weight. A soft dimension that carries a value is not checked here at all: `m0_fallback` means "read what you can and retreat otherwise", and turning that into a refusal would make a value outside a vocabulary an error rather than the fallback it is.
 * @note [zh] 取值域检查只对必需维做：categorical 必须落在 shared.vocabularies[domain] 内，binned 必须严格落在 shared.condition_binning[domain] 的内部，因此下边界本身不是可用值。这正是洗衣机对「重量为零或更小」的拒绝，而它现在不需要被叫做重量。带值的软维不在这里校验：m0_fallback 的语义就是「读不到就退」，把它判成拒绝会让词表外的取值从回退变成报错。
 */
inline xpert_err_t validate_request(const Model& model, const Json& obs) {
    for (const auto& attr_kv : model.attributes) {
        const Json& schema = attr_kv.second.condition_schema;
        if (!schema.is_array()) {
            continue;
        }
        for (const Json& dim : schema.arr) {
            if (!dim.is_object()) {
                continue;
            }
            const std::string source = dim.at("source").get_string();
            if (source.empty() || source.rfind("observed", 0) != 0) {
                continue;
            }
            const std::string field(observed_field(source));
            if (field.empty()) {
                continue;
            }
            const std::string rule = dim.at("missing_rule").get_string();
            const bool soft = rule == "m0_fallback";
            const bool binarize = dim.contains("binarize_members");

            bool present = obs.contains(field);
            Json value;
            if (present) {
                present = unwrap_observed(obs.at(field), binarize, value);
            }
            if (!present) {
                if (soft) {
                    continue; // a soft dimension that is missing falls back to m0
                }
                return XPERT_ERR_FEEDBACK_RANGE; // abstain, because it is physically required
            }
            if (soft || binarize) {
                continue; // out of domain is the locating logic's fallback; a binarised dimension lands on 0 or 1 either way
            }

            const std::string value_type = dim.at("value_type").get_string();
            const std::string domain = dim.at("domain").get_string();
            if (domain.empty()) {
                return XPERT_ERR_MODEL_SCHEMA;
            }
            if (value_type == "binned") {
                const Json& edges = model.shared.at("condition_binning").at(domain);
                if (!edges.is_array() || edges.arr.size() < 2) {
                    return XPERT_ERR_MODEL_SCHEMA;
                }
                if (!value.is_number()) {
                    return XPERT_ERR_FEEDBACK_RANGE;
                }
                const float v = static_cast<float>(value.get_float());
                const float lo = static_cast<float>(edges.arr.front().get_float());
                const float hi = static_cast<float>(edges.arr.back().get_float());
                if (!(v > lo) || v != v || v > hi) { // the lower edge is unusable, or NaN, or past the top
                    return XPERT_ERR_FEEDBACK_RANGE;
                }
                continue;
            }

            const Json& vocab = model.shared.at("vocabularies").at(domain);
            if (!vocab.is_array()) {
                return XPERT_ERR_MODEL_SCHEMA;
            }
            bool in_vocab = false;
            for (const Json& candidate : vocab.arr) {
                if (json_equal(candidate, value)) {
                    in_vocab = true;
                    break;
                }
            }
            if (!in_vocab) {
                return XPERT_ERR_FEEDBACK_RANGE;
            }
        }
    }
    return XPERT_OK;
}

/**
 * @brief [en] Infer every attribute, walking `topology_order` in order, so a downstream attribute marginalises the upstream dimensions it depends on.
 * @brief [zh] 全属性推理：按 topology_order 串行，下游属性对它依赖的上游维做边缘化。
 */
inline Expected<Recommendation> infer(const Model& model, const InferenceRequest& request) {
    const xpert_err_t verr = validate_request(model, request);
    if (verr != XPERT_OK) {
        return fail(verr);
    }

    std::map<std::string, AttrDist> dists;
    for (const auto& target : model.topology_order) {
        auto r = infer_attribute(model, request, target, dists);
        if (!r.has_value()) {
            return fail(r.error());
        }
        dists[target] = r.value();
    }

    Recommendation out;
    out.values.kind = Json::Kind::Object;
    out.options.kind = Json::Kind::Object;
    out.dists.kind = Json::Kind::Object;
    for (const auto& target : model.topology_order) {
        const AttrDist& d = dists.at(target);
        if (!d.valid) {
            out.values.obj[target] = Json::null();
            out.options.obj[target] = Json::null();
            out.dists.obj[target] = Json::null();
            continue;
        }
        out.values.obj[target] = d.values[static_cast<std::size_t>(argmax_index(d.probs))];
        const auto it = model.attributes.find(target);
        if (it != model.attributes.end()) {
            out.options.obj[target].kind = Json::Kind::Array;
            for (const auto& o : build_options(model, request, it->second)) {
                out.options.obj[target].arr.push_back(o);
            }
        }

        // The distribution over the whole output domain: values (the full range, gate sentinel included) with probs aligned to them.
        Json dist;
        dist.kind = Json::Kind::Object;
        Json dv;
        dv.kind = Json::Kind::Array;
        dv.arr.reserve(d.values.size());
        for (const auto& v : d.values) {
            dv.arr.push_back(v);
        }
        Json dp;
        dp.kind = Json::Kind::Array;
        dp.arr.reserve(d.probs.size());
        for (const float p : d.probs) {
            Json pj;
            pj.kind = Json::Kind::Float;
            pj.as_float = static_cast<double>(p);
            dp.arr.push_back(pj);
        }
        dist.obj["values"] = std::move(dv);
        dist.obj["probs"] = std::move(dp);
        out.dists.obj[target] = std::move(dist);
    }
    return out;
}

} // namespace xpert::bayes
