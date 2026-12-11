#pragma once

/**
 * @ingroup group_core
 * @file modality.hpp
 *
 * @brief [en] One field, three states: observed with a value, unknown, and not applicable.
 * @brief [zh] 一个字段的三种状态：已观测并携带值、未知、不适用。
 * @warning [en] `value()` never looks at the state: on an `Unknown` or `NotApplicable` modal it returns the value-initialised payload, the same value `observed(T{})` would store, and nothing in the type requires a caller to consult `state()` first.
 * @warning [zh] `value()` 从不检查状态：在 `Unknown` 或 `NotApplicable` 的模态上，它返回值初始化的载荷，也就是 `observed(T{})` 会存下的同一个值；而类型并不要求调用方先看 `state()`。
 * @warning [en] `value()` returns a reference into the object rather than a copy: it is valid only while that `Modal` lives, and nothing in the type ties the two lifetimes together.
 * @warning [zh] `value()` 返回的是指向对象内部的引用而非副本：它只在该 `Modal` 存活期间有效，类型本身没有把两个生命周期绑在一起。
 * @note [en] There is no public constructor and no default one: every instance comes from `observed`, `unknown` or `not_applicable`, so a field is never left uninitialised.
 * @note [zh] 没有公开构造函数，也没有默认构造函数：每个实例都来自 `observed`、`unknown` 或 `not_applicable`，字段不会停留在未初始化状态。
 * @since 0.1.0
 */

#include <cstdint>
#include <utility>

namespace xpert {

template <typename T> class Modal {
  public:
    enum class State : std::uint8_t { Observed, Unknown, NotApplicable };

    /**
     * @brief [en] Observed: it carries a value.
     * @brief [zh] 已观测：携带值。
     */
    static Modal observed(T v) noexcept { return Modal(State::Observed, std::move(v)); }

    /**
     * @brief [en] Unknown: this is what drives the conservative branch.
     * @brief [zh] 未知：驱动保守分支。
     */
    static Modal unknown() noexcept { return Modal(State::Unknown, T{}); }

    /**
     * @brief [en] Not applicable: the field does not apply to this kind of item, which is not the same as unknown.
     * @brief [zh] 不适用：该字段对本品类不适用（与 Unknown 区分）。
     */
    static Modal not_applicable() noexcept { return Modal(State::NotApplicable, T{}); }

    [[nodiscard]] State state() const noexcept { return state_; }

    /**
     * @brief [en] Meaningful only when observed; any other state returns a value-initialised `T` whose content is not defined and must not be relied on.
     * @brief [zh] 仅 Observed 有效；其它状态返回 value-initialized 值（语义未定义，勿依赖）。
     */
    [[nodiscard]] const T& value() const noexcept { return value_; }

    [[nodiscard]] bool is_observed() const noexcept { return state_ == State::Observed; }

  private:
    Modal(State s, T v) noexcept : state_(s), value_(std::move(v)) {}

    State state_;
    T value_;
};

} // namespace xpert
