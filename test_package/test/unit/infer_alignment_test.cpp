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

Json jarr(std::initializer_list<Json> v) {
    Json j;
    j.kind = Json::Kind::Array;
    j.arr = v;
    return j;
}

Json jobj(std::initializer_list<std::pair<std::string, Json>> kv) {
    Json j;
    j.kind = Json::Kind::Object;
    for (const auto& p : kv) {
        j.obj[p.first] = p.second;
    }
    return j;
}

Array arr2(std::vector<std::int64_t> shape, std::vector<float> v) {
    Array a;
    a.dtype = "float32";
    a.shape = std::move(shape);
    a.f32 = std::move(v);
    return a;
}

Json wrap(const std::string& value, int available = 1) {
    return jobj({{"value", jstr(value)}, {"available", jint(available)}});
}

Json dim(const std::string& name, const std::string& kind, const std::string& value_type, const std::string& domain,
         const std::string& source, const std::string& missing_rule = "") {
    Json d;
    d.kind = Json::Kind::Object;
    d.obj["name"] = jstr(name);
    d.obj["kind"] = jstr(kind);
    d.obj["value_type"] = jstr(value_type);
    d.obj["domain"] = jstr(domain);
    d.obj["source"] = jstr(source);
    if (!missing_rule.empty()) {
        d.obj["missing_rule"] = jstr(missing_rule);
    }
    return d;
}

Attribute attr(const std::string& target, Json condition_schema, Json support) {
    Attribute a;
    a.target_attribute = target;
    a.condition_schema = condition_schema;
    a.support = support;
    return a;
}

Model mini_model() {
    Model m;
    m.shared.kind = Json::Kind::Object;
    m.shared.obj["vocabularies"] = jobj({
        {"material", jarr({jstr("棉"), jstr("羊毛")})},
        {"stain", jarr({jstr("无污渍"), jstr("油脂污渍")})},
        {"garment_type", jarr({jstr("上装"), jstr("运动服")})},
    });
    m.shared.obj["condition_binning"] = jobj({{"weight_kg", jarr({jfloat(0.0), jfloat(5.0), jfloat(10.0)})}});

    // 1. prewash: grouped_bernoulli, condition=[stain], support=[0,1]
    {
        Attribute a = attr("execution_plan.prewash",
                           jarr({dim("stain", "observed", "categorical", "stain", "observed_attributes.stain",
                                     "m0_fallback")}),
                           jobj({{"categories", jarr({jint(0), jint(1)})}}));
        a.arrays["alpha"] = arr2({2, 2}, {5.0f, 1.0f, 1.0f, 5.0f});  // 无污渍→0，油脂→1
        a.arrays["m0_alpha"] = arr2({2}, {3.0f, 1.0f});
        m.attributes["execution_plan.prewash"] = a;
    }

    // 2. water_temp: grouped_categorical, condition=[material], support=[20,30,40]
    {
        Attribute a = attr("execution_plan.water_temperature_c",
                           jarr({dim("material", "observed", "categorical", "material", "observed_attributes.material",
                                     "safe_abstain")}),
                           jobj({{"categories", jarr({jint(20), jint(30), jint(40)})}}));
        a.arrays["alpha"] = arr2({2, 3}, {1.0f, 1.0f, 10.0f, 10.0f, 1.0f, 1.0f});  // 棉→40，羊毛→20
        a.arrays["m0_alpha"] = arr2({3}, {1.0f, 1.0f, 1.0f});
        m.attributes["execution_plan.water_temperature_c"] = a;
    }

    // 3. soak: two_stage_gate_categorical, gate=probabilistic(prewash), condition=[stain]
    {
        Attribute a = attr("execution_plan.soak_minutes",
                           jarr({dim("stain", "observed", "categorical", "stain", "observed_attributes.stain",
                                     "m0_fallback")}),
                           jobj({{"categories", jarr({jint(10), jint(20)})}}));
        a.gate = jobj({{"type", jstr("probabilistic")},
                       {"upstream", jstr("execution_plan.prewash")},
                       {"positive_when", jarr({jstr("execution_plan.prewash"), jstr("=="), jint(1)})},
                       {"else_value", jint(0)}});
        a.arrays["alpha"] = arr2({2, 2}, {1.0f, 5.0f, 5.0f, 1.0f});  // 无污渍→20，油脂→10
        a.arrays["m0_alpha"] = arr2({2}, {1.0f, 1.0f});
        m.attributes["execution_plan.soak_minutes"] = a;
    }

    // 4. softener: hurdle_binned, gate=deterministic(garment_type not_in), condition=[weight_kg]
    {
        Attribute a = attr("execution_plan.softener_ml",
                           jarr({dim("weight_kg", "observed", "binned", "weight_kg", "observed_attributes.weight_kg",
                                     "")}),
                           jobj({{"bin_edges", jarr({jfloat(0.0), jfloat(3.0), jfloat(6.0)})}}));
        a.gate = jobj({{"type", jstr("deterministic")},
                       {"positive_when", jarr({jstr("observed_attributes.garment_type"), jstr("not_in"),
                                               jarr({jstr("运动服")})})},
                       {"else_value", jstr("not_applicable")}});
        a.arrays["alpha"] = arr2({2, 2}, {10.0f, 1.0f, 1.0f, 10.0f});  // 轻→1.5，重→4.5
        a.arrays["m0_alpha"] = arr2({2}, {1.0f, 1.0f});
        m.attributes["execution_plan.softener_ml"] = a;
    }

    // 5. wash_minutes: grouped_binned, condition=[water_temp(upstream)], support bin_edges
    {
        Attribute a = attr("execution_plan.wash_minutes",
                           jarr({dim("water_temperature_c", "upstream", "categorical", "execution_plan.water_temperature_c",
                                     "execution_plan.water_temperature_c")}),
                           jobj({{"bin_edges", jarr({jfloat(25.0), jfloat(35.0), jfloat(45.0)})}}));
        a.arrays["alpha"] = arr2({3, 2}, {10.0f, 1.0f, 1.0f, 10.0f, 1.0f, 10.0f});  // temp20→25, 30→35, 40→35
        a.arrays["m0_alpha"] = arr2({2}, {1.0f, 1.0f});
        m.attributes["execution_plan.wash_minutes"] = a;
    }

    m.topology_order = {"execution_plan.prewash", "execution_plan.water_temperature_c",
                        "execution_plan.soak_minutes", "execution_plan.softener_ml", "execution_plan.wash_minutes"};
    return m;
}

Json valid_obs() {
    Json o;
    o.kind = Json::Kind::Object;
    o.obj["material"] = wrap("棉");
    o.obj["garment_type"] = wrap("上装");
    o.obj["stain"] = wrap("无污渍");
    o.obj["weight_kg"] = jfloat(2.5);
    return o;
}

}  // namespace

TEST(InferAlignment, CategoricalConditionAndArgmax) {
    Model m = mini_model();
    Json obs = valid_obs();

    auto rec = infer(m, obs);
    ASSERT_TRUE(rec.has_value()) << static_cast<int>(rec.error());
    // 棉 → water_temp 40；无污渍 → prewash 0
    EXPECT_EQ(rec.value().values.at("execution_plan.water_temperature_c").get_int(), 40);
    EXPECT_EQ(rec.value().values.at("execution_plan.prewash").get_int(), 0);
}

TEST(InferAlignment, FullDistributionExposed) {
    Model m = mini_model();
    Json obs = valid_obs();

    auto rec = infer(m, obs);
    ASSERT_TRUE(rec.has_value());

    const Json& dists = rec.value().dists;
    ASSERT_TRUE(dists.is_object());

    // water_temperature_c：完整输出域 [20,30,40] + 对齐 probs（和为 1，argmax 与 values 一致）
    ASSERT_TRUE(dists.contains("execution_plan.water_temperature_c"));
    const Json& d = dists.at("execution_plan.water_temperature_c");
    ASSERT_TRUE(d.contains("values") && d.contains("probs"));
    const Json& vals = d.at("values");
    const Json& probs = d.at("probs");
    ASSERT_EQ(vals.arr.size(), 3u);
    ASSERT_EQ(probs.arr.size(), 3u);

    double sum = 0.0;
    std::size_t argmax = 0;
    for (std::size_t i = 0; i < probs.arr.size(); ++i) {
        sum += probs.arr[i].get_float();
        if (probs.arr[i].get_float() > probs.arr[argmax].get_float()) {
            argmax = i;
        }
    }
    EXPECT_NEAR(sum, 1.0, 1e-6);
    EXPECT_EQ(vals.arr[argmax].get_int(), rec.value().values.at("execution_plan.water_temperature_c").get_int());
    // 门控属性（soak_minutes）哨兵档也进输出域首项
    ASSERT_TRUE(dists.contains("execution_plan.soak_minutes"));
    const Json& soak = dists.at("execution_plan.soak_minutes");
    EXPECT_EQ(soak.at("values").arr.size(), soak.at("probs").arr.size());
}

TEST(InferAlignment, ProbabilisticGateFollowsUpstream) {
    Model m = mini_model();
    Json obs = valid_obs();

    auto rec = infer(m, obs);
    ASSERT_TRUE(rec.has_value());
    // prewash=0 → 门关 → soak=0（else_value）
    EXPECT_EQ(rec.value().values.at("execution_plan.soak_minutes").get_int(), 0);

    // 油脂污渍 → prewash=1 → 门开 → soak ∈ {10,20}
    obs.obj["stain"] = wrap("油脂污渍");
    auto rec2 = infer(m, obs);
    ASSERT_TRUE(rec2.has_value());
    EXPECT_EQ(rec2.value().values.at("execution_plan.prewash").get_int(), 1);
    const std::int64_t soak = rec2.value().values.at("execution_plan.soak_minutes").get_int();
    EXPECT_TRUE(soak == 10 || soak == 20);
}

TEST(InferAlignment, DeterministicGateNotIn) {
    Model m = mini_model();
    Json obs = valid_obs();

    auto rec = infer(m, obs);
    ASSERT_TRUE(rec.has_value());
    // 上装 → gate 开 → softener 是数值
    EXPECT_NE(rec.value().values.at("execution_plan.softener_ml").get_string(), "not_applicable");

    // 运动服 → gate 关 → softener = not_applicable
    obs.obj["garment_type"] = wrap("运动服");
    auto rec2 = infer(m, obs);
    ASSERT_TRUE(rec2.has_value());
    EXPECT_EQ(rec2.value().values.at("execution_plan.softener_ml").get_string(), "not_applicable");
}

TEST(InferAlignment, MissingStainFallsBackToM0) {
    Model m = mini_model();
    Json obs = valid_obs();
    obs.obj.erase("stain");  // 缺 stain → m0_fallback

    auto rec = infer(m, obs);
    ASSERT_TRUE(rec.has_value());
    // prewash 缺 stain 仍能推理（m0 回退）
    EXPECT_TRUE(rec.value().values.contains("execution_plan.prewash"));
}

TEST(InferAlignment, UpstreamMarginalization) {
    Model m = mini_model();
    Json obs = valid_obs();

    auto rec = infer(m, obs);
    ASSERT_TRUE(rec.has_value());
    // 棉 → water_temp 40（分布 [0.083,0.083,0.833]）；wash_minutes 边缘化后 argmax=索引1 → 箱中点 40
    EXPECT_DOUBLE_EQ(rec.value().values.at("execution_plan.wash_minutes").get_float(), 40.0);
}

TEST(InferAlignment, EntryValidationRejectsInvalidWeight) {
    Model m = mini_model();
    Json obs = valid_obs();
    obs.obj["weight_kg"] = jfloat(0.0);  // 非正 → reject
    EXPECT_FALSE(infer(m, obs).has_value());

    obs.obj["weight_kg"] = jfloat(99.0);  // 超限 → reject
    EXPECT_FALSE(infer(m, obs).has_value());
}

TEST(InferAlignment, EntryValidationRejectsMissingMaterial) {
    Model m = mini_model();
    Json obs = valid_obs();
    obs.obj.erase("material");  // material 缺失 → safe_abstain 拒绝
    EXPECT_FALSE(infer(m, obs).has_value());
}
