#include <gtest/gtest.h>

#include <cstdint>
#include <type_traits>

#include "xpert/core/decision.hpp"
#include "xpert/core/error.hpp"
#include "xpert/core/feedback.hpp"
#include "xpert/core/modality.hpp"
#include "xpert/core/names.hpp"
#include "xpert/core/observation.hpp"
#include "xpert/core/registry.hpp"
#include "xpert/core/system.hpp"
#include "xpert/pack/manifest.hpp"

// core 全覆盖测试：逐个调用 core 头文件里的所有 header-only 方法，
// 使 llvm-cov（macOS）也能把 core scope 的行计入已命中，达到 core≥95%。

using xpert::Certainty;
using xpert::Decision;
using xpert::DecisionRecord;
using xpert::FieldValue;
using xpert::Modal;
using xpert::Name;
using xpert::Origin;
using xpert::StateBlob;
using xpert::Value;

// --- names.hpp ---

TEST(CoreNames, SameNameWorks) {
    EXPECT_TRUE(xpert::same_name("water_temperature_c", "water_temperature_c"));
    EXPECT_FALSE(xpert::same_name("a", "b"));
    EXPECT_TRUE(xpert::same_name(xpert::kNoName, ""));
}

// --- modality.hpp ---

TEST(CoreModal, ThreeStates) {
    Modal<int> o = Modal<int>::observed(42);
    EXPECT_EQ(o.state(), Modal<int>::State::Observed);
    EXPECT_TRUE(o.is_observed());
    EXPECT_EQ(o.value(), 42);

    Modal<int> u = Modal<int>::unknown();
    EXPECT_EQ(u.state(), Modal<int>::State::Unknown);
    EXPECT_FALSE(u.is_observed());

    Modal<int> n = Modal<int>::not_applicable();
    EXPECT_EQ(n.state(), Modal<int>::State::NotApplicable);
    EXPECT_FALSE(n.is_observed());
}

// --- decision.hpp ---

TEST(CoreDecision, ValueFactories) {
    Value vi = Value::integer(-7);
    EXPECT_EQ(vi.kind, Value::Kind::Int);
    EXPECT_EQ(vi.as_int, -7);

    Value vf = Value::real(1.5);
    EXPECT_EQ(vf.kind, Value::Kind::Float);
    EXPECT_DOUBLE_EQ(vf.as_float, 1.5);

    Value vs = Value::text("probe");
    EXPECT_EQ(vs.kind, Value::Kind::Str);
    EXPECT_EQ(vs.as_str, "probe");

    Value vn = Value::none();
    EXPECT_EQ(vn.kind, Value::Kind::None);
}

TEST(CoreDecision, FieldValueAndDecision) {
    FieldValue fv;
    fv.field = "program_name";
    fv.value = Value::text("日常洗");
    fv.origin = Origin::Supported;
    fv.certainty = Certainty::Deterministic;
    EXPECT_EQ(fv.origin, Origin::Supported);
    EXPECT_EQ(fv.certainty, Certainty::Deterministic);

    DecisionRecord rec;
    rec.cell_id = "c0";
    rec.alpha_digest = 1;
    rec.dist_digest = 2;
    rec.constraints_applied = 3;
    EXPECT_EQ(rec.alpha_digest, 1u);
    EXPECT_EQ(rec.dist_digest, 2u);
    EXPECT_EQ(rec.constraints_applied, 3u);

    StateBlob blob;
    blob.schema_version = 1;
    EXPECT_EQ(blob.schema_version, 1u);
}

// --- feedback.hpp ---

TEST(CoreFeedback, FeedbackFields) {
    xpert::Feedback fb;
    fb.kind = xpert::FeedbackKind::HumanSelection;
    fb.field = "water_temperature_c";
    fb.user_value = Value::integer(30);
    fb.recommended_value = Value::integer(20);
    fb.was_modified = true;

    EXPECT_EQ(fb.kind, xpert::FeedbackKind::HumanSelection);
    EXPECT_EQ(fb.field, "water_temperature_c");
    EXPECT_EQ(fb.user_value.as_int, 30);
    EXPECT_EQ(fb.recommended_value.as_int, 20);
    EXPECT_TRUE(fb.was_modified);

    xpert::Feedback sensor;
    sensor.kind = xpert::FeedbackKind::SensorReading;
    EXPECT_EQ(sensor.kind, xpert::FeedbackKind::SensorReading);
}

// --- observation.hpp ---

TEST(CoreObservation, SetGetSizeEmptyClearIterate) {
    xpert::Observation obs;
    EXPECT_TRUE(obs.empty());
    EXPECT_EQ(obs.size(), 0u);

    ASSERT_TRUE(obs.set("material", Modal<Value>::observed(Value::text("棉"))).has_value());
    ASSERT_TRUE(obs.set("weight", Modal<Value>::observed(Value::integer(1000))).has_value());
    EXPECT_FALSE(obs.empty());
    EXPECT_EQ(obs.size(), 2u);

    const Modal<Value>* m = obs.get("material");
    ASSERT_NE(m, nullptr);
    EXPECT_EQ(m->value().as_str, "棉");

    EXPECT_EQ(obs.get("nonexistent"), nullptr);

    // 重复 set 覆盖
    ASSERT_TRUE(obs.set("material", Modal<Value>::observed(Value::text("羊毛"))).has_value());
    EXPECT_EQ(obs.size(), 2u);
    EXPECT_EQ(obs.get("material")->value().as_str, "羊毛");

    // 迭代
    std::size_t count = 0;
    for (auto it = obs.begin(); it != obs.end(); ++it) {
        ++count;
    }
    EXPECT_EQ(count, 2u);

    obs.clear();
    EXPECT_TRUE(obs.empty());
    EXPECT_EQ(obs.size(), 0u);
}

// --- registry.hpp ---

TEST(CoreRegistry, FieldDeclResolve) {
    xpert::FieldDecl decl;
    decl.canonical = "water_temperature_c";
    decl.rule_alias = "wash_temperature_c";
    decl.bayes_alias = "bayes_temp_c";

    // 三个分支各自命中
    EXPECT_EQ(decl.resolve("water_temperature_c"), "water_temperature_c");  // canonical
    EXPECT_EQ(decl.resolve("wash_temperature_c"), "water_temperature_c");   // rule_alias
    EXPECT_EQ(decl.resolve("bayes_temp_c"), "water_temperature_c");         // bayes_alias
    EXPECT_EQ(decl.resolve("unknown"), xpert::kNoName);                     // 都不命中
}

TEST(CoreRegistry, FieldRegistryAddFindAlias) {
    xpert::FieldRegistry reg;
    EXPECT_EQ(reg.size(), 0u);

    xpert::FieldDecl decl;
    decl.canonical = "water_temperature_c";
    decl.rule_alias = "wash_temperature_c";
    decl.bayes_alias = "bayes_temp_c";
    ASSERT_TRUE(reg.add(decl).has_value());

    // 重复 canonical 覆盖（走 add 里的覆盖分支）
    xpert::FieldDecl decl2;
    decl2.canonical = "water_temperature_c";
    decl2.rule_alias = "wash_temperature_c";
    decl2.bayes_alias = "bayes_temp_c";
    ASSERT_TRUE(reg.add(decl2).has_value());
    EXPECT_EQ(reg.size(), 1u);  // 覆盖而非新增

    EXPECT_EQ(reg.size(), 1u);
    EXPECT_NE(reg.find("water_temperature_c"), nullptr);
    EXPECT_EQ(reg.find("nonexistent"), nullptr);  // find 的 return nullptr 分支

    EXPECT_NE(reg.find_by_alias("wash_temperature_c"), nullptr);  // rule_alias 命中
    EXPECT_NE(reg.find_by_alias("bayes_temp_c"), nullptr);        // bayes_alias 命中
    EXPECT_NE(reg.find_by_alias("water_temperature_c"), nullptr); // canonical 命中
    EXPECT_EQ(reg.find_by_alias("unknown"), nullptr);             // 都不命中 → nullptr

    reg.clear();
    EXPECT_EQ(reg.size(), 0u);
}

// --- system.hpp ---

namespace {

struct FullSystem {
    Decision decide(const xpert::Observation&) { return Decision{}; }
    void adapt(const xpert::Feedback&) {}
    StateBlob export_state() { return StateBlob{}; }
    void import_state(const StateBlob&) {}
    static xpert::PackManifest manifest() { return xpert::PackManifest{}; }
};

struct PartialSystem {
    int decide(int) { return 0; }
};

}  // namespace

TEST(CoreSystem, IsExpertSystemDetects) {
    static_assert(xpert::is_expert_system_v<FullSystem>, "FullSystem must satisfy the interface");
    static_assert(!xpert::is_expert_system_v<PartialSystem>, "PartialSystem must NOT satisfy");
    SUCCEED();
}

// --- error.hpp fail() 已在 model_negative_test 覆盖，这里再补一个直接调用 ---

TEST(CoreError, FailDirect) {
    auto u = xpert::fail(XPERT_ERR_STATE_CORRUPT);
    EXPECT_EQ(u.error(), XPERT_ERR_STATE_CORRUPT);
}
