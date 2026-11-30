#include <gtest/gtest.h>

#include "xpert/api/xpert_api.h"
#include "xpert/core/decision.hpp"
#include "xpert/engine/rule/thresholds.hpp"

using xpert::rule::guard_learnable;
using xpert::rule::ThresholdRole;

// G18：五类错误码全覆盖 + 版本不匹配拒绝 + Safety 角色拒绝
TEST(ErrorCodes, FiveCategoriesDistinct) {
    // 通用
    EXPECT_NE(xpert_err_str(XPERT_OK), xpert_err_str(XPERT_ERR_NULL));
    // 模型
    EXPECT_NE(xpert_err_str(XPERT_ERR_MODEL_SCHEMA), xpert_err_str(XPERT_ERR_MODEL_VERSION));
    // 状态
    EXPECT_NE(xpert_err_str(XPERT_ERR_STATE_VERSION), xpert_err_str(XPERT_ERR_STATE_CORRUPT));
    // 反馈
    EXPECT_NE(xpert_err_str(XPERT_ERR_FEEDBACK_INCONSISTENT), xpert_err_str(XPERT_ERR_FEEDBACK_RANGE));
    // 角色
    EXPECT_STREQ(xpert_err_str(XPERT_ERR_ROLE), "threshold role rejects update");
}

TEST(ErrorCodes, SafetyRoleRejectsUpdate) {
    EXPECT_EQ(guard_learnable(ThresholdRole::Safety), XPERT_ERR_ROLE);
    EXPECT_EQ(guard_learnable(ThresholdRole::Engineering), XPERT_ERR_ROLE);
}

TEST(ErrorCodes, VersionMismatchIsDistinct) {
    // schema_version 是 StateBlob 的版本契约（B3）；版本不匹配用独立错误码表达
    EXPECT_EQ(static_cast<int>(XPERT_ERR_STATE_VERSION), 20);
    EXPECT_NE(XPERT_ERR_STATE_VERSION, XPERT_ERR_STATE_CORRUPT);
}
