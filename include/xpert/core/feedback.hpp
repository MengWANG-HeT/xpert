#pragma once

/**
 * @ingroup group_core
 * @file feedback.hpp
 *
 * @brief [en] Feedback evidence: a channel tag, the field, the observed and the recommended value.
 * @brief [zh] 反馈证据：一个通道标签、字段、观测值与推荐值。
 * @warning [en] Nothing derives `was_modified`: outside the tests, the only assignment in the library is the default at construction, so a record can be built with the flag true and two equal values, or with it false and two different ones.
 * @warning [zh] `was_modified` 不是被推导出来的：测试之外，本库唯一的赋值就是构造时的默认值，于是一条记录可以带着 true 而两个值相等，也可以带着 false 而两个值不同。
 * @warning [en] `FeedbackKind` only tags the record: both channels carry exactly the same five members, so nothing in the record says how confident a sensor reading is.
 * @warning [zh] `FeedbackKind` 只给记录打标签：两个通道携带的五个成员完全相同，所以记录本身说不出一条传感器读数有多可信。
 * @note [en] `Feedback` is a plain aggregate: five public members, no user-declared constructor and no member functions, so every field is set by whoever builds the record.
 * @note [zh] `Feedback` 是纯聚合体：五个公开成员，没有用户声明的构造函数，也没有成员函数，每个字段都由构造记录的一方填写。
 * @since 0.1.0
 */

#include <cstdint>

#include "xpert/core/decision.hpp"
#include "xpert/core/names.hpp"

namespace xpert {

/** 反馈通道（形式开放）。 */
enum class FeedbackKind : std::uint8_t {
    HumanSelection, // 用户选值（user_value / recommended_value / was_modified）
    SensorReading   // 传感器读数（带不确定性，依似然族更新）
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

} // namespace xpert
