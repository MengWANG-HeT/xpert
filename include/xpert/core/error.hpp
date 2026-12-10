#pragma once

/**
 * @ingroup group_core
 * @file error.hpp
 *
 * @brief [en] The error channel the library returns through: `Err`, `Expected<T>`, `fail`.
 * @brief [zh] 本库返回所经的错误通道：`Err`、`Expected<T>`、`fail`。
 * @warning [en] The channel is a return value and nothing else: nothing in this layer throws, so an `Expected` a caller does not examine reports its failure to no one.
 * @warning [zh] 这条通道只是返回值：这一层不抛异常，于是调用方不检查的那个 `Expected`，它的失败不会报给任何人。
 * @warning [en] `fail` checks nothing: it wraps whatever code it is handed, so `fail(XPERT_OK)` compiles and yields a failure whose code says success.
 * @warning [zh] `fail` 什么都不检查：它把手上的码原样包起来，于是 `fail(XPERT_OK)` 可以编译，并给出一个失败，而其中的码说的是成功。
 * @note [en] Three of the twelve enum values behind `Err` are produced by nothing in this library: `XPERT_ERR_STATE`, `XPERT_ERR_MODEL_VERSION` and `XPERT_ERR_STATE_VERSION`, each a value of its own and not a prefix of another, so a branch on one cannot fire.
 * @note [zh] `Err` 背后的十二个枚举值里有三个、本库从不产生：`XPERT_ERR_STATE`、`XPERT_ERR_MODEL_VERSION`、`XPERT_ERR_STATE_VERSION`；三者各自是独立的值，不是别的码的前缀，所以对其中之一的分支无法触发。
 * @since 0.1.0
 */

#include <cstdint>

#include <etl/expected.h>

#include "xpert/api/xpert_types.h"

namespace xpert {

/**
 * @brief [en] An alias for the error code: five families -- general, model, state, feedback, role.
 * @brief [zh] 错误码别名（五类：通用 / 模型 / 状态 / 反馈 / 角色）。
 */
using Err = xpert_err_t;

/**
 * @brief [en] The return type of a function that can fail: a value or an error code, never an exception.
 * @brief [zh] 可失败函数返回类型：值或错误码，无异常。
 */
template <typename T> using Expected = etl::expected<T, Err>;

/**
 * @brief [en] Builds the error side of that return type.
 * @brief [zh] 构造错误值。
 */
inline etl::unexpected<Err> fail(Err e) { return etl::unexpected<Err>(e); }

} // namespace xpert
