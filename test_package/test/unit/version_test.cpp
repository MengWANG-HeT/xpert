#include <gtest/gtest.h>

#include "xpert/api/xpert_api.h"

TEST(XpertVersion, AbiVersionMatchesHeader) {
    EXPECT_EQ(xpert_abi_version(), XPERT_ABI_VERSION);
}

TEST(XpertVersion, VersionStringIsNonEmpty) {
    ASSERT_NE(xpert_version_string(), nullptr);
    EXPECT_NE(xpert_version_string()[0], '\0');
}

TEST(XpertErr, EveryCodeHasDistinctMessage) {
    EXPECT_STREQ(xpert_err_str(XPERT_OK), "ok");
    EXPECT_STREQ(xpert_err_str(XPERT_ERR_ROLE), "threshold role rejects update");
    EXPECT_STREQ(xpert_err_str(static_cast<xpert_err_t>(9999)), "unknown error");
}
