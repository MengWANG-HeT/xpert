#pragma once

/**
 * @brief xpert 稳定 core：反馈证据契约（形式开放）。
 *
 * 反馈由宿主显式触发 `adapt(feedback)`，引擎不猜。证据形态开放：
 * `HumanSelection`（用户选值）或 `SensorReading`（传感器读数）。
 *
 * @since 0.1
 */

#include <cstdint>

#include "xpert/core/decision.hpp"
#include "xpert/core/names.hpp"

namespace xpert {

/** 反馈通道（形式开放）。 */
enum class FeedbackKind : std::uint8_t {
    HumanSelection,  // 用户选值（user_value / recommended_value / was_modified）
    SensorReading    // 传感器读数（带不确定性，依似然族更新）
};

/** 一条反馈证据。 */
struct Feedback {
    FeedbackKind kind = FeedbackKind::HumanSelection;

    /** 目标字段（attribute_id / canonical name）。 */
    Name field{};

    /** 用户选值或传感器读数。 */
    Value user_value{};

    /** 本次推荐值（HumanSelection 追溯 + 差分对齐）。 */
    Value recommended_value{};

    /** user_value != recommended_value 时为 true（确认偏置可观测钩子）。 */
    bool was_modified = false;
};

}  // namespace xpert
