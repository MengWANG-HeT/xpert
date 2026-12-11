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

/**
 * @brief [en] The feedback channel. Which forms a channel may take is deliberately left open.
 * @brief [zh] 反馈通道。它可以是哪些形式，刻意保持开放。
 */
enum class FeedbackKind : std::uint8_t {
    HumanSelection, // a person chose the value, which is what fills user_value, recommended_value and was_modified
    SensorReading   // an instrument read it: the reading carries an uncertainty and updates through a likelihood family
};

/**
 * @brief [en] One piece of feedback evidence.
 * @brief [zh] 一条反馈证据。
 */
struct Feedback {
    FeedbackKind kind = FeedbackKind::HumanSelection;

    /**
     * @brief [en] The field this feedback is about, by attribute id or canonical name.
     * @brief [zh] 这条反馈针对的字段，按 attribute id 或规范名给出。
     */
    Name field{};

    /**
     * @brief [en] What was chosen or read: a person's choice on one channel, an instrument's reading on the other.
     * @brief [zh] 用户选值或传感器读数：一个通道是人选的，另一个是仪器读的。
     */
    Value user_value{};

    /**
     * @brief [en] What this run recommended, kept so a human choice can be traced back and so the two can be aligned by difference.
     * @brief [zh] 本次推荐值；留着它，人选的记录才能被追溯，两者也才能按差分对齐。
     */
    Value recommended_value{};

    /**
     * @brief [en] True when `user_value` differs from `recommended_value`, which is what makes confirmation bias observable.
     * @brief [zh] user_value 与 recommended_value 不同时为 true，确认偏置因此可被观测。
     */
    bool was_modified = false;
};

} // namespace xpert
