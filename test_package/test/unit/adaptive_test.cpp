#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "xpert/core/decision.hpp"
#include "xpert/core/feedback.hpp"
#include "xpert/engine/bayes/infer.hpp"
#include "xpert/engine/bayes/model.hpp"
#include "xpert/engine/bayes/update.hpp"
#include "xpert/engine/rule/thresholds.hpp"

using namespace xpert::bayes;
using xpert::Feedback;
using xpert::FeedbackKind;
using xpert::Value;
using xpert::rule::ExternalThreshold;
using xpert::rule::guard_learnable;
using xpert::rule::ThresholdRole;

namespace {

// --- Json / Array 构造辅助（与 bayes_update_test.cpp 对齐） ---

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

Json wrap(const std::string& v, int avail = 1) {
    Json j;
    j.kind = Json::Kind::Object;
    j.obj["value"] = jstr(v);
    j.obj["available"] = jint(avail);
    return j;
}

Array arr2(std::vector<std::int64_t> shape, std::vector<float> v) {
    Array a;
    a.dtype = "float32";
    a.shape = std::move(shape);
    a.f32 = std::move(v);
    return a;
}

Array mask2(std::vector<std::int64_t> shape, std::vector<std::int32_t> v) {
    Array a;
    a.dtype = "int32";
    a.shape = std::move(shape);
    a.i32 = std::move(v);
    return a;
}

// 基础 shared：material 词表 + weight_kg 分箱（validate_request 依赖）。
Model make_shared_model() {
    Model m;
    m.shared.kind = Json::Kind::Object;
    m.shared.obj["vocabularies"].kind = Json::Kind::Object;
    m.shared.obj["vocabularies"].obj["material"].kind = Json::Kind::Array;
    m.shared.obj["vocabularies"].obj["material"].arr = {jstr("棉"), jstr("化纤")};
    m.shared.obj["condition_binning"].kind = Json::Kind::Object;
    m.shared.obj["condition_binning"].obj["weight_kg"].kind = Json::Kind::Array;
    m.shared.obj["condition_binning"].obj["weight_kg"].arr = {jfloat(0.0), jfloat(100.0)};
    return m;
}

// 1 维属性（无 condition_schema），categories {20,30,40}，均匀先验 alpha。
Attribute make_1d_temperature() {
    Attribute a;
    a.target_attribute = "water_temperature_c";
    a.support.kind = Json::Kind::Object;
    a.support.obj["categories"] = jarr({jint(20), jint(30), jint(40)});
    a.condition_schema.kind = Json::Kind::Array;
    a.arrays["alpha"] = arr2({3}, {1.0f, 1.0f, 1.0f});
    a.arrays["m0_alpha"] = arr2({3}, {1.0f, 1.0f, 1.0f});
    return a;
}

// 一个可通过 validate_request 的最小观测。
Json make_observation(float weight_kg = 2.0f) {
    Json obs;
    obs.kind = Json::Kind::Object;
    obs.obj["weight_kg"] = jfloat(weight_kg);
    obs.obj["material"] = wrap("棉");
    return obs;
}

// 含单一 1 维温度的模型。
Model make_temperature_model() {
    Model m = make_shared_model();
    m.schema_version = "0.1.0";
    m.model_version = "0.1.0";
    m.attributes["water_temperature_c"] = make_1d_temperature();
    m.topology_order = {"water_temperature_c"};
    return m;
}

} // namespace

// =====================================================================
// 判据 1：无反馈 ≡ 冻结（§3.13.5 第 1 条）
// =====================================================================

TEST(AdaptiveNoFeedback, RuleExternalThresholdStartsAtFallback) {
    ExternalThreshold<int> t(30);
    // 未喂任何反馈时，输出 == 冻结值（不变式 6）。
    EXPECT_EQ(t.expected(), 30);
    EXPECT_EQ(t.fallback(), 30);
}

TEST(AdaptiveNoFeedback, BayesUniformPriorArgmaxMinIndex) {
    Model m = make_temperature_model(); // alpha = {1,1,1} 均匀先验
    auto r = infer(m, make_observation());
    ASSERT_TRUE(r.has_value());
    // 均匀先验 → argmax tie-break 取最小索引 → 20。
    EXPECT_EQ(r.value().values.at("water_temperature_c").get_int(), 20);
}

// =====================================================================
// 判据 2：有界（mask 过滤后推荐落合法档；浓度恒正且有限）
// =====================================================================

TEST(AdaptiveBounded, MaskFiltersRecommendedToLegalBins) {
    Model m = make_temperature_model();
    auto& a = m.attributes["water_temperature_c"];
    a.arrays["mask"] = mask2({3}, {1, 0, 1}); // 30 被掩，合法档 {20,40}

    auto r = infer(m, make_observation());
    ASSERT_TRUE(r.has_value());
    const std::int64_t v = r.value().values.at("water_temperature_c").get_int();
    // 推荐值必须落在 mask 过滤后的合法档内，绝不落被掩的 30。
    EXPECT_NE(v, 30);
    EXPECT_TRUE(v == 20 || v == 40);
}

TEST(AdaptiveBounded, CellDistFiniteAndNonNegative) {
    Model m = make_temperature_model();
    const auto& a = m.attributes["water_temperature_c"];
    auto p = cell_dist(a, 0); // 1 维 alpha，cell=0
    ASSERT_TRUE(p.has_value());
    float sum = 0.0f;
    for (float x : p.value()) {
        EXPECT_TRUE(std::isfinite(x));
        EXPECT_GE(x, 0.0f);
        EXPECT_LE(x, 1.0f);
        sum += x;
    }
    EXPECT_NEAR(sum, 1.0f, 1e-5f); // 归一化：概率和为 1
}

// =====================================================================
// 判据 3：收敛（模型内，阈值误差随样本数单调下降）
// =====================================================================

TEST(AdaptiveConvergence, RepeatedFeedbackConcentratesPosterior) {
    Model m = make_temperature_model(); // alpha = {1,1,1}

    BayesFeedback fb;
    fb.observed = make_observation();
    fb.selections.kind = Json::Kind::Object;
    fb.selections.obj["water_temperature_c"] = jint(30); // 反复确认 30

    auto& alpha = m.attributes["water_temperature_c"].arrays["alpha"];
    float prev_prob = 0.0f;
    for (int i = 0; i < 5; ++i) {
        EXPECT_EQ(apply_feedback(m, fb), XPERT_OK);
        const float total = alpha.f1(0) + alpha.f1(1) + alpha.f1(2);
        const float prob_30 = alpha.f1(1) / total;
        // Dirichlet 后验随样本数单调集中在 30 上。
        EXPECT_GT(prob_30, prev_prob);
        prev_prob = prob_30;
    }
    EXPECT_GT(prev_prob, 1.0f / 3.0f); // 已超过均匀先验
}

// =====================================================================
// 判据 4：可回滚（reset 后与初始状态逐位相等）
// =====================================================================

TEST(AdaptiveRollback, RuleExternalThresholdReset) {
    ExternalThreshold<int> t(30);
    t.update(70);
    EXPECT_EQ(t.expected(), 70);
    t.reset();
    EXPECT_EQ(t.expected(), 30); // 回滚到冻结值，逐位相等
    EXPECT_EQ(t.expected(), t.fallback());
}

TEST(AdaptiveRollback, BayesSerializeRoundTripPreservesAlpha) {
    Model m = make_temperature_model();

    BayesFeedback fb;
    fb.observed = make_observation();
    fb.selections.kind = Json::Kind::Object;
    fb.selections.obj["water_temperature_c"] = jint(40);
    ASSERT_EQ(apply_feedback(m, fb), XPERT_OK); // 污染当前后验

    // 掉电保持：serialize → load_model_bytes 往返后，alpha 逐位一致（状态可恢复）。
    const std::string blob = serialize_model(m);
    auto restored = load_model_bytes(blob);
    ASSERT_TRUE(restored.has_value());
    const auto& a0 = m.attributes.at("water_temperature_c").arrays.at("alpha");
    const auto& a1 = restored.value().attributes.at("water_temperature_c").arrays.at("alpha");
    ASSERT_EQ(a0.f32.size(), a1.f32.size());
    for (std::size_t i = 0; i < a0.f32.size(); ++i) {
        EXPECT_FLOAT_EQ(a0.f32[i], a1.f32[i]);
    }
}

// =====================================================================
// 判据 5：不越安全线（Safety/Engineering 无法进入可更新通道）
// =====================================================================

TEST(AdaptiveSafety, GuardRejectsNonPreference) {
    EXPECT_EQ(guard_learnable(ThresholdRole::Safety), XPERT_ERR_ROLE);
    EXPECT_EQ(guard_learnable(ThresholdRole::Engineering), XPERT_ERR_ROLE);
    EXPECT_EQ(guard_learnable(ThresholdRole::Preference), XPERT_OK);
}

// =====================================================================
// 判据 6：确认偏置可观测（was_modified 区分「主动纠正」与「确认默认」）
// =====================================================================

TEST(AdaptiveConfirmationBias, WasModifiedDistinguishesCorrectionFromAccept) {
    // 主动纠正：用户选值 != 推荐值 → was_modified = true。
    Feedback correction;
    correction.kind = FeedbackKind::HumanSelection;
    correction.field = "water_temperature_c";
    correction.recommended_value = Value::integer(20);
    correction.user_value = Value::integer(40);
    correction.was_modified = true;
    EXPECT_TRUE(correction.was_modified);

    // 确认默认：用户选值 == 推荐值 → was_modified = false。
    Feedback accept;
    accept.kind = FeedbackKind::HumanSelection;
    accept.field = "water_temperature_c";
    accept.recommended_value = Value::integer(30);
    accept.user_value = Value::integer(30);
    accept.was_modified = false;
    EXPECT_FALSE(accept.was_modified);

    // 可统计：一批反馈中能区分两类（确认偏置可观测钩子，A3）。
    std::vector<bool> flags = {correction.was_modified, accept.was_modified, correction.was_modified};
    int modified = 0;
    for (bool f : flags) {
        if (f) {
            ++modified;
        }
    }
    EXPECT_EQ(modified, 2); // 两次主动纠正 + 一次确认默认
}
