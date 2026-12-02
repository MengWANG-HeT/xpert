#pragma once

/**
 * @brief xpert 表现层响应节奏整形（内部，默认关闭）。
 *
 * 不参与决策、不改变输出字节；只在 UI/通信适配层调用。CI/测试/维护强制 none()。
 * 纯整数：手写 xorshift32 + Irwin-Hall(3) 近似 N(0,1)，无 exp/log；
 * 不用 etl::random_xorshift，因 etl/random.h 经 binary.h→limits.h 间接引入 <math.h>
 * （与 freestanding 干净相悖）。xorshift32 算法与 etl::random_xorshift 等价。
 *
 * @since 0.1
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
