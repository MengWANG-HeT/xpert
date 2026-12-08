#pragma once

/**
 * @ingroup group_api
 * @file xpert_types.h
 *
 * @brief [en] The C ABI scalars: the version macro, and the error type the surface hands back.
 * @brief [zh] C ABI 的标量：版本宏，以及这条表面交回给调用方的错误类型。
 * @warning [en] The width of `xpert_err_t` is chosen by the compiler -- 4 bytes by default, 1 under `-fshort-enums` -- and `xpert_bayes_load_model` writes through a caller-owned `xpert_err_t *`, so a caller built with the narrow enum hands over a one-byte object and the library writes four bytes into it.
 * @warning [zh] `xpert_err_t` 的宽度由编译器决定——默认 4 字节，加 `-fshort-enums` 则是 1 字节——而 `xpert_bayes_load_model` 会往调用方自己持有的 `xpert_err_t *` 里写，于是用窄枚举编译的调用方交出一个 1 字节对象，库却往里面写了 4 字节。
 * @warning [en] `XPERT_ABI_VERSION` is compared only with `xpert_abi_version()`, which returns that same macro, so the two checks in the tree cannot fail and a breaking change that forgets to bump the number ships green: callers gate on it, and nothing else reads it.
 * @warning [zh] `XPERT_ABI_VERSION` 只与 `xpert_abi_version()` 比较，而后者返回的就是这个宏，于是仓库里的两处检查都不可能失败，破坏性变更忘改这个数字也照样过关：调用方靠它做判断，却没有别的东西读它。
 * @note [en] The agreement between caller and library is the twelve enumerator values, and exactly one of them is pinned by a test; the other eleven can be renumbered and every check stays green, because `xpert_err_str` branches on the enumerator rather than on the number.
 * @note [zh] 调用方与库之间的约定就是这十二个枚举数的取值，而其中只有一个被测试钉住；另外十一个可以随意改号而所有检查照旧通过，因为 `xpert_err_str` 是按枚举名分支，而不是按数值。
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
