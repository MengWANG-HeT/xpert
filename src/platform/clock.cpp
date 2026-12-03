/* xpert 平台时钟与睡眠原语（T-54，不忙等）。 */

// 在所有系统头之前声明 POSIX 特性级，解锁 macOS/Linux 的 usleep/nanosleep。
// 只能用宏：POSIX 规定它必须是被预处理器看见的宏，constexpr 在这里没有等价物。
#define _POSIX_C_SOURCE 200809L // NOLINT(cppcoreguidelines-macro-usage): POSIX 特性测试宏须在任何系统头前定义

#include "xpert/platform/clock.hpp"

// SoC（macOS/Linux/Unix/Windows）：纯 C++ steady_clock + 平台睡眠。
// 注意：macOS 不定义 __unix__，只定义 __APPLE__/__MACH__，必须显式覆盖。
// Windows 必须显式列出：漏掉它不会编译失败，而是掉进文件末尾那个"裸机"分支，
// 于是 now_ms() 恒为 0、sleep_for_ms() 什么都不做，而测试矩阵里没有 Windows leg（I23）。
#if defined(__APPLE__) || defined(__linux__) || defined(__unix__) || defined(_WIN32)

#include <chrono>

namespace xpert::platform {

std::uint64_t now_ms() {
    using clock = std::chrono::steady_clock; // 等价 CLOCK_MONOTONIC，跨平台
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(clock::now().time_since_epoch()).count());
}

} // namespace xpert::platform

#if defined(_WIN32)

// 标准库睡眠：不依赖 <windows.h>，也不引入 WIN32_LEAN_AND_MEAN 之类的宏污染。
#include <thread>
namespace xpert::platform {
void sleep_for_ms(std::uint32_t ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
} // namespace xpert::platform

#elif defined(__APPLE__)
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
