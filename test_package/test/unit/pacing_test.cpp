#include <gtest/gtest.h>

#include "xpert/platform/pacing.hpp"

using xpert::platform::ResponsePacing;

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
