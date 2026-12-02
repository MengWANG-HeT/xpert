/* xpert 平台时钟与睡眠原语：SoC/POSIX 实现（T-54，不忙等）。 */

// 必须在所有系统头之前定义：macOS 的 libc++ 默认 ANSI 级不暴露
// clock_gettime / nanosleep / CLOCK_MONOTONIC，需显式声明 POSIX 特性级。
#define _POSIX_C_SOURCE 200809L

#include "xpert/platform/clock.hpp"

// 裸机（Cortex-M 等）无 OS：now_ms / sleep_for_ms 由宿主定时器 HAL 注入，
// 本 TU 不提供忙等实现（不忙等约束）。SoC（POSIX：Linux/macOS）走下方实现。
#if defined(__unix__) || defined(__linux__)

#include <cerrno>
#include <time.h>

namespace xpert::platform {

std::uint64_t now_ms() {
    struct timespec ts{};
    if (::clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0u;
    }
    return static_cast<std::uint64_t>(ts.tv_sec) * 1000u + static_cast<std::uint64_t>(ts.tv_nsec) / 1000000u;
}

void sleep_for_ms(std::uint32_t ms) {
    struct timespec req{};
    req.tv_sec = static_cast<time_t>(ms / 1000u);
    req.tv_nsec = static_cast<long>(ms % 1000u) * 1000000L;
    // nanosleep 可被信号打断；循环补足剩余，保证至少睡满 ms（不忙等）。
    while (::nanosleep(&req, &req) != 0 && errno == EINTR) {
    }
}

} // namespace xpert::platform

#endif // __unix__ || __linux__
