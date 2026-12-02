/* xpert 平台时钟与睡眠原语（T-54，不忙等）。 */

// 在所有系统头之前声明 POSIX 特性级，解锁 macOS/Linux 的 usleep/nanosleep。
#define _POSIX_C_SOURCE 200809L // NOLINT(cppcoreguidelines-macro-usage)

#include "xpert/platform/clock.hpp"

// SoC（macOS/Linux/Unix）：纯 C++ steady_clock + POSIX 睡眠。
// 注意：macOS 不定义 __unix__，只定义 __APPLE__/__MACH__，必须显式覆盖。
#if defined(__APPLE__) || defined(__linux__) || defined(__unix__)

#include <chrono>

namespace xpert::platform {

std::uint64_t now_ms() {
    using clock = std::chrono::steady_clock; // 等价 CLOCK_MONOTONIC，跨平台
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(clock::now().time_since_epoch()).count());
}

} // namespace xpert::platform

#if defined(__APPLE__)
#include <unistd.h>
namespace xpert::platform {
void sleep_for_ms(std::uint32_t ms) { ::usleep(static_cast<useconds_t>(ms) * 1000u); }
} // namespace xpert::platform
#else
#include <cerrno>
#include <time.h>
namespace xpert::platform {
void sleep_for_ms(std::uint32_t ms) {
    struct timespec req{};
    req.tv_sec = static_cast<time_t>(ms / 1000u);
    req.tv_nsec = static_cast<long>(ms % 1000u) * 1000000L;
    // nanosleep 可被信号打断；循环补足剩余，保证至少睡满 ms（不忙等）。
    while (::nanosleep(&req, &req) != 0 && errno == EINTR) {
    }
}
} // namespace xpert::platform
#endif // __APPLE__

#else // 裸机（Cortex-M 等）无 OS：宿主定时器 HAL 注入，本 TU 不忙等。

namespace xpert::platform {
// 占位实现仅保证裸机链接；实际产品线由宿主覆盖 now_ms/sleep_for_ms。
std::uint64_t now_ms() { return 0u; }
void sleep_for_ms(std::uint32_t /*ms*/) {}
} // namespace xpert::platform

#endif // __APPLE__ || __linux__ || __unix__
