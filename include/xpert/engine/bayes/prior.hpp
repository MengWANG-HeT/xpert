#pragma once

/**
 * @brief xpert 贝叶斯引擎：prior_strength + DirectPrior 注入（C1）。
 *
 * 公式：alpha[c, k] = base_prior + (k == k* ? prior_strength : 0)。
 * prior_strength → ∞ 行为等价规则引擎（结构独立）。
 *
 * @since 0.1
 */

#include <cstdint>

#include "xpert/engine/bayes/model.hpp"

namespace xpert::bayes {

/** 直接先验注入：把专家在条件 cell 下推荐的档位 k_star 编码为浓度。 */
inline void inject_direct_prior(Array& alpha, std::int64_t cell, std::int64_t k_star, float base_prior,
                                float prior_strength) {
    const std::int64_t k = alpha.shape.empty() ? 0 : alpha.shape.back();
    for (std::int64_t i = 0; i < k; ++i) {
        const float v = base_prior + ((i == k_star) ? prior_strength : 0.0f);
        if (alpha.shape.size() == 2) {
            alpha.f32[static_cast<std::size_t>(cell * k + i)] = v;
        } else {
            alpha.f32[static_cast<std::size_t>(i)] = v;
        }
    }
}

}  // namespace xpert::bayes
