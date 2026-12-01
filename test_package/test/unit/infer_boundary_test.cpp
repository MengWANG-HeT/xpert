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
    EXPECT_EQ(bin_index(0.0f, edges), 0);    // 左闭
    EXPECT_EQ(bin_index(9.99f, edges), 0);
    EXPECT_EQ(bin_index(10.0f, edges), 1);   // 右开
    EXPECT_EQ(bin_index(19.99f, edges), 1);
    EXPECT_EQ(bin_index(20.0f, edges), 2);
    EXPECT_EQ(bin_index(29.99f, edges), 2);
    EXPECT_EQ(bin_index(30.0f, edges), 2);   // 上溢回退到最后一箱（size-2=2）
    EXPECT_EQ(bin_index(100.0f, edges), 2);  // 远超，同样回退最后一箱
    EXPECT_EQ(bin_index(5.0f, {}), -1);      // 空 edges
}

// --- support_values 的 bin_edges 分支 ---

TEST(InferBoundary, SupportValuesBinned) {
    Attribute attr;
    attr.support.kind = Json::Kind::Object;
    Json edges;
    edges.kind = Json::Kind::Array;
    edges.arr = {jfloat(0.0), jfloat(10.0), jfloat(20.0)};
    attr.support.obj["bin_edges"] = edges;

    auto vals = support_values(attr);
    ASSERT_EQ(vals.size(), 2u);
    EXPECT_DOUBLE_EQ(vals[0].as_float, 5.0);
    EXPECT_DOUBLE_EQ(vals[1].as_float, 15.0);
}

TEST(InferBoundary, SupportValuesEmpty) {
    Attribute attr;
    attr.support.kind = Json::Kind::Object;
    auto vals = support_values(attr);
    EXPECT_TRUE(vals.empty());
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
    EXPECT_TRUE(is_empty_cell(alpha, 1));  // 第二行全 1.0
}

// --- cell_dist 的 2D mask 分支 ---

TEST(InferBoundary, CellDistWithTwoDimMask) {
    Attribute attr;
    attr.arrays["alpha"] = arr2({1, 3}, {3.0f, 1.0f, 1.0f});
    attr.arrays["mask"] = mask2({1, 3}, {1, 0, 1});

    auto dist = cell_dist(attr, 0);
    ASSERT_TRUE(dist.has_value());
    EXPECT_NEAR(dist.value()[0], 0.75f, 1e-6);  // 3/(3+1)，档1被掩
    EXPECT_NEAR(dist.value()[1], 0.0f, 1e-6);
    EXPECT_NEAR(dist.value()[2], 0.25f, 1e-6);
}

// --- dim_size 的 binarize_members / binned 分支 ---

TEST(InferBoundary, DimSizeBinarizeAndBinned) {
    Model m;
    m.shared.kind = Json::Kind::Object;
    Json binning;
    binning.kind = Json::Kind::Object;
    Json cats;
    cats.kind = Json::Kind::Array;
    cats.arr = {jstr("a"), jstr("b"), jstr("c")};
    binning.obj["domain"] = cats;
    m.shared.obj["condition_binning"] = binning;

    Json dim_bin;
    dim_bin.kind = Json::Kind::Object;
    dim_bin.obj["binarize_members"] = jstr("x");
    EXPECT_EQ(dim_size(m, dim_bin), 2);

    Json dim_binned;
    dim_binned.kind = Json::Kind::Object;
    dim_binned.obj["value_type"] = jstr("binned");
    dim_binned.obj["domain"] = jstr("domain");
    EXPECT_EQ(dim_size(m, dim_binned), 2);  // 3 边界 - 1 = 2 箱

    Json dim_cat;
    dim_cat.kind = Json::Kind::Object;
    dim_cat.obj["value_type"] = jstr("categorical");
    dim_cat.obj["domain"] = jstr("domain");
    EXPECT_EQ(dim_size(m, dim_cat), 3);
}

// --- locate_categorical_dim 各分支 ---

TEST(InferBoundary, LocateCategoricalDimUnavailableAndMissing) {
    Model m;
    m.shared.kind = Json::Kind::Object;
    Json binning;
    binning.kind = Json::Kind::Object;
    Json cats;
    cats.kind = Json::Kind::Array;
    cats.arr = {jstr("a"), jstr("b")};
    binning.obj["mat"] = cats;
    m.shared.obj["condition_binning"] = binning;

    Json dim;
    dim.kind = Json::Kind::Object;
    dim.obj["name"] = jstr("material");
    dim.obj["domain"] = jstr("mat");

    // obs 无该字段
    Json obs;
    obs.kind = Json::Kind::Object;
    EXPECT_EQ(locate_categorical_dim(m, obs, dim), -1);

    // available == 0
    Json wrap;
    wrap.kind = Json::Kind::Object;
    wrap.obj["value"] = jstr("a");
    wrap.obj["available"] = jint(0);
    obs.obj["material"] = wrap;
    EXPECT_EQ(locate_categorical_dim(m, obs, dim), -1);

    // value 空字符串
    Json wrap2;
    wrap2.kind = Json::Kind::Object;
    wrap2.obj["value"] = jstr("");
    wrap2.obj["available"] = jint(1);
    obs.obj["material"] = wrap2;
    EXPECT_EQ(locate_categorical_dim(m, obs, dim), -1);

    // 词表外
    Json wrap3;
    wrap3.kind = Json::Kind::Object;
    wrap3.obj["value"] = jstr("zzz");
    wrap3.obj["available"] = jint(1);
    obs.obj["material"] = wrap3;
    EXPECT_EQ(locate_categorical_dim(m, obs, dim), -1);

    // 命中
    Json wrap4;
    wrap4.kind = Json::Kind::Object;
    wrap4.obj["value"] = jstr("b");
    wrap4.obj["available"] = jint(1);
    obs.obj["material"] = wrap4;
    EXPECT_EQ(locate_categorical_dim(m, obs, dim), 1);
}

// --- locate_condition 的 binned 分支 ---

TEST(InferBoundary, LocateConditionBinned) {
    Model m;
    m.shared.kind = Json::Kind::Object;
    Json binning;
    binning.kind = Json::Kind::Object;
    Json edges;
    edges.kind = Json::Kind::Array;
    edges.arr = {jfloat(0.0), jfloat(10.0), jfloat(20.0)};
    binning.obj["weight"] = edges;
    m.shared.obj["condition_binning"] = binning;

    Attribute attr;
    attr.condition_schema.kind = Json::Kind::Array;
    Json dim;
    dim.kind = Json::Kind::Object;
    dim.obj["name"] = jstr("weight_kg");
    dim.obj["value_type"] = jstr("binned");
    dim.obj["domain"] = jstr("weight");
    attr.condition_schema.arr.push_back(dim);

    Json obs;
    obs.kind = Json::Kind::Object;
    obs.obj["weight_kg"] = jfloat(5.0);

    auto idxs = locate_condition(m, obs, attr);
    ASSERT_TRUE(idxs.has_value());
    EXPECT_EQ(idxs.value()[0], 0);

    // 缺失 → 失败
    Json obs2;
    obs2.kind = Json::Kind::Object;
    auto idxs2 = locate_condition(m, obs2, attr);
    EXPECT_FALSE(idxs2.has_value());
}

// --- json_equal 各 kind ---

TEST(InferBoundary, JsonEqualAllKinds) {
    EXPECT_TRUE(json_equal(jint(1), jint(1)));
    EXPECT_FALSE(json_equal(jint(1), jint(2)));
    EXPECT_TRUE(json_equal(jfloat(1.5), jfloat(1.5)));
    EXPECT_FALSE(json_equal(jfloat(1.5), jfloat(2.5)));
    EXPECT_TRUE(json_equal(jstr("x"), jstr("x")));
    EXPECT_FALSE(json_equal(jstr("x"), jstr("y")));
    EXPECT_TRUE(json_equal(jbool(true), jbool(true)));
    EXPECT_FALSE(json_equal(jbool(true), jbool(false)));
    EXPECT_TRUE(json_equal(Json::null(), Json::null()));
    EXPECT_FALSE(json_equal(jint(1), jstr("1")));
    EXPECT_TRUE(json_equal(jint(1), jfloat(1.0)));  // 数字混合
    EXPECT_FALSE(json_equal(jint(1), jfloat(1.5)));

    Json arr;
    arr.kind = Json::Kind::Array;
    Json obj;
    obj.kind = Json::Kind::Object;
    EXPECT_FALSE(json_equal(arr, obj));  // 不可比类型
}

// --- eval_deterministic_gate 的 == / not_in / 路径缺失 ---

TEST(InferBoundary, DeterministicGateEq) {
    Json obs;
    obs.kind = Json::Kind::Object;
    obs.obj["flag"] = jint(1);

    // == 命中（扁平查找）
    Json gate_eq;
    gate_eq.kind = Json::Kind::Object;
    Json pw_eq;
    pw_eq.kind = Json::Kind::Array;
    pw_eq.arr = {jstr("flag"), jstr("=="), jint(1)};
    gate_eq.obj["positive_when"] = pw_eq;
    EXPECT_TRUE(eval_deterministic_gate(obs, gate_eq));

    // == 不命中
    Json gate_ne2;
    gate_ne2.kind = Json::Kind::Object;
    Json pw_ne2;
    pw_ne2.kind = Json::Kind::Array;
    pw_ne2.arr = {jstr("flag"), jstr("=="), jint(0)};
    gate_ne2.obj["positive_when"] = pw_ne2;
    EXPECT_FALSE(eval_deterministic_gate(obs, gate_ne2));

    // 路径缺失（field 不存在）
    Json gate_missing;
    gate_missing.kind = Json::Kind::Object;
    Json pw_missing;
    pw_missing.kind = Json::Kind::Array;
    pw_missing.arr = {jstr("nonexistent"), jstr("=="), jint(1)};
    gate_missing.obj["positive_when"] = pw_missing;
    EXPECT_FALSE(eval_deterministic_gate(obs, gate_missing));

    // 点路径 "section.field"：只用 field 段扁平查找
    Json obs_flat;
    obs_flat.kind = Json::Kind::Object;
    obs_flat.obj["prewash"] = jint(1);
    Json gate_dot;
    gate_dot.kind = Json::Kind::Object;
    Json pw_dot;
    pw_dot.kind = Json::Kind::Array;
    pw_dot.arr = {jstr("execution_plan.prewash"), jstr("=="), jint(1)};
    gate_dot.obj["positive_when"] = pw_dot;
    EXPECT_TRUE(eval_deterministic_gate(obs_flat, gate_dot));
}

TEST(InferBoundary, DeterministicGateNotIn) {
    // not_in：wrapper 对象，value 不在禁止列表 → gate 开
    Json obs;
    obs.kind = Json::Kind::Object;
    Json wrap;
    wrap.kind = Json::Kind::Object;
    wrap.obj["value"] = jstr("棉");
    wrap.obj["available"] = jint(1);
    obs.obj["garment_type"] = wrap;

    Json gate;
    gate.kind = Json::Kind::Object;
    Json pw;
    pw.kind = Json::Kind::Array;
    Json banned;
    banned.kind = Json::Kind::Array;
    banned.arr = {jstr("运动服"), jstr("毛巾织物")};
    pw.arr = {jstr("observed_attributes.garment_type"), jstr("not_in"), banned};
    gate.obj["positive_when"] = pw;
    EXPECT_TRUE(eval_deterministic_gate(obs, gate));

    // value 在禁止列表 → gate 关
    Json obs2;
    obs2.kind = Json::Kind::Object;
    Json wrap2;
    wrap2.kind = Json::Kind::Object;
    wrap2.obj["value"] = jstr("运动服");
    wrap2.obj["available"] = jint(1);
    obs2.obj["garment_type"] = wrap2;
    EXPECT_FALSE(eval_deterministic_gate(obs2, gate));

    // available == 0 → gate 关
    Json obs3;
    obs3.kind = Json::Kind::Object;
    Json wrap3;
    wrap3.kind = Json::Kind::Object;
    wrap3.obj["value"] = jstr("棉");
    wrap3.obj["available"] = jint(0);
    obs3.obj["garment_type"] = wrap3;
    EXPECT_FALSE(eval_deterministic_gate(obs3, gate));

    // 未知 op → 默认关
    Json gate_bad;
    gate_bad.kind = Json::Kind::Object;
    Json pw_bad;
    pw_bad.kind = Json::Kind::Array;
    pw_bad.arr = {jstr("flag"), jstr(">"), jint(1)};
    gate_bad.obj["positive_when"] = pw_bad;
    EXPECT_FALSE(eval_deterministic_gate(obs, gate_bad));
}

// --- value_at 的 bin_edges 分支 ---

TEST(InferBoundary, ValueAtBinned) {
    Attribute attr;
    attr.support.kind = Json::Kind::Object;
    Json edges;
    edges.kind = Json::Kind::Array;
    edges.arr = {jfloat(0.0), jfloat(10.0), jfloat(20.0)};
    attr.support.obj["bin_edges"] = edges;

    Json v = value_at(attr, 0);
    EXPECT_DOUBLE_EQ(v.as_float, 5.0);
    v = value_at(attr, 1);
    EXPECT_DOUBLE_EQ(v.as_float, 15.0);
}

// --- infer_attribute 的 gate probabilistic 分支 + 空 condition ---

TEST(InferBoundary, InferAttributeProbabilisticGateReturnsElse) {
    Model m;
    Attribute attr;
    attr.target_attribute = "dry_temperature_c";
    attr.gate.kind = Json::Kind::Object;
    attr.gate.obj["type"] = jstr("probabilistic");
    attr.gate.obj["else_value"] = jstr("not_applicable");

    Json obs;
    obs.kind = Json::Kind::Object;

    auto v = infer_attribute(m, obs, attr);
    ASSERT_TRUE(v.has_value());
    EXPECT_EQ(v.value().get_string(), "not_applicable");
}

// --- infer 的 topology_order 属性缺失 ---

TEST(InferBoundary, InferMissingAttributeFails) {
    Model m;
    m.topology_order = {"missing_attr"};

    Json req;
    req.kind = Json::Kind::Object;

    auto rec = infer(m, req);
    EXPECT_FALSE(rec.has_value());
    EXPECT_EQ(rec.error(), XPERT_ERR_MODEL_SHAPE);
}
