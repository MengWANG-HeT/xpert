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

/** 响应节奏（默认关闭）。 */
class ResponsePacing {
  public:
    /** 冻结默认参数（Q-09）。 */
    inline static constexpr std::uint32_t kBaseMs = 800;
    inline static constexpr std::uint32_t kSigmaMs = 150;
    inline static constexpr std::uint32_t kMaxMs = 1500;

    enum class Mode : std::uint8_t {
        None,   // 关闭（CI/测试强制）
        Enabled // 开启（产品线按型号）
    };

    ResponsePacing() = default;

    void disable() noexcept { mode_ = Mode::None; }

    void enable() noexcept { mode_ = Mode::Enabled; }

    [[nodiscard]] Mode mode() const noexcept { return mode_; }

    /** 重置随机种子（0 自动改为非 0），使序列可复现。 */
    void seed(std::uint32_t s) noexcept { rng_ = (s == 0u) ? 1u : s; }

    /** 下一次延迟（ms）；关闭时为 0。每次调用都计入统计（含关闭模式的 0）。 */
    [[nodiscard]] std::uint32_t next_delay_ms() noexcept {
        const std::uint32_t d = (mode_ == Mode::None) ? 0u : clamp_delay(sample_ms());
        // 可观测性：记录延迟分布，None 模式恒 0 亦可被证明（G12「CI 时延 0」）。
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

    // --- 可观测性（只读统计，不进决策路径） ---

    [[nodiscard]] std::uint32_t last_delay_ms() const noexcept { return last_; }
    [[nodiscard]] std::uint64_t sample_count() const noexcept { return count_; }
    [[nodiscard]] std::uint64_t sum_ms() const noexcept { return sum_; }
    [[nodiscard]] std::uint32_t min_ms() const noexcept { return min_; }
    [[nodiscard]] std::uint32_t max_ms() const noexcept { return max_; }
    [[nodiscard]] std::uint32_t mean_ms() const noexcept {
        return count_ == 0u ? 0u : static_cast<std::uint32_t>(sum_ / count_);
    }

    /** 清空统计（保留当前模式与随机状态）。 */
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
        // Irwin-Hall(3)：u = 3 个 [0,999] 的和（即 3 个 U(0,1) 的和 ×1000）。
        // 标准化 z = 2·(u/1000) − 3 近似 N(0,1)；delay = base + z·sigma。
        // 整数化 delay = base + (2u − 3000)·sigma/1000，实际 σ = sigma（150ms）。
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

    // 可观测统计（None 模式恒 0，Enabled 模式记录抖动分布）。
    std::uint32_t last_ = 0u;
    std::uint64_t count_ = 0u;
    std::uint64_t sum_ = 0u;
    std::uint32_t min_ = 0u;
    std::uint32_t max_ = 0u;
};

} // namespace xpert::platform
