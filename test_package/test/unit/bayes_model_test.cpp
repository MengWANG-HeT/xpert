#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "xpert/engine/bayes/infer.hpp"
#include "xpert/engine/bayes/model.hpp"

using namespace xpert::bayes;

namespace {

void write_u32(std::vector<std::uint8_t>& out, std::uint32_t v) {
    out.push_back(static_cast<std::uint8_t>(v & 0xFF));
    out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
    out.push_back(static_cast<std::uint8_t>((v >> 16) & 0xFF));
    out.push_back(static_cast<std::uint8_t>((v >> 24) & 0xFF));
}

void append_floats(std::vector<std::uint8_t>& out, const std::vector<float>& v) {
    for (float f : v) {
        std::uint8_t b[4];
        std::memcpy(b, &f, 4);
        out.insert(out.end(), b, b + 4);
    }
}

std::string write_toy_model() {
    const std::string header =
        R"({"schema_version":"washing-model-v1","model_version":"washing-training-v1",)"
        R"("topology_order":["water_temperature_c"],)"
        R"("shared":{"vocabularies":{"material":["棉","化纤"]},"condition_binning":{"weight_kg":[0.0,100.0]}},)"
        R"("attributes":[{"target_attribute":"water_temperature_c","model_kind":"grouped_categorical",)"
        R"("condition_schema":[{"name":"material","value_type":"categorical","domain":"material","source":"observed_attributes.material","missing_rule":"safe_abstain"}],)"
        R"("support":{"categories":[20,30,40]},)"
        R"("arrays":[{"name":"alpha","dtype":"float32","shape":[2,3],"offset_bytes":0},)"
        R"({"name":"m0_alpha","dtype":"float32","shape":[3],"offset_bytes":24}]}]})";

    std::vector<std::uint8_t> out;
    write_u32(out, static_cast<std::uint32_t>(header.size()));
    out.insert(out.end(), header.begin(), header.end());
    append_floats(out, {1.0f, 1.0f, 1.0f, 5.0f, 1.0f, 1.0f});  // alpha (2×3)
    append_floats(out, {5.0f, 1.0f, 1.0f});                    // m0_alpha

    const std::string path = "/tmp/xpert_toy_model.bin";
    std::ofstream f(path, std::ios::binary);
    f.write(reinterpret_cast<const char*>(out.data()), static_cast<std::streamsize>(out.size()));
    return path;
}

}  // namespace

TEST(BayesModel, LoadModelRoundTripInfersWithM0Fallback) {
    const std::string path = write_toy_model();
    auto model = load_model(path);
    ASSERT_TRUE(model.has_value()) << static_cast<int>(model.error());
    EXPECT_EQ(model.value().schema_version, "washing-model-v1");

    InferenceRequest req;
    req.kind = Json::Kind::Object;
    Json wrap;
    wrap.kind = Json::Kind::Object;
    wrap.obj["value"] = Json{};
    wrap.obj["value"].kind = Json::Kind::Str;
    wrap.obj["value"].as_str = "棉";
    wrap.obj["available"] = Json{};
    wrap.obj["available"].kind = Json::Kind::Int;
    wrap.obj["available"].as_int = 1;
    req.obj["material"] = wrap;
    Json weight;
    weight.kind = Json::Kind::Float;
    weight.as_float = 2.0;
    req.obj["weight_kg"] = weight;

    auto rec = infer(model.value(), req);
    ASSERT_TRUE(rec.has_value());
    EXPECT_EQ(rec.value().values.at("water_temperature_c").get_int(), 20);  // 空 cell → m0 回退 → 20
}
