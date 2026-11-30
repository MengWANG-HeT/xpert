#pragma once

/**
 * @brief xpert 稳定 core：错误通道。
 *
 * core 层禁用 C++ 异常（G2）：可失败函数返回 `etl::expected<T, xpert_err_t>`，
 * 不可失败函数返回裸值 + noexcept。C ABI 层把 expected 映射为 xpert_err_t 返回码（E4）。
 *
 * @since 0.1
 */

#include <cstdint>

#include <etl/expected.h>

#include "xpert/api/xpert_types.h"

namespace xpert {

/** 错误码别名（五类：通用 / 模型 / 状态 / 反馈 / 角色）。 */
using Err = xpert_err_t;

/** 可失败函数返回类型：值或错误码，无异常。 */
template <typename T>
using Expected = etl::expected<T, Err>;

/** 构造错误值。 */
inline etl::unexpected<Err> fail(Err e) {
    return etl::unexpected<Err>(e);
}

}  // namespace xpert
