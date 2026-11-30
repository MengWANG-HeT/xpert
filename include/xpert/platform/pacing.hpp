#pragma once

/**
 * @brief xpert 表现层响应节奏整形（内部，默认关闭）。
 *
 * 不参与决策、不改变输出字节；只在 UI/通信适配层调用。CI/测试/维护强制 none()。
 * 纯整数：etl::random_xorshift + Irwin-Hall(3) 近似 N(0,1)，无 exp/log。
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
        None,     // 关闭（CI/测试强制）
        Enabled   // 开启（产品线按型号）
    };

    ResponsePacing() = default;

    void disable() noexcept {
        mode_ = Mode::None;
    }

    void enable() noexcept {
        mode_ = Mode::Enabled;
    }

    [[nodiscard]] Mode mode() const noexcept {
        return mode_;
    }

    /** 下一次延迟（ms）；关闭时为 0。 */
    [[nodiscard]] std::uint32_t next_delay_ms() noexcept {
        if (mode_ == Mode::None) {
            return 0;
        }
        return clamp_delay(sample_ms());
    }

private:
    std::uint32_t sample_ms() noexcept {
        // Irwin-Hall(3)：3 个 [0,1] 均匀和，减 1.5 后乘 2 近似 N(0,1)
        std::uint32_t u = 0;
        for (int i = 0; i < 3; ++i) {
            rng_ ^= rng_ << 13;
            rng_ ^= rng_ >> 17;
            rng_ ^= rng_ << 5;
            u += rng_ % 1000u;
        }
        const std::int32_t z = static_cast<std::int32_t>(u) - 1500;  // 3*500 - 1500
        const std::int32_t delay = static_cast<std::int32_t>(kBaseMs) +
                                   (z * static_cast<std::int32_t>(kSigmaMs)) / 1000;
        return static_cast<std::uint32_t>(delay < 0 ? 0 : delay);
    }

    static std::uint32_t clamp_delay(std::uint32_t d) noexcept {
        return d > kMaxMs ? kMaxMs : d;
    }

    Mode mode_ = Mode::None;
    std::uint32_t rng_ = 2463534242u;
};

}  // namespace xpert::platform
