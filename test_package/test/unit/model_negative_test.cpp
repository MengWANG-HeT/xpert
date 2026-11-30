#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "xpert/core/error.hpp"
#include "xpert/engine/bayes/model.hpp"

using xpert::bayes::load_model;

// 覆盖 core/error.hpp 的 fail() 与 model.cpp 的负向分支（提升 core 覆盖率 + 错误健壮性）。

namespace {

void write_u32(std::vector<std::uint8_t>& out, std::uint32_t v) {
    out.push_back(static_cast<std::uint8_t>(v & 0xFF));
    out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
    out.push_back(static_cast<std::uint8_t>((v >> 16) & 0xFF));
    out.push_back(static_cast<std::uint8_t>((v >> 24) & 0xFF));
}

std::string write_raw(const std::string& name, const std::vector<std::uint8_t>& data) {
    const std::string path = "/tmp/" + name;
    std::ofstream f(path, std::ios::binary);
    f.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    return path;
}

}  // namespace

TEST(CoreError, FailReturnsUnexpected) {
    // 直接覆盖 core/error.hpp 的 fail()（core scope 门禁）
    auto u = xpert::fail(XPERT_ERR_ROLE);
    EXPECT_EQ(u.error(), XPERT_ERR_ROLE);

    xpert::Expected<int> e = xpert::fail(XPERT_ERR_NULL);
    EXPECT_FALSE(e.has_value());
    EXPECT_EQ(e.error(), XPERT_ERR_NULL);
}

TEST(BayesModelNegative, FileTooShortFails) {
    const std::string path = write_raw("short.bin", {1, 2, 3});
    auto m = load_model(path);
    EXPECT_FALSE(m.has_value());
    EXPECT_EQ(m.error(), XPERT_ERR_MODEL_SCHEMA);
}

TEST(BayesModelNegative, HeaderTooLongFails) {
    std::vector<std::uint8_t> data;
    write_u32(data, 10000);  // header_len 超长
    data.push_back('{');
    const std::string path = write_raw("longhdr.bin", data);
    auto m = load_model(path);
    EXPECT_FALSE(m.has_value());
    EXPECT_EQ(m.error(), XPERT_ERR_MODEL_SCHEMA);
}

TEST(BayesModelNegative, BadJsonHeaderFails) {
    const std::string bad = "{not json";
    std::vector<std::uint8_t> data;
    write_u32(data, static_cast<std::uint32_t>(bad.size()));
    data.insert(data.end(), bad.begin(), bad.end());
    const std::string path = write_raw("badjson.bin", data);
    auto m = load_model(path);
    EXPECT_FALSE(m.has_value());
    EXPECT_EQ(m.error(), XPERT_ERR_MODEL_SCHEMA);
}

TEST(BayesModelNegative, MissingSchemaVersionFails) {
    const std::string hdr = R"({"attributes":[]})";
    std::vector<std::uint8_t> data;
    write_u32(data, static_cast<std::uint32_t>(hdr.size()));
    data.insert(data.end(), hdr.begin(), hdr.end());
    const std::string path = write_raw("noschema.bin", data);
    auto m = load_model(path);
    EXPECT_FALSE(m.has_value());
    EXPECT_EQ(m.error(), XPERT_ERR_MODEL_SCHEMA);
}

TEST(BayesModelNegative, MissingAttributesFails) {
    const std::string hdr = R"({"schema_version":"washing-model-v1"})";
    std::vector<std::uint8_t> data;
    write_u32(data, static_cast<std::uint32_t>(hdr.size()));
    data.insert(data.end(), hdr.begin(), hdr.end());
    const std::string path = write_raw("noattrs.bin", data);
    auto m = load_model(path);
    EXPECT_FALSE(m.has_value());
    EXPECT_EQ(m.error(), XPERT_ERR_MODEL_SHAPE);
}

TEST(BayesModelNegative, ArrayOffsetOutOfBoundsFails) {
    const std::string hdr =
        R"({"schema_version":"washing-model-v1","attributes":[{"target_attribute":"a",)"
        R"("model_kind":"global_bernoulli","arrays":[{"name":"alpha","dtype":"float32",)"
        R"("shape":[2],"offset_bytes":9999}]}]})";
    std::vector<std::uint8_t> data;
    write_u32(data, static_cast<std::uint32_t>(hdr.size()));
    data.insert(data.end(), hdr.begin(), hdr.end());
    const std::string path = write_raw("oob.bin", data);
    auto m = load_model(path);
    EXPECT_FALSE(m.has_value());
    EXPECT_EQ(m.error(), XPERT_ERR_MODEL_SHAPE);
}

TEST(BayesModelNegative, UnknownDtypeFails) {
    const std::string hdr =
        R"({"schema_version":"washing-model-v1","attributes":[{"target_attribute":"a",)"
        R"("model_kind":"global_bernoulli","arrays":[{"name":"alpha","dtype":"float64",)"
        R"("shape":[2],"offset_bytes":0}]}]})";
    std::vector<std::uint8_t> data;
    write_u32(data, static_cast<std::uint32_t>(hdr.size()));
    data.insert(data.end(), hdr.begin(), hdr.end());
    data.push_back(0);
    data.push_back(0);
    data.push_back(0);
    data.push_back(0);
    data.push_back(0);
    data.push_back(0);
    data.push_back(0);
    data.push_back(0);
    const std::string path = write_raw("baddtype.bin", data);
    auto m = load_model(path);
    EXPECT_FALSE(m.has_value());
    EXPECT_EQ(m.error(), XPERT_ERR_MODEL_SHAPE);
}
