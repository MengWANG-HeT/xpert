#pragma once

/**
 * @ingroup group_platform
 * @file clock.hpp
 *
 * @brief [en] The monotonic millisecond clock and the non-busy sleep a port supplies.
 * @brief [zh] 移植方提供的两个平台原语：单调毫秒时钟与非忙等睡眠。
 * @warning [en] Neither call returns a status, so a port that never supplied them reads like one that did: the bare-metal fallback returns zero from `now_ms()` and does nothing in `sleep_for_ms()`, and an interval measured across them is zero rather than an error.
 * @warning [zh] 两个调用都不返回状态，于是"没提供"与"提供了"在调用方看来一样：裸机兜底让 `now_ms()` 返回 0、让 `sleep_for_ms()` 什么也不做，跨它测出的间隔是 0 而不是一个错误。
 * @note [en] Both names are declarations only; the definitions live in `src/platform/clock.cpp`, where the POSIX branch reads the steady clock and re-issues a sleep that a signal interrupted.
 * @note [zh] 两个名字都只是声明；定义在 `src/platform/clock.cpp`，其中 POSIX 分支读稳定时钟，并在睡眠被信号打断后续睡。
 * @since 0.1.0
 */

#include <cstdint>

namespace xpert::platform {

/**
 * @brief [en] A monotonic clock in milliseconds that never goes backwards. A SoC reads `clock_gettime(CLOCK_MONOTONIC)`; an MCU supplies its own tick.
 * @brief [zh] 单调时钟（毫秒，不可回拨）。SoC：clock_gettime(CLOCK_MONOTONIC)；MCU：宿主注入 tick。
 */
std::uint64_t now_ms();

/**
 * @brief [en] A sleep that does not busy-wait. A SoC uses `nanosleep`; an MCU implements it with a timer, because the library never spins.
 * @brief [zh] 非忙等睡眠。SoC：nanosleep；MCU：宿主定时器实现（库不提供忙等）。
 */
void sleep_for_ms(std::uint32_t ms);

} // namespace xpert::platform
