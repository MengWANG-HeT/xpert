#include <gtest/gtest.h>

#include <cstdint>

#include "xpert/platform/clock.hpp"

using xpert::platform::now_ms;
using xpert::platform::sleep_for_ms;

TEST(PlatformClock, NowMsIsMonotonicNonDecreasing) {
    const std::uint64_t a = now_ms();
    const std::uint64_t b = now_ms();
    EXPECT_LE(a, b);
}

TEST(PlatformClock, SleepForMsAdvancesClock) {
    const std::uint64_t t0 = now_ms();
    sleep_for_ms(20);
    const std::uint64_t t1 = now_ms();
    // 至少接近请求时长（允许调度/时钟误差）；不早退、不立即返回。
    EXPECT_GE(t1 - t0, 15u);
}
