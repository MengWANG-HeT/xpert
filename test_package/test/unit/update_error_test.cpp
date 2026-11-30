#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "xpert/engine/bayes/infer.hpp"
#include "xpert/engine/bayes/update.hpp"

using xpert::bayes::Array;
using xpert::bayes::Attribute;
using xpert::bayes::BayesFeedback;
using xpert::bayes::Json;
using xpert::bayes::Model;
using xpert::bayes::apply_feedback;

// 覆盖 update.hpp 的错误分支（反馈更新的健壮性）。

namespace {

Json jint(std::int64_t v) {
    Json j;
    j.kind = Json::Kind::Int;
    j.as_int = v;
    return j;
}

Json jstr(const std::string& s) {
    Json j;
    j.kind = Json::Kind::Str;
    j.as_str = s;
    return j;
}

Array arr2(std::vector<std::int64_t> shape, std::vector<float> v) {
    Array a;
    a.dtype = "float32";
    a.shape = std::move(shape);
    a.f32 = std::move(v);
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

Model make_model() {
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

    Attribute a = categorical_attr("water_temperature_c", {2, 3},
                                   {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f});
    a.condition_schema.kind = Json::Kind::Array;
    Json dim;
    dim.kind = Json::Kind::Object;
    dim.obj["name"] = jstr("material");
    dim.obj["value_type"] = jstr("categorical");
    dim.obj["domain"] = jstr("material");
    a.condition_schema.arr.push_back(dim);
    m.attributes["water_temperature_c"] = a;
    return m;
}

BayesFeedback make_feedback(const std::string& target, Json user_value) {
    BayesFeedback fb;
    fb.observed.kind = Json::Kind::Object;
    Json wrap;
    wrap.kind = Json::Kind::Object;
    wrap.obj["value"] = jstr("棉");
    wrap.obj["available"] = jint(1);
    fb.observed.obj["material"] = wrap;
    fb.selections.kind = Json::Kind::Object;
    fb.selections.obj[target] = user_value;
    return fb;
}

}  // namespace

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
    BayesFeedback fb = make_feedback("water_temperature_c", jint(99));  // 不在 {20,30,40}
    EXPECT_EQ(apply_feedback(m, fb), XPERT_ERR_FEEDBACK_RANGE);
}

TEST(BayesFeedbackError, MissingConditionReturnsRange) {
    Model m = make_model();
    BayesFeedback fb;
    fb.observed.kind = Json::Kind::Object;  // 无 material 观测
    fb.selections.kind = Json::Kind::Object;
    fb.selections.obj["water_temperature_c"] = jint(30);
    EXPECT_EQ(apply_feedback(m, fb), XPERT_ERR_FEEDBACK_RANGE);
}
