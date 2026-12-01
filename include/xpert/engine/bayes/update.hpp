#pragma once

/**
 * @brief xpert 贝叶斯引擎：后验更新（adapt = alpha[cell, bin] += 1，level-1）。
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

/** user_value → support 索引；越界返回 -1。 */
inline int support_index(const Attribute& attr, const Json& value) {
    if (attr.support.contains("categories")) {
        const auto& cats = attr.support.at("categories").arr;
        for (std::size_t i = 0; i < cats.size(); ++i) {
            if (json_equal(cats[i], value)) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }
    const auto& edges = attr.support.at("bin_edges").arr;
    for (std::size_t b = 0; b + 1 < edges.size(); ++b) {
        const double lo = edges[b].get_float();
        const double hi = edges[b + 1].get_float();
        if ((lo + hi) / 2.0 == value.get_float()) {
            return static_cast<int>(b);
        }
    }
    return -1;
}

/** 反馈 → 原地更新 alpha[cell, bin] += 1（level-1）。返回 xpert_err_t。 */
inline xpert_err_t apply_feedback(Model& model, const BayesFeedback& feedback) {
    for (const auto& kv : feedback.selections.obj) {
        const std::string& target = kv.first;
        const Json& user_value = kv.second;

        auto attr_it = model.attributes.find(target);
        if (attr_it == model.attributes.end()) {
            return XPERT_ERR_MODEL_SHAPE;
        }
        Attribute& attr = attr_it->second;
        auto alpha_it = attr.arrays.find("alpha");
        if (alpha_it == attr.arrays.end()) {
            return XPERT_ERR_MODEL_SHAPE;
        }
        Array& alpha = alpha_it->second;

        const int bin = support_index(attr, user_value);
        if (bin < 0) {
            return XPERT_ERR_FEEDBACK_RANGE;
        }

        std::int64_t cell = 0;
        if (!attr.condition_schema.is_null() && !attr.condition_schema.empty()) {
            auto idxs = locate_condition(model, feedback.observed, attr);
            if (!idxs.has_value()) {
                return idxs.error();
            }
            std::vector<std::int64_t> sizes;
            sizes.reserve(attr.condition_schema.arr.size());
            for (const auto& dim : attr.condition_schema.arr) {
                sizes.push_back(dim_size(model, dim));
            }
            cell = ravel(idxs.value(), sizes);
        }

        if (alpha.shape.size() == 2) {
            const std::int64_t k = alpha.shape[1];
            const std::int64_t off = cell * k + bin;
            alpha.f32[static_cast<std::size_t>(off)] += 1.0f;
        } else {
            alpha.f32[static_cast<std::size_t>(bin)] += 1.0f;
        }
    }
    return XPERT_OK;
}

} // namespace xpert::bayes
