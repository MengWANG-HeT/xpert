#pragma once

/**
 * @ingroup group_bayes
 * @file prior.hpp
 *
 * @brief [en] DirectPrior injection: encode a preferred bin as a concentration, one cell per call.
 * @brief [zh] DirectPrior 注入：把一个偏好档位编码为浓度，一次一个 cell。
 * @warning [en] `k_star` is never validated: outside `[0, k)` no index matches, so every cell receives `base_prior` and the preferred bin is not encoded at all, with no return value to notice; an empty `shape` writes nothing for the same reason.
 * @warning [zh] `k_star` 从不校验：超出 `[0, k)` 时没有任何下标命中，于是每个 cell 只拿到 `base_prior`，偏好档位完全没有被编码，而且没有返回值可供察觉；空的 `shape` 出于同样的原因什么也不写。
 * @note [en] The write address is `cell * k + i` when `shape` has two dimensions and plain `i` otherwise, where `k` is `shape.back()`, and nothing checks that `f32` is that long.
 * @note [zh] 当 `shape` 是两维时写入地址是 `cell * k + i`，否则就是 `i`；其中 `k` 是 `shape.back()`，而没有任何地方检查 `f32` 有这么长。
 * @since 0.1.0
 */

#include <cstdint>

#include "xpert/engine/bayes/model.hpp"

namespace xpert::bayes {

/**
 * @brief [en] Direct-prior injection: the bin an expert prefers in one condition cell becomes a concentration.
 * @brief [zh] 直接先验注入：把专家在条件 cell 下推荐的档位 k_star 编码为浓度。
 */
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

} // namespace xpert::bayes
