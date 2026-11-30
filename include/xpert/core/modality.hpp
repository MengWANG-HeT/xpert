#pragma once

/**
 * @brief xpert 稳定 core：模态值 `Modal<T>`（三态，来源开放）。
 *
 * `Observed`（已观测）/ `Unknown`（未知）/ `NotApplicable`（不适用）。
 * 人类输入与传感器读数都归一化到 `Modal<T>`，框架不规定来源。
 *
 * @since 0.1
 */

#include <cstdint>
#include <utility>

namespace xpert {

template <typename T>
class Modal {
public:
    enum class State : std::uint8_t {
        Observed,
        Unknown,
        NotApplicable
    };

    /** 已观测：携带值。 */
    static Modal observed(T v) noexcept {
        return Modal(State::Observed, std::move(v));
    }

    /** 未知：驱动保守分支。 */
    static Modal unknown() noexcept {
        return Modal(State::Unknown, T{});
    }

    /** 不适用：该字段对本品类不适用（与 Unknown 区分）。 */
    static Modal not_applicable() noexcept {
        return Modal(State::NotApplicable, T{});
    }

    [[nodiscard]] State state() const noexcept {
        return state_;
    }

    /** 仅 Observed 有效；其它状态返回 value-initialized 值（语义未定义，勿依赖）。 */
    [[nodiscard]] const T& value() const noexcept {
        return value_;
    }

    [[nodiscard]] bool is_observed() const noexcept {
        return state_ == State::Observed;
    }

private:
    Modal(State s, T v) noexcept : state_(s), value_(std::move(v)) {}

    State state_;
    T value_;
};

}  // namespace xpert
