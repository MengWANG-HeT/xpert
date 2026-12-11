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
 * @since 0.1.0
 */

// Declare the POSIX feature level before every system header, which is what unlocks usleep and
// nanosleep on macOS and Linux.
// A macro is the only way: POSIX requires it to be a macro the preprocessor sees, and constexpr
// has no equivalent here.
#define _POSIX_C_SOURCE 200809L // NOLINT(cppcoreguidelines-macro-usage): POSIX requires it before any header

#include "xpert/platform/clock.hpp"

// A general-purpose system -- macOS, Linux, Unix or Windows -- gets the plain C++ steady_clock plus a
// platform sleep.
// Note that macOS defines neither __unix__ nor a Windows macro, only __APPLE__ and __MACH__, so it has
// to be named on its own.
// Windows has to be listed too: leaving it out does not fail to compile, it falls into the baremetal
// branch at the end of the file, so now_ms() answers 0 forever and sleep_for_ms() does nothing -- and
// the test matrix has no Windows leg to notice.
#if defined(__APPLE__) || defined(__linux__) || defined(__unix__) || defined(_WIN32)

#include <chrono>

namespace xpert::platform {

std::uint64_t now_ms() {
    using clock = std::chrono::steady_clock; // the portable equivalent of CLOCK_MONOTONIC
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(clock::now().time_since_epoch()).count());
}

} // namespace xpert::platform

#if defined(_WIN32)

// The standard library sleep, which needs no <windows.h> and therefore drags in none of the macro
// pollution that WIN32_LEAN_AND_MEAN and its neighbours stand for.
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
    // nanosleep returns early on a signal, so the loop makes up the remainder and at least ms is always
    // slept, without spinning.
    while (::nanosleep(&req, &req) != 0 && errno == EINTR) {
    }
}
} // namespace xpert::platform
#endif // __APPLE__

#else // baremetal, a Cortex-M with no OS: the host timer HAL is injected and this unit never spins.

namespace xpert::platform {
// The placeholder exists so that a baremetal build links; a product overrides now_ms and
// sleep_for_ms from the host.
std::uint64_t now_ms() { return 0u; }
void sleep_for_ms(std::uint32_t /*ms*/) {}
} // namespace xpert::platform

#endif // __APPLE__ || __linux__ || __unix__
