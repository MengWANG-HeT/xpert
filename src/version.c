/* xpert version + error-string: C11 冻结 ABI 的静态实现（T-28，规避空源列表陷阱 S-3）。 */

#include "xpert/api/xpert_api.h"

uint32_t xpert_abi_version(void) {
    return XPERT_ABI_VERSION;
}

const char *xpert_version_string(void) {
    return "0.1.0";
}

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
