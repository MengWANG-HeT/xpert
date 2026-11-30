#pragma once

/**
 * @brief xpert 规则引擎：阈值分区（ThresholdRole / Fixed / Engineering / External）。
 *
 * 学习只在 Preference 行生效；Safety 永不学习（D-09）：编译期 static_assert +
 * 运行期 XPERT_ERR_ROLE 双重拒绝进入可更新通道。
 *
 * @since 0.1
 */

#include <cstdint>

#include "xpert/api/xpert_api.h"

namespace xpert::rule {

/** 阈值角色：Safety（安全）/ Engineering（工程）/ Preference（偏好，唯一可学）。 */
enum class ThresholdRole : std::uint8_t {
    Safety,
    Engineering,
    Preference
};

/** 运行期学习通道门禁：非 Preference 一律拒绝（返回 XPERT_ERR_ROLE）。 */
inline xpert_err_t guard_learnable(ThresholdRole role) {
    return role == ThresholdRole::Preference ? XPERT_OK : XPERT_ERR_ROLE;
}

/**
 * @brief 冻结阈值（不可学习）：Safety / Engineering 用。
 *
 * 退化值 == 冻结值（不变式 6）；不可实例化为可学习通道（编译期约束）。
 */
template <ThresholdRole Role, typename T>
class FrozenThreshold {
public:
    static_assert(Role != ThresholdRole::Preference,
                  "Preference thresholds must use ExternalThreshold (learnable)");

    constexpr explicit FrozenThreshold(T value) noexcept : value_(value) {}

    [[nodiscard]] constexpr T value() const noexcept {
        return value_;
    }

    static constexpr ThresholdRole role = Role;
    static constexpr bool is_learnable = false;

private:
    T value_;
};

/** Safety 阈值（永不学习，D-09）。 */
template <typename T>
using SafetyThreshold = FrozenThreshold<ThresholdRole::Safety, T>;

/** Engineering 阈值（永不学习）。 */
template <typename T>
using EngineeringThreshold = FrozenThreshold<ThresholdRole::Engineering, T>;

/**
 * @brief 可学习阈值（仅 Preference）：fallback + 当前值。
 *
 * 无反馈时 `expected() == fallback()`（不变式 6）。
 */
template <typename T>
class ExternalThreshold {
public:
    constexpr explicit ExternalThreshold(T fallback) noexcept : fallback_(fallback), current_(fallback) {}

    [[nodiscard]] constexpr T fallback() const noexcept {
        return fallback_;
    }

    [[nodiscard]] constexpr T expected() const noexcept {
        return current_;
    }

    /** 更新当前值（Preference 通道）。 */
    void update(T value) noexcept {
        current_ = value;
    }

    /** 回滚到冻结值。 */
    void reset() noexcept {
        current_ = fallback_;
    }

    static constexpr ThresholdRole role = ThresholdRole::Preference;
    static constexpr bool is_learnable = true;

private:
    T fallback_;
    T current_;
};

}  // namespace xpert::rule
