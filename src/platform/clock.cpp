/**
 * @ingroup group_platform
 * @file clock.cpp
 *
 * @brief [en] The two primitives `clock.hpp` declares: steady milliseconds and a non-busy sleep.
 * @brief [zh] `clock.hpp` 声明的两个原语：单调毫秒时钟与非忙等睡眠。
 * @warning [en] The last branch is reached by omission, and it cannot fail: a build where no port macro matched links against a `now_ms()` returning 0 and a `sleep_for_ms()` that does nothing, so an interval measured across them is 0 rather than an error.
 * @warning [zh] 最后一个分支靠"没匹配上"进入，且它无法报错：没有任何移植宏命中的构建会链接到返回 0 的 `now_ms()` 与什么都不做的 `sleep_for_ms()`，跨它测出的间隔是 0 而不是一个错误。
 * @warning [en] Windows is built but never tested: `ci-build-test.yml` builds `windows-latest` with the suite switched off, the full suite runs on Ubuntu and macOS only, and the sole caller of these two functions is `test_package/test/unit/clock_test.cpp` -- so the `_WIN32` branch is compiled and never executed.
 * @warning [zh] Windows 只构建、不受测：`ci-build-test.yml` 构建 `windows-latest` 时关掉了测试套件，完整套件只在 Ubuntu 与 macOS 上跑，而这两个函数的唯一调用方是 `test_package/test/unit/clock_test.cpp`——于是 `_WIN32` 分支被编译却从未被执行。
 * @since 0.1
 */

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
