#pragma once

/**
 * @ingroup group_platform
 * @file pacing.hpp
 *
 * @brief [en] A delay shaper for the presentation layer; off by default, repeatable once seeded.
 * @brief [zh] 表现层的延迟整形器：默认关闭，给定种子后可复现。
 * @warning [en] The name reads like a wait and it is not one: `next_delay_ms` only returns a duration, so nothing is delayed unless the caller waits, and the statistics count the values it returned rather than any time that actually passed.
 * @warning [zh] 这个名字读起来像等待，而它不是：`next_delay_ms` 只返回一个时长，除非调用方自己去等，否则什么都不会被延迟；统计记的是它返回过的值，而不是真实流逝的时间。
 * @note [en] The object starts disabled, and the generator's only entropy input is `seed`, which turns 0 into 1 so that two objects seeded alike stay repeatable.
 * @note [zh] 这个对象初始为关闭；发生器的唯一熵输入是 `seed`，它把 0 换成 1，于是同种子的两个对象保持可复现。
 * @since 0.1.0
 */

#include <cstdint>

namespace xpert::platform {

/**
 * @brief [en] The response pacing, which is off by default.
 * @brief [zh] 响应节奏，默认关闭。
 */
class ResponsePacing {
  public:
    /**
     * @brief [en] The frozen default parameters.
     * @brief [zh] 冻结的默认参数。
     */
    inline static constexpr std::uint32_t kBaseMs = 800; // Q-09: frozen.
    inline static constexpr std::uint32_t kSigmaMs = 150;
    inline static constexpr std::uint32_t kMaxMs = 1500;

    enum class Mode : std::uint8_t {
        None,   // off, which is what CI and the tests force
        Enabled // on, which the product line chooses per model
    };

    ResponsePacing() = default;

    void disable() noexcept { mode_ = Mode::None; }

    void enable() noexcept { mode_ = Mode::Enabled; }

    [[nodiscard]] Mode mode() const noexcept { return mode_; }

    /**
     * @brief [en] Reset the random seed, turning 0 into a non-zero value, so that a sequence can be reproduced.
     * @brief [zh] 重置随机种子，0 自动改为非 0，使序列可复现。
     */
    void seed(std::uint32_t s) noexcept { rng_ = (s == 0u) ? 1u : s; }

    /**
     * @brief [en] The next delay in milliseconds, which is 0 when pacing is off. Every call counts towards the statistics, the 0 of the off mode included.
     * @brief [zh] 下一次延迟，单位 ms；关闭时为 0。每次调用都计入统计，含关闭模式的那个 0。
     */
    [[nodiscard]] std::uint32_t next_delay_ms() noexcept {
        const std::uint32_t d = (mode_ == Mode::None) ? 0u : clamp_delay(sample_ms());
        // Observability: the delay distribution is recorded, so the all-zero None mode is something
        // that can be shown rather than merely asserted -- the gap the project tracks as G12.
        last_ = d;
        ++count_;
        sum_ += d;
        if (count_ == 1u || d < min_) {
            min_ = d;
        }
        if (count_ == 1u || d > max_) {
            max_ = d;
        }
        return d;
    }

    // --- observability: read-only statistics that never enter the decision path ---

    [[nodiscard]] std::uint32_t last_delay_ms() const noexcept { return last_; }
    [[nodiscard]] std::uint64_t sample_count() const noexcept { return count_; }
    [[nodiscard]] std::uint64_t sum_ms() const noexcept { return sum_; }
    [[nodiscard]] std::uint32_t min_ms() const noexcept { return min_; }
    [[nodiscard]] std::uint32_t max_ms() const noexcept { return max_; }
    [[nodiscard]] std::uint32_t mean_ms() const noexcept {
        return count_ == 0u ? 0u : static_cast<std::uint32_t>(sum_ / count_);
    }

    /**
     * @brief [en] Clear the statistics, keeping the current mode and random state.
     * @brief [zh] 清空统计，保留当前模式与随机状态。
     */
    void reset_stats() noexcept {
        last_ = 0u;
        count_ = 0u;
        sum_ = 0u;
        min_ = 0u;
        max_ = 0u;
    }

  private:
    std::uint32_t next_uniform() noexcept {
        rng_ ^= rng_ << 13;
        rng_ ^= rng_ >> 17;
        rng_ ^= rng_ << 5;
        return rng_;
    }

    std::uint32_t next_uniform_1000() noexcept { return next_uniform() % 1000u; }

    std::uint32_t sample_ms() noexcept {
        // Irwin-Hall(3): u is the sum of three values in [0, 999], which is three U(0,1) draws times
        // 1000. The standardised z = 2(u/1000) - 3 approximates N(0,1), so delay = base + z*sigma.
        // Carried out in integers, delay = base + (2u - 3000)*sigma/1000, and the sigma delivered is
        // the sigma asked for.
        std::uint32_t u = 0;
        for (int i = 0; i < 3; ++i) {
            u += next_uniform_1000();
        }
        const std::int32_t z2 = static_cast<std::int32_t>(u) * 2 - 3000;
        const std::int32_t delay =
            static_cast<std::int32_t>(kBaseMs) + (z2 * static_cast<std::int32_t>(kSigmaMs)) / 1000;
        return static_cast<std::uint32_t>(delay < 0 ? 0 : delay);
    }

    static std::uint32_t clamp_delay(std::uint32_t d) noexcept { return d > kMaxMs ? kMaxMs : d; }

    Mode mode_ = Mode::None;
    std::uint32_t rng_ = 2463534242u;

    // The observability counters: all zero under None, recording a jitter distribution under Enabled.
    std::uint32_t last_ = 0u;
    std::uint64_t count_ = 0u;
    std::uint64_t sum_ = 0u;
    std::uint32_t min_ = 0u;
    std::uint32_t max_ = 0u;
};

} // namespace xpert::platform
