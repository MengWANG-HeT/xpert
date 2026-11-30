#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "xpert/engine/bayes/infer.hpp"
#include "xpert/engine/bayes/prior.hpp"
#include "xpert/engine/bayes/update.hpp"

using namespace xpert::bayes;

namespace {

Json jint(std::int64_t v) {
    Json j;
    j.kind = Json::Kind::Int;
    j.as_int = v;
    return j;
}

Json jfloat(double v) {
    Json j;
    j.kind = Json::Kind::Float;
    j.as_float = v;
    return j;
}

Json jstr(const std::string& s) {
    Json j;
    j.kind = Json::Kind::Str;
    j.as_str = s;
    return j;
}

Array arr1(std::vector<float> v) {
    Array a;
    a.dtype = "float32";
    a.shape = {static_cast<std::int64_t>(v.size())};
    a.f32 = std::move(v);
    return a;
}

Array arr2(std::vector<std::int64_t> shape, std::vector<float> v) {
    Array a;
    a.dtype = "float32";
    a.shape = std::move(shape);
    a.f32 = std::move(v);
    return a;
}

Array mask1(std::vector<std::int32_t> v) {
    Array a;
    a.dtype = "int32";
    a.shape = {static_cast<std::int64_t>(v.size())};
    a.i32 = std::move(v);
    return a;
}

Attribute categorical_attr(std::string name, std::vector<std::int64_t> shape, std::vector<float> alpha) {
    Attribute a;
    a.target_attribute = name;
    a.model_kind = "grouped_categorical";
    a.support.kind = Json::Kind::Object;
    Json cats;
    cats.kind = Json::Kind::Array;
    cats.arr = {jint(20), jint(30), jint(40)};
    a.support.obj["categories"] = cats;
    a.arrays["alpha"] = arr2(std::move(shape), std::move(alpha));
    return a;
}

}  // namespace

TEST(BayesArgmax, TieBreakTakesFirstIndex) {
    Model m;
    m.topology_order = {"t"};
    m.attributes["t"] = categorical_attr("t", {1, 3}, {1.0f, 1.0f, 1.0f});

    InferenceRequest req;
    req.kind = Json::Kind::Object;
    auto rec = infer(m, req);
    ASSERT_TRUE(rec.has_value());
    EXPECT_EQ(rec.value().values.at("t").get_int(), 20);  // 均匀 → 最小索引
}

TEST(BayesCellDist, EmptyCellFallsBackToM0) {
    Model m;
    m.topology_order = {"t"};
    Attribute a = categorical_attr("t", {1, 3}, {1.0f, 1.0f, 1.0f});
    a.arrays["m0_alpha"] = arr1({5.0f, 1.0f, 1.0f});
    m.attributes["t"] = a;

    InferenceRequest req;
    req.kind = Json::Kind::Object;
    auto rec = infer(m, req);
    ASSERT_TRUE(rec.has_value());
    EXPECT_EQ(rec.value().values.at("t").get_int(), 20);  // m0 回退 → 众数 20
}

TEST(BayesCellDist, MaskFiltersIllegalBins) {
    Model m;
    m.topology_order = {"t"};
    Attribute a = categorical_attr("t", {1, 3}, {3.0f, 2.0f, 1.0f});
    a.arrays["mask"] = mask1({1, 0, 1});
    m.attributes["t"] = a;

    InferenceRequest req;
    req.kind = Json::Kind::Object;
    auto rec = infer(m, req);
    ASSERT_TRUE(rec.has_value());
    EXPECT_EQ(rec.value().values.at("t").get_int(), 20);  // 档 2 被掩，档 1 胜出
}

TEST(BayesGate, DeterministicGateReturnsElseValue) {
    Model m;
    m.topology_order = {"dry_enabled"};
    Attribute a;
    a.target_attribute = "dry_enabled";
    a.model_kind = "global_bernoulli";
    a.support.kind = Json::Kind::Object;
    Json cats;
    cats.kind = Json::Kind::Array;
    cats.arr = {jint(0), jint(1)};
    a.support.obj["categories"] = cats;
    a.arrays["alpha"] = arr1({1.0f, 1.0f});
    a.gate.kind = Json::Kind::Object;
    Json pw;
    pw.kind = Json::Kind::Array;
    pw.arr = {jstr("dry_requested"), jstr("=="), jint(1)};
    a.gate.obj["type"] = jstr("deterministic");
    a.gate.obj["positive_when"] = pw;
    a.gate.obj["else_value"] = jstr("not_applicable");
    m.attributes["dry_enabled"] = a;

    InferenceRequest req;
    req.kind = Json::Kind::Object;
    req.obj["dry_requested"] = jint(0);

    auto rec = infer(m, req);
    ASSERT_TRUE(rec.has_value());
    EXPECT_EQ(rec.value().values.at("dry_enabled").get_string(), "not_applicable");
}

TEST(BayesPrior, DirectPriorInjection) {
    Array alpha = arr2({1, 3}, {0.0f, 0.0f, 0.0f});
    inject_direct_prior(alpha, 0, 1, 1.0f, 50.0f);
    EXPECT_FLOAT_EQ(alpha.f2(0, 0), 1.0f);
    EXPECT_FLOAT_EQ(alpha.f2(0, 1), 51.0f);
    EXPECT_FLOAT_EQ(alpha.f2(0, 2), 1.0f);
}

TEST(BayesFeedback, AdaptIncrementsSelectedBin) {
    Model m;
    m.topology_order = {"water_temperature_c"};
    m.shared.kind = Json::Kind::Object;
    Json binning;
    binning.kind = Json::Kind::Object;
    Json mat_cats;
    mat_cats.kind = Json::Kind::Array;
    mat_cats.arr = {jstr("棉"), jstr("化纤")};
    binning.obj["material"] = mat_cats;
    m.shared.obj["condition_binning"] = binning;

    Attribute a = categorical_attr("water_temperature_c", {2, 3}, {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f});
    a.condition_schema.kind = Json::Kind::Array;
    Json dim;
    dim.kind = Json::Kind::Object;
    dim.obj["name"] = jstr("material");
    dim.obj["value_type"] = jstr("categorical");
    dim.obj["domain"] = jstr("material");
    a.condition_schema.arr.push_back(dim);
    m.attributes["water_temperature_c"] = a;

    BayesFeedback fb;
    fb.observed.kind = Json::Kind::Object;
    Json wrap;
    wrap.kind = Json::Kind::Object;
    wrap.obj["value"] = jstr("棉");
    wrap.obj["available"] = jint(1);
    fb.observed.obj["material"] = wrap;
    fb.selections.kind = Json::Kind::Object;
    fb.selections.obj["water_temperature_c"] = jint(30);

    EXPECT_EQ(apply_feedback(m, fb), XPERT_OK);
    EXPECT_FLOAT_EQ(m.attributes.at("water_temperature_c").arrays.at("alpha").f2(0, 1), 2.0f);
}
