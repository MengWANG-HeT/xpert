#pragma once

/**
 * @ingroup group_rule
 * @file thresholds.hpp
 *
 * @brief [en] Threshold roles and types: Safety and Engineering frozen, Preference updatable.
 * @brief [zh] 阈值角色与类型：Safety 与 Engineering 冻结，Preference 可更新。
 * @warning [en] The runtime half of the role guard is not wired in: `guard_learnable` is the only producer of `XPERT_ERR_ROLE` and nothing in the library calls it, so the compile-time refusal is the only one that runs here.
 * @warning [zh] 角色门禁的运行期那一半没有接线：`guard_learnable` 是 `XPERT_ERR_ROLE` 的唯一产生者，而库内没有任何代码调用它，所以在这里真正生效的只有编译期的那道拒绝。
 * @warning [en] `ExternalThreshold::update` takes any value and returns `void` without consulting `role`, and `role` is a `static constexpr` the type asserts about itself, so nothing at run time stops a `Safety` threshold from being held here and updated.
 * @warning [zh] `ExternalThreshold::update` 接受任意值并返回 `void`，从不查 `role`；而 `role` 是该类型对自身的 `static constexpr` 声明，所以运行期没有任何东西阻止把 `Safety` 阈值放进这个类型并更新它。
 * @note [en] `FrozenThreshold` refuses `Preference` at instantiation, and `ExternalThreshold` copies `fallback_` into `current_`, so `expected()` equals `fallback()` until the first `update`.
 * @note [zh] `FrozenThreshold` 在实例化时拒绝 `Preference`；`ExternalThreshold` 把 `fallback_` 复制进 `current_`，所以在第一次 `update` 之前 `expected()` 等于 `fallback()`。
 * @since 0.1.0
 */

#include <cstdint>

#include "xpert/api/xpert_api.h"

namespace xpert::rule {

/**
 * @brief [en] What a threshold is for: safety, engineering, or preference. Only a preference may be learned.
 * @brief [zh] 阈值角色：Safety（安全）/ Engineering（工程）/ Preference（偏好，唯一可学）。
 */
enum class ThresholdRole : std::uint8_t { Safety, Engineering, Preference };

/**
 * @brief [en] The runtime gate on the learning channel: anything that is not a preference is refused with `XPERT_ERR_ROLE`.
 * @brief [zh] 运行期学习通道门禁：非 Preference 一律拒绝（返回 XPERT_ERR_ROLE）。
 */
inline xpert_err_t guard_learnable(ThresholdRole role) {
    return role == ThresholdRole::Preference ? XPERT_OK : XPERT_ERR_ROLE;
}

/**
 * @brief [en] A frozen threshold, which cannot be learned: what safety and engineering limits use.
 * @brief [zh] 冻结阈值（不可学习）：Safety / Engineering 用。
 *
 * @note [en] Its degraded value is its frozen value, and it cannot be instantiated as the learnable channel -- the constraint is a `static_assert`, so a misuse does not compile.
 * @note [zh] 退化值等于冻结值；它不可实例化为可学习通道——该约束是 `static_assert`，用错编译不过。
 */
template <ThresholdRole Role, typename T> class FrozenThreshold {
  public:
    static_assert(Role != ThresholdRole::Preference, "Preference thresholds must use ExternalThreshold (learnable)");

    constexpr explicit FrozenThreshold(T value) noexcept : value_(value) {}

    [[nodiscard]] constexpr T value() const noexcept { return value_; }

    static constexpr ThresholdRole role = Role;
    static constexpr bool is_learnable = false;

  private:
    T value_;
};

/**
 * @brief [en] A safety threshold, which is never learned.
 * @brief [zh] Safety 阈值（永不学习）。
 */
template <typename T> using SafetyThreshold = FrozenThreshold<ThresholdRole::Safety, T>;

/**
 * @brief [en] An engineering threshold, which is never learned either.
 * @brief [zh] Engineering 阈值（永不学习）。
 */
template <typename T> using EngineeringThreshold = FrozenThreshold<ThresholdRole::Engineering, T>;

/**
 * @brief [en] A learnable threshold, available to preferences only, holding a fallback and a current value.
 * @brief [zh] 可学习阈值（仅 Preference）：fallback + 当前值。
 *
 * @note [en] With no feedback `expected()` equals `fallback()`, so a consumer that never receives any reads the value the pack declared.
 * @note [zh] 无反馈时 `expected()` 等于 `fallback()`，于是从未收到反馈的调用方读到的就是包声明的那个值。
 */
template <typename T> class ExternalThreshold {
  public:
    constexpr explicit ExternalThreshold(T fallback) noexcept : fallback_(fallback), current_(fallback) {}

    [[nodiscard]] constexpr T fallback() const noexcept { return fallback_; }

    [[nodiscard]] constexpr T expected() const noexcept { return current_; }

    /**
     * @brief [en] Move the current value: the preference channel.
     * @brief [zh] 更新当前值（Preference 通道）。
     */
    void update(T value) noexcept { current_ = value; }

    /**
     * @brief [en] Roll back to the frozen value.
     * @brief [zh] 回滚到冻结值。
     */
    void reset() noexcept { current_ = fallback_; }

    static constexpr ThresholdRole role = ThresholdRole::Preference;
    static constexpr bool is_learnable = true;

  private:
    T fallback_;
    T current_;
};

} // namespace xpert::rule
