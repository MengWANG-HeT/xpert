#pragma once

/**
 * @brief xpert C11 冻结 ABI 基础类型。
 *
 * 本头文件是 C11 可消费的稳定 ABI：不含 C++ 特性，跨 ABI 结构体带 size 供运行时探测（H3）。
 * 下游（非 C++ 主控 / 脚本 / 第三方固件）通过此头文件 + xpert_api.h 消费 xpert。
 *
 * @since 0.1
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** ABI 版本：100 = 1.0.0（H3）。破坏性变更时递增主版本。 */
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage): C ABI 无 constexpr，版本宏是 C 惯例
#define XPERT_ABI_VERSION 100

/** 统一错误码（E4：通用 / 模型 / 状态 / 反馈 / 角色 五类）。 */
// NOLINTNEXTLINE(performance-enum-size): C 枚举无基类型语法，sizeof 由编译器决定
typedef enum xpert_err {
    /* 通用 */
    XPERT_OK = 0,
    XPERT_ERR_NULL = 1,
    XPERT_ERR_RANGE = 2,
    XPERT_ERR_STATE = 3,

    /* 模型 */
    XPERT_ERR_MODEL_SCHEMA = 10,
    XPERT_ERR_MODEL_VERSION = 11,
    XPERT_ERR_MODEL_SHAPE = 12,

    /* 状态 */
    XPERT_ERR_STATE_VERSION = 20,
    XPERT_ERR_STATE_CORRUPT = 21,

    /* 反馈 */
    XPERT_ERR_FEEDBACK_INCONSISTENT = 30,
    XPERT_ERR_FEEDBACK_RANGE = 31,

    /* 角色 */
    XPERT_ERR_ROLE = 40
} xpert_err_t;

#ifdef __cplusplus
}
#endif
