#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "xpert/engine/bayes/infer.hpp"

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

}  // namespace

// --- bin_index 边界 ---

TEST(InferBoundary, BinIndexEdges) {
    std::vector<float> edges = {0.0f, 10.0f, 20.0f, 30.0f};
    EXPECT_EQ(bin_index(0.0f, edges), 0);
    EXPECT_EQ(bin_index(9.99f, edges), 0);
    EXPECT_EQ(bin_index(10.0f, edges), 1);
    EXPECT_EQ(bin_index(19.99f, edges), 1);
    EXPECT_EQ(bin_index(20.0f, edges), 2);
    EXPECT_EQ(bin_index(29.99f, edges), 2);
    EXPECT_EQ(bin_index(30.0f, edges), 2);
    EXPECT_EQ(bin_index(100.0f, edges), 2);
    EXPECT_EQ(bin_index(5.0f, {}), -1);
}

// --- support_values 的 bin_edges 分支 ---

TEST(InferBoundary, SupportValuesBinned) {
    Attribute attr;
    attr.support.kind = Json::Kind::Object;
    attr.support.obj["bin_edges"] = jarr({jfloat(0.0), jfloat(10.0), jfloat(20.0)});

    auto vals = support_values(attr);
    ASSERT_EQ(vals.size(), 2u);
    EXPECT_DOUBLE_EQ(vals[0].as_float, 5.0);
    EXPECT_DOUBLE_EQ(vals[1].as_float, 15.0);
}

TEST(InferBoundary, SupportValuesEmpty) {
    Attribute attr;
    attr.support.kind = Json::Kind::Object;
    EXPECT_TRUE(support_values(attr).empty());
}

// --- dist_size / is_empty_cell ---

TEST(InferBoundary, DistSizeEmptyShape) {
    Array a;
    a.shape = {};
    EXPECT_EQ(dist_size(a), 0);
}

TEST(InferBoundary, IsEmptyCellTwoDimWithDifferentValues) {
    Array alpha = arr2({2, 3}, {1.0f, 2.0f, 1.0f, 1.0f, 1.0f, 1.0f});
    EXPECT_FALSE(is_empty_cell(alpha, 0));
    EXPECT_TRUE(is_empty_cell(alpha, 1));
}

// --- cell_dist 的 2D mask 分支 ---

TEST(InferBoundary, CellDistWithTwoDimMask) {
    Attribute attr;
    attr.arrays["alpha"] = arr2({1, 3}, {3.0f, 1.0f, 1.0f});
    attr.arrays["mask"] = mask2({1, 3}, {1, 0, 1});

    auto dist = cell_dist(attr, 0);
    ASSERT_TRUE(dist.has_value());
    EXPECT_NEAR(dist.value()[0], 0.75f, 1e-6);
    EXPECT_NEAR(dist.value()[1], 0.0f, 1e-6);
    EXPECT_NEAR(dist.value()[2], 0.25f, 1e-6);
}

// --- dim_size 四象限（categorical/binned × observed/upstream）+ binarize_members ---

TEST(InferBoundary, DimSizeBinarizeAndBinned) {
    Model m;
    m.shared.kind = Json::Kind::Object;
    m.shared.obj["condition_binning"] = Json::null();
    Json binning;
    binning.kind = Json::Kind::Object;
    binning.obj["weight_kg"] = jarr({jfloat(0.0), jfloat(1.0), jfloat(2.0), jfloat(3.0)});
    m.shared.obj["condition_binning"] = binning;

    Json dim_bin;
    dim_bin.kind = Json::Kind::Object;
    dim_bin.obj["binarize_members"] = jstr("x");
    EXPECT_EQ(dim_size(m, dim_bin), 2);

    Json dim_binned;
    dim_binned.kind = Json::Kind::Object;
    dim_binned.obj["value_type"] = jstr("binned");
    dim_binned.obj["domain"] = jstr("weight_kg");
    EXPECT_EQ(dim_size(m, dim_binned), 3);  // 4 边界 - 1 = 3 箱
}

TEST(InferBoundary, DimSizeCategoricalFromVocabularies) {
    Model m;
    m.shared.kind = Json::Kind::Object;
    Json vocab;
    vocab.kind = Json::Kind::Object;
    vocab.obj["material"] = jarr({jstr("棉"), jstr("化纤"), jstr("羊毛")});
    m.shared.obj["vocabularies"] = vocab;

    Json dim;
    dim.kind = Json::Kind::Object;
    dim.obj["value_type"] = jstr("categorical");
    dim.obj["domain"] = jstr("material");
    EXPECT_EQ(dim_size(m, dim), 3);
}

TEST(InferBoundary, DimSizeUpstreamCategorical) {
    Model m;
    Attribute up;
    up.support.kind = Json::Kind::Object;
    up.support.obj["categories"] = jarr({jint(20), jint(30), jint(40)});
    m.attributes["water_temperature_c"] = up;

    Json dim;
    dim.kind = Json::Kind::Object;
    dim.obj["value_type"] = jstr("categorical");
    dim.obj["kind"] = jstr("upstream");
    dim.obj["domain"] = jstr("water_temperature_c");
    EXPECT_EQ(dim_size(m, dim), 3);
}

// --- locate_observed_dim 各分支 ---

TEST(InferBoundary, LocateObservedDimCategorical) {
    Model m;
    m.shared.kind = Json::Kind::Object;
    Json vocab;
    vocab.kind = Json::Kind::Object;
    vocab.obj["material"] = jarr({jstr("棉"), jstr("化纤")});
    m.shared.obj["vocabularies"] = vocab;

    Json dim;
    dim.kind = Json::Kind::Object;
    dim.obj["source"] = jstr("observed_attributes.material");
    dim.obj["domain"] = jstr("material");

    Json obs;
    obs.kind = Json::Kind::Object;
    EXPECT_EQ(locate_observed_dim(m, obs, dim), -1);  // 无字段

    Json wrap;
    wrap.kind = Json::Kind::Object;
    wrap.obj["value"] = jstr("化纤");
    wrap.obj["available"] = jint(1);
    obs.obj["material"] = wrap;
    EXPECT_EQ(locate_observed_dim(m, obs, dim), 1);  // 命中索引 1

    // available == 0
    Json wrap0;
    wrap0.kind = Json::Kind::Object;
    wrap0.obj["value"] = jstr("棉");
    wrap0.obj["available"] = jint(0);
    obs.obj["material"] = wrap0;
    EXPECT_EQ(locate_observed_dim(m, obs, dim), -1);

    // 词表外
    Json wrapx;
    wrapx.kind = Json::Kind::Object;
    wrapx.obj["value"] = jstr("丝绸");
    wrapx.obj["available"] = jint(1);
    obs.obj["material"] = wrapx;
    EXPECT_EQ(locate_observed_dim(m, obs, dim), -1);
}

TEST(InferBoundary, LocateObservedDimBinarizeMembers) {
    Model m;
    Json dim;
    dim.kind = Json::Kind::Object;
    dim.obj["source"] = jstr("observed_attributes.garment_type");
    dim.obj["binarize_members"] = jarr({jstr("毛巾织物"), jstr("床品")});

    Json obs;
    obs.kind = Json::Kind::Object;
    Json wrap;
    wrap.kind = Json::Kind::Object;
    wrap.obj["value"] = jstr("毛巾织物");
    wrap.obj["available"] = jint(1);
    obs.obj["garment_type"] = wrap;
    EXPECT_EQ(locate_observed_dim(m, obs, dim), 1);  // 成员 → 1

    wrap.obj["value"] = jstr("上装");
    obs.obj["garment_type"] = wrap;
    EXPECT_EQ(locate_observed_dim(m, obs, dim), 0);  // 非成员 → 0
}

TEST(InferBoundary, LocateObservedDimBinned) {
    Model m;
    m.shared.kind = Json::Kind::Object;
    Json binning;
    binning.kind = Json::Kind::Object;
    binning.obj["weight_kg"] = jarr({jfloat(0.0), jfloat(10.0), jfloat(20.0)});
    m.shared.obj["condition_binning"] = binning;

    Json dim;
    dim.kind = Json::Kind::Object;
    dim.obj["source"] = jstr("observed_attributes.weight_kg");
    dim.obj["value_type"] = jstr("binned");
    dim.obj["domain"] = jstr("weight_kg");

    Json obs;
    obs.kind = Json::Kind::Object;
    obs.obj["weight_kg"] = jfloat(5.0);
    EXPECT_EQ(locate_observed_dim(m, obs, dim), 0);
}

// --- json_equal 各 kind ---

TEST(InferBoundary, JsonEqualAllKinds) {
    EXPECT_TRUE(json_equal(jint(1), jint(1)));
    EXPECT_FALSE(json_equal(jint(1), jint(2)));
    EXPECT_TRUE(json_equal(jfloat(1.5), jfloat(1.5)));
    EXPECT_TRUE(json_equal(jstr("x"), jstr("x")));
    EXPECT_TRUE(json_equal(jbool(true), jbool(true)));
    EXPECT_TRUE(json_equal(Json::null(), Json::null()));
    EXPECT_TRUE(json_equal(jint(1), jfloat(1.0)));
    EXPECT_FALSE(json_equal(jint(1), jstr("1")));

    Json arr;
    arr.kind = Json::Kind::Array;
    Json obj;
    obj.kind = Json::Kind::Object;
    EXPECT_FALSE(json_equal(arr, obj));
}

// --- eval_deterministic_gate 返回 Expected<bool> ---

TEST(InferBoundary, DeterministicGateNotIn) {
    Json obs;
    obs.kind = Json::Kind::Object;
    Json wrap;
    wrap.kind = Json::Kind::Object;
    wrap.obj["value"] = jstr("棉");
    wrap.obj["available"] = jint(1);
    obs.obj["garment_type"] = wrap;

    Json gate;
    gate.kind = Json::Kind::Object;
    gate.obj["positive_when"] =
        jarr({jstr("observed_attributes.garment_type"), jstr("not_in"), jarr({jstr("运动服"), jstr("毛巾织物")})});

    auto r = eval_deterministic_gate(obs, gate);
    ASSERT_TRUE(r.has_value());
    EXPECT_TRUE(r.value());

    // 在禁止列表 → gate 关
    wrap.obj["value"] = jstr("运动服");
    obs.obj["garment_type"] = wrap;
    auto r2 = eval_deterministic_gate(obs, gate);
    ASSERT_TRUE(r2.has_value());
    EXPECT_FALSE(r2.value());

    // available == 0 → 弃权（fail）
    wrap.obj["available"] = jint(0);
    obs.obj["garment_type"] = wrap;
    EXPECT_FALSE(eval_deterministic_gate(obs, gate).has_value());
}

TEST(InferBoundary, DeterministicGateEq) {
    Json obs;
    obs.kind = Json::Kind::Object;
    obs.obj["prewash"] = jint(1);

    Json gate;
    gate.kind = Json::Kind::Object;
    gate.obj["positive_when"] = jarr({jstr("execution_plan.prewash"), jstr("=="), jint(1)});
    auto r = eval_deterministic_gate(obs, gate);
    ASSERT_TRUE(r.has_value());
    EXPECT_TRUE(r.value());

    // 路径缺失 → 弃权
    Json gate_missing;
    gate_missing.kind = Json::Kind::Object;
    gate_missing.obj["positive_when"] = jarr({jstr("execution_plan.nope"), jstr("=="), jint(1)});
    EXPECT_FALSE(eval_deterministic_gate(obs, gate_missing).has_value());
}

// --- value_at 的 bin_edges 分支 ---

TEST(InferBoundary, ValueAtBinned) {
    Attribute attr;
    attr.support.kind = Json::Kind::Object;
    attr.support.obj["bin_edges"] = jarr({jfloat(0.0), jfloat(10.0), jfloat(20.0)});

    EXPECT_DOUBLE_EQ(value_at(attr, 0).as_float, 5.0);
    EXPECT_DOUBLE_EQ(value_at(attr, 1).as_float, 15.0);
}
