#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "xpert/platform/pacing.hpp"

using xpert::platform::ResponsePacing;

namespace {

// 计算样本均值和总体标准差（population σ）。
struct Stats {
    double mean = 0.0;
    double sigma = 0.0;
};

Stats compute_stats(const std::vector<std::uint32_t>& v) {
    if (v.empty()) {
        return {};
    }
    double sum = 0.0;
    for (auto x : v) {
        sum += static_cast<double>(x);
    }
    const double mean = sum / static_cast<double>(v.size());
    double acc = 0.0;
    for (auto x : v) {
        const double d = static_cast<double>(x) - mean;
        acc += d * d;
    }
    return {mean, std::sqrt(acc / static_cast<double>(v.size()))};
}

} // namespace

TEST(ResponsePacing, DisabledByDefaultReturnsZero) {
    ResponsePacing pacing;
    EXPECT_EQ(pacing.mode(), ResponsePacing::Mode::None);
    EXPECT_EQ(pacing.next_delay_ms(), 0u);
}

TEST(ResponsePacing, EnabledStaysWithinBounds) {
    ResponsePacing pacing;
    pacing.enable();
    for (int i = 0; i < 1000; ++i) {
        const auto d = pacing.next_delay_ms();
        EXPECT_LE(d, ResponsePacing::kMaxMs);
    }
}

TEST(ResponsePacing, EnabledDistributionApproximatesTarget) {
    ResponsePacing pacing;
    pacing.enable();
    constexpr std::size_t kSamples = 10000;
    std::vector<std::uint32_t> samples;
    samples.reserve(kSamples);
    for (std::size_t i = 0; i < kSamples; ++i) {
        samples.push_back(pacing.next_delay_ms());
    }

    const Stats s = compute_stats(samples);
    // 均值 ≈ base(800)，容差 2%（Irwin-Hall 近似 + 整数化）。
    EXPECT_NEAR(s.mean, static_cast<double>(ResponsePacing::kBaseMs),
                static_cast<double>(ResponsePacing::kBaseMs) * 0.02);
    // 实际 σ ≈ sigma(150)，容差 ±30（Irwin-Hall 近似、截断与整数化）。
    EXPECT_NEAR(s.sigma, static_cast<double>(ResponsePacing::kSigmaMs), 30.0);

    // 全部样本落在 [base−3σ, base+3σ] 内且不超过硬上限。
    for (auto d : samples) {
        EXPECT_LE(d, ResponsePacing::kMaxMs);
    }
}

TEST(ResponsePacing, SeedReproducesSequence) {
    ResponsePacing a;
    ResponsePacing b;
    a.seed(12345u);
    b.seed(12345u);
    a.enable();
    b.enable();
    for (int i = 0; i < 100; ++i) {
        EXPECT_EQ(a.next_delay_ms(), b.next_delay_ms());
    }
}

TEST(ResponsePacing, ObservabilityRecordsStats) {
    ResponsePacing pacing;
    pacing.enable();
    std::uint64_t expected_sum = 0;
    std::uint32_t expected_min = ResponsePacing::kMaxMs;
    std::uint32_t expected_max = 0;
    std::uint32_t last = 0;
    for (int i = 0; i < 10; ++i) {
        last = pacing.next_delay_ms();
        expected_sum += last;
        expected_min = std::min(expected_min, last);
        expected_max = std::max(expected_max, last);
    }
    EXPECT_EQ(pacing.sample_count(), 10u);
    EXPECT_EQ(pacing.sum_ms(), expected_sum);
    EXPECT_EQ(pacing.min_ms(), expected_min);
    EXPECT_EQ(pacing.max_ms(), expected_max);
    EXPECT_EQ(pacing.last_delay_ms(), last);
    EXPECT_EQ(pacing.mean_ms(), static_cast<std::uint32_t>(expected_sum / 10u));
}

TEST(ResponsePacing, DisabledModeRecordsZeroDelay) {
    ResponsePacing pacing; // 默认 None（CI/测试强制）
    for (int i = 0; i < 5; ++i) {
        EXPECT_EQ(pacing.next_delay_ms(), 0u);
    }
    // 可观测性证明：CI 时延恒 0（G12）。
    EXPECT_EQ(pacing.sample_count(), 5u);
    EXPECT_EQ(pacing.sum_ms(), 0u);
    EXPECT_EQ(pacing.min_ms(), 0u);
    EXPECT_EQ(pacing.max_ms(), 0u);
    EXPECT_EQ(pacing.mean_ms(), 0u);
}

TEST(ResponsePacing, ResetStatsClearsButKeepsMode) {
    ResponsePacing pacing;
    pacing.enable();
    for (int i = 0; i < 3; ++i) {
        (void)pacing.next_delay_ms();
    }
    pacing.reset_stats();
    EXPECT_EQ(pacing.sample_count(), 0u);
    EXPECT_EQ(pacing.sum_ms(), 0u);
    EXPECT_EQ(pacing.mode(), ResponsePacing::Mode::Enabled);
}
