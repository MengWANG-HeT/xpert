#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "xpert/engine/bayes/infer.hpp"
#include "xpert/engine/bayes/update.hpp"

using xpert::bayes::apply_feedback;
using xpert::bayes::Array;
using xpert::bayes::Attribute;
using xpert::bayes::BayesFeedback;
using xpert::bayes::Json;
using xpert::bayes::Model;

// 覆盖 update.hpp 的错误分支（反馈更新的健壮性）。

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

Json jarr(std::initializer_list<Json> v) {
    Json j;
    j.kind = Json::Kind::Array;
    j.arr = v;
    return j;
}

Json wrap(const std::string& v) {
    Json j;
    j.kind = Json::Kind::Object;
    j.obj["value"] = jstr(v);
    j.obj["available"] = jint(1);
    return j;
}

Array arr2(std::vector<std::int64_t> shape, std::vector<float> v) {
    Array a;
    a.dtype = "float32";
    a.shape = std::move(shape);
    a.f32 = std::move(v);
    return a;
}

Model make_model() {
    Model m;
    m.topology_order = {"water_temperature_c"};
    m.shared.kind = Json::Kind::Object;
    m.shared.obj["vocabularies"] = Json{};
    m.shared.obj["vocabularies"].kind = Json::Kind::Object;
    m.shared.obj["vocabularies"].obj["material"] = jarr({jstr("棉"), jstr("化纤")});
    m.shared.obj["condition_binning"] = Json{};
    m.shared.obj["condition_binning"].kind = Json::Kind::Object;
    m.shared.obj["condition_binning"].obj["weight_kg"] = jarr({jfloat(0.0), jfloat(100.0)});

    Attribute a;
    a.target_attribute = "water_temperature_c";
    a.model_kind = "grouped_categorical";
    a.support.kind = Json::Kind::Object;
    a.support.obj["categories"] = jarr({jint(20), jint(30), jint(40)});
    a.arrays["alpha"] = arr2({2, 3}, {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f});
    a.arrays["m0_alpha"] = arr2({3}, {1.0f, 1.0f, 1.0f});
    a.condition_schema.kind = Json::Kind::Array;
    Json dim;
    dim.kind = Json::Kind::Object;
    dim.obj["name"] = jstr("material");
    dim.obj["kind"] = jstr("observed");
    dim.obj["value_type"] = jstr("categorical");
    dim.obj["domain"] = jstr("material");
    dim.obj["source"] = jstr("observed_attributes.material");
    // 缺省 missing_rule = 物理必需（material 是 safe_abstain，weight_kg 是记录级必需）：
    // 入口校验现在从 schema 派生，所以这两个维必须在 schema 里出现，否则「缺失即拒绝」
    // 没有依据可言。
    dim.obj["missing_rule"] = jstr("safe_abstain");
    a.condition_schema.arr.push_back(dim);
    Json weight;
    weight.kind = Json::Kind::Object;
    weight.obj["name"] = jstr("weight_kg");
    weight.obj["kind"] = jstr("observed");
    weight.obj["value_type"] = jstr("binned");
    weight.obj["domain"] = jstr("weight_kg");
    weight.obj["source"] = jstr("observed_attributes.weight_kg");
    a.condition_schema.arr.push_back(weight);
    m.attributes["water_temperature_c"] = a;
    return m;
}

BayesFeedback make_feedback(const std::string& target, Json user_value) {
    BayesFeedback fb;
    fb.observed.kind = Json::Kind::Object;
    fb.observed.obj["material"] = wrap("棉");
    fb.observed.obj["weight_kg"] = jfloat(2.0);
    fb.selections.kind = Json::Kind::Object;
    fb.selections.obj[target] = user_value;
    return fb;
}

} // namespace

TEST(BayesFeedbackError, UnknownTargetReturnsModelShape) {
    Model m = make_model();
    BayesFeedback fb = make_feedback("nonexistent_attr", jint(30));
    EXPECT_EQ(apply_feedback(m, fb), XPERT_ERR_MODEL_SHAPE);
}

TEST(BayesFeedbackError, MissingAlphaReturnsModelShape) {
    Model m = make_model();
    m.attributes["water_temperature_c"].arrays.erase("alpha");

    BayesFeedback fb = make_feedback("water_temperature_c", jint(30));
    EXPECT_EQ(apply_feedback(m, fb), XPERT_ERR_MODEL_SHAPE);
}

TEST(BayesFeedbackError, ValueOutsideSupportReturnsRange) {
    Model m = make_model();
    BayesFeedback fb = make_feedback("water_temperature_c", jint(99)); // 不在 {20,30,40}
    EXPECT_EQ(apply_feedback(m, fb), XPERT_ERR_FEEDBACK_RANGE);
}

TEST(BayesFeedbackError, MissingWeightRejectsAtEntry) {
    Model m = make_model();
    BayesFeedback fb = make_feedback("water_temperature_c", jint(30));
    fb.observed.obj.erase("weight_kg"); // 入口校验 reject
    EXPECT_EQ(apply_feedback(m, fb), XPERT_ERR_FEEDBACK_RANGE);
}

TEST(BayesFeedbackError, MissingMaterialRejectsAtEntry) {
    Model m = make_model();
    BayesFeedback fb = make_feedback("water_temperature_c", jint(30));
    fb.observed.obj.erase("material");
    EXPECT_EQ(apply_feedback(m, fb), XPERT_ERR_FEEDBACK_RANGE);
}
