#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "xpert/engine/bayes/infer.hpp"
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

Json jbool(bool b) {
    Json j;
    j.kind = Json::Kind::Bool;
    j.as_bool = b;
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

} // namespace

// --- structural_conflicts 各分支 ---

TEST(BayesUpdate, StructuralConflictPrewashSoak) {
    Json sel;
    sel.kind = Json::Kind::Object;
    sel.obj["execution_plan.prewash"] = jint(0);
    sel.obj["execution_plan.soak_minutes"] = jint(20); // prewash=0 但 soak>0 → 矛盾
    auto c = structural_conflicts(sel);
    ASSERT_EQ(c.size(), 1u);
    EXPECT_EQ(c[0], "execution_plan.soak_minutes");
}

TEST(BayesUpdate, StructuralConflictPrewashOneSoakZero) {
    Json sel;
    sel.kind = Json::Kind::Object;
    sel.obj["execution_plan.prewash"] = jint(1);
    sel.obj["execution_plan.soak_minutes"] = jint(0); // prewash=1 但 soak=0 → 矛盾
    auto c = structural_conflicts(sel);
    ASSERT_EQ(c.size(), 1u);
}

TEST(BayesUpdate, StructuralConflictDryTemperature) {
    Json sel;
    sel.kind = Json::Kind::Object;
    sel.obj["execution_plan.dry_enabled"] = jint(0);
    sel.obj["execution_plan.dry_temperature_c"] = jint(50); // dry=0 但 dry_temp 有值 → 矛盾
    auto c = structural_conflicts(sel);
    ASSERT_EQ(c.size(), 1u);
    EXPECT_EQ(c[0], "execution_plan.dry_temperature_c");
}

TEST(BayesUpdate, StructuralConflictDryMinutesNotApplicable) {
    Json sel;
    sel.kind = Json::Kind::Object;
    sel.obj["execution_plan.dry_enabled"] = jint(1);
    sel.obj["execution_plan.dry_minutes"] = jstr("not_applicable"); // dry=1 但 dry_minutes 哨兵 → 矛盾
    auto c = structural_conflicts(sel);
    ASSERT_EQ(c.size(), 1u);
    EXPECT_EQ(c[0], "execution_plan.dry_minutes");
}

// --- support_index 的 binned 分支（clip 落箱） ---

TEST(BayesUpdate, SupportIndexBinnedClip) {
    Attribute a;
    a.support.kind = Json::Kind::Object;
    a.support.obj["bin_edges"] = jarr({jfloat(0.0), jfloat(10.0), jfloat(20.0)});

    EXPECT_EQ(support_index(a, jfloat(5.0)), 0);
    EXPECT_EQ(support_index(a, jfloat(15.0)), 1);
    EXPECT_EQ(support_index(a, jfloat(-5.0)), 0);  // 下越界 clip
    EXPECT_EQ(support_index(a, jfloat(99.0)), 1);  // 上越界 clip
    EXPECT_EQ(support_index(a, jbool(false)), -1); // bool 非法
    EXPECT_EQ(support_index(a, Json::null()), -1); // null 非法
}

// --- upstream_value_index（上游点值定位） ---

TEST(BayesUpdate, UpstreamValueIndexCategorical) {
    Model m = make_shared_model();
    Attribute up;
    up.support.kind = Json::Kind::Object;
    up.support.obj["categories"] = jarr({jint(20), jint(30), jint(40)});
    m.attributes["water_temperature_c"] = up;

    Json dim;
    dim.kind = Json::Kind::Object;
    dim.obj["value_type"] = jstr("categorical");
    dim.obj["domain"] = jstr("water_temperature_c");

    EXPECT_EQ(upstream_value_index(m, dim, jint(20)), 0);
    EXPECT_EQ(upstream_value_index(m, dim, jint(40)), 2);
    EXPECT_EQ(upstream_value_index(m, dim, jint(99)), -1);
}

TEST(BayesUpdate, UpstreamValueIndexBinned) {
    Model m = make_shared_model();
    Attribute up;
    up.support.kind = Json::Kind::Object;
    up.support.obj["bin_edges"] = jarr({jfloat(0.0), jfloat(10.0), jfloat(20.0)});
    m.attributes["spin_minutes"] = up;

    Json dim;
    dim.kind = Json::Kind::Object;
    dim.obj["value_type"] = jstr("binned");
    dim.obj["domain"] = jstr("spin_minutes");

    EXPECT_EQ(upstream_value_index(m, dim, jfloat(5.0)), 0);
    EXPECT_EQ(upstream_value_index(m, dim, jfloat(15.0)), 1);
}

// --- conservative_mask + m0_fallback（有 mask + 缺失维度） ---

TEST(BayesUpdate, ConservativeMaskAlongMissingDim) {
    Model m = make_shared_model();
    Attribute a;
    a.condition_schema.kind = Json::Kind::Array;
    Json dim;
    dim.kind = Json::Kind::Object;
    dim.obj["name"] = jstr("material");
    dim.obj["kind"] = jstr("observed");
    dim.obj["value_type"] = jstr("categorical");
    dim.obj["domain"] = jstr("material");
    dim.obj["source"] = jstr("observed_attributes.material");
    a.condition_schema.arr.push_back(dim);
    a.arrays["alpha"] = arr2({2, 3}, {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f});
    a.arrays["mask"] = mask2({2, 3}, {1, 1, 0, 0, 1, 1}); // 沿 material 两 cell 的 min = {0,1,0}

    std::map<std::string, std::int64_t> obs_idx; // 缺 material
    std::vector<std::string> missing = {"material"};
    auto cm = conservative_mask(m, a, obs_idx, missing);
    ASSERT_EQ(cm.size(), 3u);
    EXPECT_FLOAT_EQ(cm[0], 0.0f); // min(1,0)=0
    EXPECT_FLOAT_EQ(cm[1], 1.0f); // min(1,1)=1
    EXPECT_FLOAT_EQ(cm[2], 0.0f); // min(0,1)=0
}

TEST(BayesUpdate, M0FallbackWithMask) {
    Model m = make_shared_model();
    Attribute a;
    a.condition_schema.kind = Json::Kind::Array;
    Json dim;
    dim.kind = Json::Kind::Object;
    dim.obj["name"] = jstr("material");
    dim.obj["kind"] = jstr("observed");
    dim.obj["value_type"] = jstr("categorical");
    dim.obj["domain"] = jstr("material");
    dim.obj["source"] = jstr("observed_attributes.material");
    a.condition_schema.arr.push_back(dim);
    a.arrays["alpha"] = arr2({2, 3}, {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f});
    a.arrays["m0_alpha"] = arr2({3}, {3.0f, 2.0f, 1.0f});
    a.arrays["mask"] = mask2({2, 3}, {1, 1, 0, 1, 1, 0}); // min = {1,1,0}

    std::map<std::string, std::int64_t> obs_idx;
    std::vector<std::string> missing = {"material"};
    auto p = m0_fallback(m, a, obs_idx, missing);
    ASSERT_TRUE(p.has_value());
    ASSERT_EQ(p.value().size(), 3u);
    EXPECT_NEAR(p.value()[0], 0.6f, 1e-6); // 3/(3+2)
    EXPECT_NEAR(p.value()[1], 0.4f, 1e-6); // 2/(3+2)
    EXPECT_NEAR(p.value()[2], 0.0f, 1e-6); // mask 0
}

// --- build_options 的 mask 过滤 ---

TEST(BayesUpdate, BuildOptionsMaskFilter) {
    Model m = make_shared_model();
    Attribute a;
    a.condition_schema.kind = Json::Kind::Array;
    a.support.kind = Json::Kind::Object;
    a.support.obj["categories"] = jarr({jint(20), jint(30), jint(40)});
    Json dim;
    dim.kind = Json::Kind::Object;
    dim.obj["name"] = jstr("material");
    dim.obj["kind"] = jstr("observed");
    dim.obj["value_type"] = jstr("categorical");
    dim.obj["domain"] = jstr("material");
    dim.obj["source"] = jstr("observed_attributes.material");
    a.condition_schema.arr.push_back(dim);
    a.arrays["alpha"] = arr2({2, 3}, {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f});
    a.arrays["mask"] = mask2({2, 3}, {1, 0, 1, 1, 0, 1}); // 棉 cell mask={1,0,1}

    Json obs;
    obs.kind = Json::Kind::Object;
    obs.obj["material"] = wrap("棉");

    auto opts = build_options(m, obs, a);
    ASSERT_EQ(opts.size(), 2u); // 20 和 40（30 被掩）
    EXPECT_EQ(opts[0].get_int(), 20);
    EXPECT_EQ(opts[1].get_int(), 40);
}

// --- validate_request：契约在 schema 里，不在引擎里 ---

// 一个「声明了洗衣机观测维」的模型。旧 validate_request 把 weight_kg/material 写死在
// 引擎里，所以这个 schema 根本不需要存在；现在它必须存在，否则没有任何东西可以校验。
Model make_schema_model() {
    Model m = make_shared_model();
    m.shared.obj["vocabularies"].obj["stain"].kind = Json::Kind::Array;
    m.shared.obj["vocabularies"].obj["stain"].arr = {jstr("无污渍"), jstr("酒渍")};

    Attribute a;
    a.target_attribute = "execution_plan.water_temperature_c";
    a.condition_schema.kind = Json::Kind::Array;

    auto dim = [](const char* name, const char* source, const char* value_type, const char* domain,
                  const char* missing_rule) {
        Json d;
        d.kind = Json::Kind::Object;
        d.obj["name"] = jstr(name);
        d.obj["kind"] = jstr("observed");
        d.obj["value_type"] = jstr(value_type);
        d.obj["source"] = jstr(source);
        d.obj["domain"] = jstr(domain);
        if (missing_rule != nullptr) {
            d.obj["missing_rule"] = jstr(missing_rule);
        }
        return d;
    };
    a.condition_schema.arr.push_back(
        dim("material", "observed_attributes.material", "categorical", "material", "safe_abstain"));
    a.condition_schema.arr.push_back(dim("weight_kg", "observed_attributes.weight_kg", "binned", "weight_kg", nullptr));
    a.condition_schema.arr.push_back(dim("stain", "observed_attributes.stain", "categorical", "stain", "m0_fallback"));

    m.attributes[a.target_attribute] = a;
    return m;
}

// --- validate_request 更多 reject 分支 ---

TEST(BayesUpdate, ValidateRequestRejectsNonPositiveWeight) {
    Model m = make_schema_model();
    Json obs;
    obs.kind = Json::Kind::Object;
    obs.obj["weight_kg"] = jfloat(0.0); // 非正 → reject
    obs.obj["material"] = wrap("棉");
    EXPECT_EQ(validate_request(m, obs), XPERT_ERR_FEEDBACK_RANGE);
}

TEST(BayesUpdate, ValidateRequestRejectsOverweight) {
    Model m = make_schema_model();
    Json obs;
    obs.kind = Json::Kind::Object;
    obs.obj["weight_kg"] = jfloat(200.0); // 超上限 100 → reject
    obs.obj["material"] = wrap("棉");
    EXPECT_EQ(validate_request(m, obs), XPERT_ERR_FEEDBACK_RANGE);
}

TEST(BayesUpdate, ValidateRequestRejectsUnknownMaterial) {
    Model m = make_schema_model();
    Json obs;
    obs.kind = Json::Kind::Object;
    obs.obj["weight_kg"] = jfloat(2.0);
    obs.obj["material"] = wrap("丝绸"); // 词表外 → reject
    EXPECT_EQ(validate_request(m, obs), XPERT_ERR_FEEDBACK_RANGE);
}

TEST(BayesUpdate, ValidateRequestRejectsMissingRequiredDimension) {
    // weight_kg 的 missing_rule 缺省 = 物理必需（训练侧记录级拒绝），缺失即拒绝。
    Model m = make_schema_model();
    Json obs;
    obs.kind = Json::Kind::Object;
    obs.obj["material"] = wrap("棉");
    EXPECT_EQ(validate_request(m, obs), XPERT_ERR_FEEDBACK_RANGE);
}

TEST(BayesUpdate, ValidateRequestAllowsMissingSoftDimension) {
    Model m = make_schema_model();
    Json obs;
    obs.kind = Json::Kind::Object;
    obs.obj["weight_kg"] = jfloat(2.0);
    obs.obj["material"] = wrap("棉");
    EXPECT_EQ(validate_request(m, obs), XPERT_OK);
}

TEST(BayesUpdate, ValidateRequestAllowsOutOfVocabularySoftDimension) {
    // m0_fallback 的语义是「读不懂就退」，判成拒绝会把回退变成报错。
    Model m = make_schema_model();
    Json obs;
    obs.kind = Json::Kind::Object;
    obs.obj["weight_kg"] = jfloat(2.0);
    obs.obj["material"] = wrap("棉");
    obs.obj["stain"] = wrap("咖啡渍"); // 不在 stain 词表里
    EXPECT_EQ(validate_request(m, obs), XPERT_OK);
}

TEST(BayesUpdate, ValidateRequestIsDomainAgnostic) {
    // 没有任何洗衣机字段：只有声明了 schema 的域才被校验，引擎不知域名。
    Model m = make_shared_model();
    m.shared.obj["vocabularies"].obj["mode"].kind = Json::Kind::Array;
    m.shared.obj["vocabularies"].obj["mode"].arr = {jstr("off"), jstr("low")};
    m.shared.obj["condition_binning"].obj["level"].kind = Json::Kind::Array;
    m.shared.obj["condition_binning"].obj["level"].arr = {jfloat(0.0), jfloat(10.0)};

    Attribute a;
    a.target_attribute = "output.power";
    a.condition_schema.kind = Json::Kind::Array;
    Json d1;
    d1.kind = Json::Kind::Object;
    d1.obj["source"] = jstr("observed_attributes.mode");
    d1.obj["value_type"] = jstr("categorical");
    d1.obj["domain"] = jstr("mode");
    d1.obj["missing_rule"] = jstr("safe_abstain");
    a.condition_schema.arr.push_back(d1);
    Json d2;
    d2.kind = Json::Kind::Object;
    d2.obj["source"] = jstr("observed_attributes.level");
    d2.obj["value_type"] = jstr("binned");
    d2.obj["domain"] = jstr("level");
    a.condition_schema.arr.push_back(d2);
    m.attributes[a.target_attribute] = a;

    Json obs;
    obs.kind = Json::Kind::Object;
    obs.obj["mode"] = wrap("low");
    obs.obj["level"] = jfloat(5.0);
    EXPECT_EQ(validate_request(m, obs), XPERT_OK);

    Json missing_mode;
    missing_mode.kind = Json::Kind::Object;
    missing_mode.obj["level"] = jfloat(5.0);
    EXPECT_EQ(validate_request(m, missing_mode), XPERT_ERR_FEEDBACK_RANGE);
}

// --- apply_feedback 门控哨兵跳过 + 观测缺失只进 m0 ---

TEST(BayesUpdate, ApplyFeedbackSkipsGateSentinel) {
    Model m = make_shared_model();
    Attribute a;
    a.target_attribute = "execution_plan.soak_minutes";
    a.support.kind = Json::Kind::Object;
    a.support.obj["categories"] = jarr({jint(10), jint(20)});
    a.gate.kind = Json::Kind::Object;
    a.gate.obj["else_value"] = jint(0);
    a.arrays["alpha"] = arr2({1, 2}, {5.0f, 1.0f});
    a.arrays["m0_alpha"] = arr2({2}, {1.0f, 1.0f});
    a.condition_schema.kind = Json::Kind::Array;
    m.attributes["execution_plan.soak_minutes"] = a;
    m.topology_order = {"execution_plan.soak_minutes"};

    BayesFeedback fb;
    fb.observed.kind = Json::Kind::Object;
    fb.observed.obj["weight_kg"] = jfloat(2.0);
    fb.observed.obj["material"] = wrap("棉");
    fb.selections.kind = Json::Kind::Object;
    fb.selections.obj["execution_plan.soak_minutes"] = jint(0); // 哨兵 → 跳过

    EXPECT_EQ(apply_feedback(m, fb), XPERT_OK);
    EXPECT_FLOAT_EQ(m.attributes.at("execution_plan.soak_minutes").arrays.at("m0_alpha").f1(0), 1.0f); // 未变
}

TEST(BayesUpdate, ApplyFeedbackMissingObsOnlyM0) {
    Model m = make_shared_model();
    m.shared.obj["vocabularies"].obj["stain"].kind = Json::Kind::Array;
    m.shared.obj["vocabularies"].obj["stain"].arr = {jstr("无污渍"), jstr("油脂污渍")};

    Attribute a;
    a.target_attribute = "water_temperature_c";
    a.support.kind = Json::Kind::Object;
    a.support.obj["categories"] = jarr({jint(20), jint(30), jint(40)});
    a.arrays["alpha"] = arr2({2, 3}, {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f});
    a.arrays["m0_alpha"] = arr2({3}, {1.0f, 1.0f, 1.0f});
    a.condition_schema.kind = Json::Kind::Array;
    Json dim;
    dim.kind = Json::Kind::Object;
    dim.obj["name"] = jstr("stain");
    dim.obj["kind"] = jstr("observed");
    dim.obj["value_type"] = jstr("categorical");
    dim.obj["domain"] = jstr("stain");
    dim.obj["source"] = jstr("observed_attributes.stain");
    // 软维要在 schema 里说出来：缺省 missing_rule 的含义是「物理必需，缺失即拒绝」，
    // 而 stain 在真实 model.bin 里是 m0_fallback。测试模型也必须声明它，否则它测的是
    // 一个数据里不存在的契约。
    dim.obj["missing_rule"] = jstr("m0_fallback");
    a.condition_schema.arr.push_back(dim);
    m.attributes["water_temperature_c"] = a;
    m.topology_order = {"water_temperature_c"};

    BayesFeedback fb;
    fb.observed.kind = Json::Kind::Object;
    fb.observed.obj["weight_kg"] = jfloat(2.0);
    fb.observed.obj["material"] = wrap("棉"); // validate 通过
    // 观测缺 stain → locate_observed_dim 返回 -1 → skip_cell → 只进 m0
    fb.selections.kind = Json::Kind::Object;
    fb.selections.obj["water_temperature_c"] = jint(30);

    EXPECT_EQ(apply_feedback(m, fb), XPERT_OK);
    EXPECT_FLOAT_EQ(m.attributes.at("water_temperature_c").arrays.at("m0_alpha").f1(1), 2.0f); // 只进 m0
    EXPECT_FLOAT_EQ(m.attributes.at("water_temperature_c").arrays.at("alpha").f2(0, 1), 1.0f); // alpha 未变
}

// --- m0_frozen：冻结的空 cell 回退永不学习（DoD 4 / D-09）---

namespace {

// 一个观测可判别的二维 cell 模型：dim0 = material(2)，dim1 = stain(2)，k = 2。
// 与 F2 包同形（字符串类别），顺带覆盖 support_index 的 kind 推导。
Model make_conditioned_model(bool freeze_m0) {
    Model m = make_shared_model();

    Attribute a;
    a.target_attribute = "program";
    a.support.kind = Json::Kind::Object;
    a.support.obj["categories"] = jarr({jstr("gentle"), jstr("intense")});
    a.arrays["alpha"] = arr2({4, 2},
                             {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f});
    a.arrays["m0_alpha"] = arr2({2}, {1.0f, 1.0f});
    a.condition_schema.kind = Json::Kind::Array;
    for (const char* dim_name : {"material", "stain"}) {
        Json dim;
        dim.kind = Json::Kind::Object;
        dim.obj["name"] = jstr(dim_name);
        dim.obj["kind"] = jstr("observed");
        dim.obj["value_type"] = jstr("categorical");
        dim.obj["domain"] = jstr(dim_name);
        dim.obj["source"] = jstr(std::string("observed_attributes.") + dim_name);
        dim.obj["missing_rule"] = jstr("m0_fallback");
        a.condition_schema.arr.push_back(dim);
    }
    a.m0_frozen = freeze_m0;
    m.attributes["program"] = a;
    m.topology_order = {"program"};

    m.shared.obj["vocabularies"].obj["material"].kind = Json::Kind::Array;
    m.shared.obj["vocabularies"].obj["material"].arr = {jstr("棉"), jstr("丝")};
    m.shared.obj["vocabularies"].obj["stain"].kind = Json::Kind::Array;
    m.shared.obj["vocabularies"].obj["stain"].arr = {jstr("无污渍"), jstr("油脂污渍")};
    return m;
}

BayesFeedback conditioned_feedback(const char* intended) {
    BayesFeedback fb;
    fb.observed.kind = Json::Kind::Object;
    fb.observed.obj["weight_kg"] = jfloat(2.0);
    fb.observed.obj["material"] = wrap("棉");
    fb.observed.obj["stain"] = wrap("油脂污渍");
    fb.selections.kind = Json::Kind::Object;
    fb.selections.obj["program"] = jstr(intended);
    return fb;
}

}  // namespace

TEST(BayesUpdate, FrozenM0AbsorbsNothingWhileTheCellLearns) {
    Model m = make_conditioned_model(true);
    for (int i = 0; i < 3; ++i) {
        ASSERT_EQ(apply_feedback(m, conditioned_feedback("intense")), XPERT_OK);
    }
    const Attribute& a = m.attributes.at("program");
    // 已知 cell（棉 x 油脂污渍 = 索引 1）学习：intense 那一格长到 4。
    EXPECT_FLOAT_EQ(a.arrays.at("alpha").f2(1, 1), 4.0f);
    EXPECT_FLOAT_EQ(a.arrays.at("alpha").f2(1, 0), 1.0f);
    // 冻结的回退一个字都没学到：这正是「未知输入仍给最安全答案」的依据。
    EXPECT_FLOAT_EQ(a.arrays.at("m0_alpha").f1(0), 1.0f);
    EXPECT_FLOAT_EQ(a.arrays.at("m0_alpha").f1(1), 1.0f);
}

TEST(BayesUpdate, UnfrozenM0StillLearnsSoTheFrozenTestIsNotVacuous) {
    Model m = make_conditioned_model(false);
    ASSERT_EQ(apply_feedback(m, conditioned_feedback("intense")), XPERT_OK);
    // 同一个反馈：不冻结时 m0 会吃到这一票，冻结时不会。两条测试共用一套输入，
    // 所以「冻结后 m0 不变」不可能是「反馈根本没生效」的假象。
    EXPECT_FLOAT_EQ(m.attributes.at("program").arrays.at("m0_alpha").f1(1), 2.0f);
}

TEST(BayesUpdate, JunkSelectionIsRejectedRatherThanSilentlyDropped) {
    // support_index 曾把「类别是字符串」当成「找不到」，导致 F2 包永远学不到东西。
    // 这条测试锁住字符串类别的学习路径：一个不在词表里的选择必须报错，
    // 而一个在词表里的选择必须真的落到对应格。
    Model m = make_conditioned_model(true);
    BayesFeedback bad = conditioned_feedback("no_such_category");
    EXPECT_NE(apply_feedback(m, bad), XPERT_OK);
}
