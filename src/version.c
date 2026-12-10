/**
 * @ingroup group_api
 * @file version.c
 *
 * @brief [en] The three query calls behind `xpert_api.h`: ABI number, version, error message.
 * @brief [zh] `xpert_api.h` 背后那三个查询调用：ABI 编号、版本字符串，以及错误码对应的描述。
 * @see [en] `test_package/test/python/test_python_bindings.py` (CTest python_bindings) is the only test pinning this to `0.1.0`.
 * @see [zh] 唯一把该字符串钉在 `0.1.0` 上的测试是 `test_package/test/python/test_python_bindings.py`（CTest python_bindings）。
 * @since 0.1.0
 */

#include "xpert/api/xpert_api.h"

uint32_t xpert_abi_version(void) { return XPERT_ABI_VERSION; }

const char *xpert_version_string(void) { return "0.1.0"; }

const char *xpert_err_str(xpert_err_t err) {
    switch (err) {
    case XPERT_OK:
        return "ok";
    case XPERT_ERR_NULL:
        return "null argument";
    case XPERT_ERR_RANGE:
        return "out of range";
    case XPERT_ERR_STATE:
        return "invalid state";
    case XPERT_ERR_MODEL_SCHEMA:
        return "model schema mismatch";
    case XPERT_ERR_MODEL_VERSION:
        return "model version mismatch";
    case XPERT_ERR_MODEL_SHAPE:
        return "model shape mismatch";
    case XPERT_ERR_STATE_VERSION:
        return "state version mismatch";
    case XPERT_ERR_STATE_CORRUPT:
        return "state corrupt";
    case XPERT_ERR_FEEDBACK_INCONSISTENT:
        return "inconsistent feedback";
    case XPERT_ERR_FEEDBACK_RANGE:
        return "feedback out of range";
    case XPERT_ERR_ROLE:
        return "threshold role rejects update";
    default:
        return "unknown error";
    }
}
