#include <gtest/gtest.h>

#include <cstdint>
#include <string>

#include "xpert/api/xpert_api.h"
#include "xpert/pack/manifest_json.hpp"

// 域包 manifest JSON 桥测试：覆盖 xpert_pack_manifest_json 全部分支，以及
// header-only 的 manifest_to_json（合规页单一事实源导出的唯一实现）。

namespace {

std::string dump_pack(const char* pack_id) {
    char buf[4096];
    const xpert_err_t err = xpert_pack_manifest_json(pack_id, buf, sizeof(buf));
    return err == XPERT_OK ? std::string(buf) : std::string();
}

} // namespace

TEST(ManifestJsonCAbi, NullArgsReturnNull) {
    char buf[64];
    EXPECT_EQ(xpert_pack_manifest_json(nullptr, buf, sizeof(buf)), XPERT_ERR_NULL);
    EXPECT_EQ(xpert_pack_manifest_json("washing_machine", nullptr, sizeof(buf)), XPERT_ERR_NULL);
}

TEST(ManifestJsonCAbi, UnknownPackReturnsRange) {
    char buf[64];
    EXPECT_EQ(xpert_pack_manifest_json("no_such_pack", buf, sizeof(buf)), XPERT_ERR_RANGE);
}

TEST(ManifestJsonCAbi, BufferTooSmallReturnsRange) {
    char buf[1];
    EXPECT_EQ(xpert_pack_manifest_json("washing_machine", buf, sizeof(buf)), XPERT_ERR_RANGE);
}

TEST(ManifestJsonCAbi, WashingMachineReturnsManifest) {
    const std::string j = dump_pack("washing_machine");
    ASSERT_FALSE(j.empty());
    EXPECT_NE(j.find("\"id\":\"washing_machine\""), std::string::npos);
    EXPECT_NE(j.find("\"safety_class\":\"ClassA\""), std::string::npos);
    EXPECT_NE(j.find("\"fidelity\":\"Frozen\""), std::string::npos);
    EXPECT_NE(j.find("\"validity\":\"Reference\""), std::string::npos);
    // Safety 阈值不可学习；偏好阈值可学习（D-09 的 manifest 侧投影）。
    EXPECT_NE(j.find("\"role\":\"Safety\",\"learnable\":false"), std::string::npos);
    EXPECT_NE(j.find("\"role\":\"Preference\",\"learnable\":true"), std::string::npos);
    // 能力声明与溯源都非空（G16 溯源）。
    EXPECT_NE(j.find("\"claims\":["), std::string::npos);
    EXPECT_NE(j.find("\"falsifier\":\""), std::string::npos);
    EXPECT_NE(j.find("\"sources\":["), std::string::npos);
    EXPECT_NE(j.find("\"model_knowledge\""), std::string::npos);
}

TEST(ManifestJsonCAbi, DryerReturnsManifest) {
    const std::string j = dump_pack("dryer_rule");
    ASSERT_FALSE(j.empty());
    EXPECT_NE(j.find("\"id\":\"dryer_rule\""), std::string::npos);
    EXPECT_NE(j.find("\"fidelity\":\"Skeleton\""), std::string::npos);
    EXPECT_NE(j.find("\"validity\":\"Unverified\""), std::string::npos);
    EXPECT_NE(j.find("\"claims\":["), std::string::npos);
    EXPECT_NE(j.find("\"sources\":["), std::string::npos);
}

TEST(ManifestJsonCAbi, BothDryerPacksAreAddressable) {
    // Both packs used to answer to "dryer", and `xpert_pack_manifest_json` resolves rule packs
    // first -- so the Bayes manifest could not be fetched at all, and nothing said so.
    const std::string rule = dump_pack("dryer_rule");
    const std::string bayes = dump_pack("dryer_bayes");
    ASSERT_FALSE(rule.empty());
    ASSERT_FALSE(bayes.empty());
    EXPECT_NE(rule.find("\"id\":\"dryer_rule\""), std::string::npos);
    EXPECT_NE(bayes.find("\"id\":\"dryer_bayes\""), std::string::npos);
}

TEST(ManifestJson, ToJsonEscapesQuotesAndBackslashes) {
    // manifest_to_json 必须转义 JSON 保留字符（非法 JSON 会破坏合规导出）。
    xpert::PackManifest m;
    m.id = "p\"ack";
    m.version = "1\\0";
    m.safety_class = xpert::SafetyClass::ClassA;
    m.fidelity = xpert::Fidelity::Skeleton;
    m.validity = xpert::ModelValidity::Unverified;
    const std::string j = xpert::manifest_to_json(m);
    EXPECT_NE(j.find("\\\""), std::string::npos); // 双引号被转义
    EXPECT_NE(j.find("\\\\"), std::string::npos); // 反斜杠被转义
}
