#pragma once

/**
 * @brief xpert 平台时钟与睡眠原语（T-54）。
 *
 * 表现层响应节奏的等待原语：SoC 用 `clock_gettime(CLOCK_MONOTONIC)` +
 * `nanosleep`（不忙等）；MCU 裸机无 OS，`sleep_for_ms` 由宿主定时器注入
 * （库不忙等、不占控制周期、不进入安全/执行路径）。
 *
 * @since 0.1
 */

#include <cstdint>

namespace xpert::platform {

/** 单调时钟（毫秒，不可回拨）。SoC：clock_gettime(CLOCK_MONOTONIC)；MCU：宿主注入 tick。 */
std::uint64_t now_ms();

/** 非忙等睡眠。SoC：nanosleep；MCU：宿主定时器实现（库不提供忙等）。 */
void sleep_for_ms(std::uint32_t ms);

} // namespace xpert::platform
