#include <gtest/gtest.h>

// G19 拆分探针（贝叶斯-only 侧）：
// 只 include 贝叶斯引擎 + core，断言「贝叶斯引擎不依赖规则引擎的任何符号」。
// 若有人误在贝叶斯引擎里 include 规则头、或引入规则类型，这里会编译失败 / 断言失败。

#include <type_traits>

#include "xpert/core/error.hpp"
#include "xpert/engine/bayes/infer.hpp"
#include "xpert/engine/bayes/json.hpp"
#include "xpert/engine/bayes/model.hpp"
#include "xpert/engine/bayes/prior.hpp"
#include "xpert/engine/bayes/update.hpp"

namespace {

// 贝叶斯引擎必须能独立工作（不依赖规则侧符号）。
using xpert::bayes::Array;
using xpert::bayes::Attribute;
using xpert::bayes::Model;

Attribute make_uniform_attr(std::int64_t k) {
    Attribute a;
    a.target_attribute = "probe";
    a.model_kind = "global_categorical";
    a.support.kind = xpert::bayes::Json::Kind::Object;
    xpert::bayes::Json cats;
    cats.kind = xpert::bayes::Json::Kind::Array;
    for (std::int64_t i = 0; i < k; ++i) {
        xpert::bayes::Json c;
        c.kind = xpert::bayes::Json::Kind::Int;
        c.as_int = i;
        cats.arr.push_back(c);
    }
    a.support.obj["categories"] = cats;

    Array alpha;
    alpha.dtype = "float32";
    alpha.shape = {k};
    alpha.f32.assign(static_cast<std::size_t>(k), 1.0f);
    a.arrays["alpha"] = alpha;
    return a;
}

} // namespace

TEST(SplitProbeBayesOnly, BayesEngineCompilesWithoutRuleSymbols) {
    Model m;
    m.topology_order.push_back("probe");
    m.attributes["probe"] = make_uniform_attr(3);

    // 入口校验（validate_request）需要 shared.vocabularies.material + shared.condition_binning.weight_kg
    m.shared.kind = xpert::bayes::Json::Kind::Object;
    m.shared.obj["vocabularies"].kind = xpert::bayes::Json::Kind::Object;
    m.shared.obj["vocabularies"].obj["material"].kind = xpert::bayes::Json::Kind::Array;
    xpert::bayes::Json mat;
    mat.kind = xpert::bayes::Json::Kind::Str;
    mat.as_str = "棉";
    m.shared.obj["vocabularies"].obj["material"].arr.push_back(mat);
    m.shared.obj["condition_binning"].kind = xpert::bayes::Json::Kind::Object;
    m.shared.obj["condition_binning"].obj["weight_kg"].kind = xpert::bayes::Json::Kind::Array;
    xpert::bayes::Json w0;
    w0.kind = xpert::bayes::Json::Kind::Float;
    w0.as_float = 0.0;
    xpert::bayes::Json w1;
    w1.kind = xpert::bayes::Json::Kind::Float;
    w1.as_float = 100.0;
    m.shared.obj["condition_binning"].obj["weight_kg"].arr.push_back(w0);
    m.shared.obj["condition_binning"].obj["weight_kg"].arr.push_back(w1);

    xpert::bayes::Json wmid;
    wmid.kind = xpert::bayes::Json::Kind::Float;
    wmid.as_float = 2.0;

    xpert::bayes::InferenceRequest req;
    req.kind = xpert::bayes::Json::Kind::Object;
    req.obj["weight_kg"] = wmid; // 2.0（合法重量）
    req.obj["material"].kind = xpert::bayes::Json::Kind::Object;
    req.obj["material"].obj["value"] = mat;
    req.obj["material"].obj["available"].kind = xpert::bayes::Json::Kind::Int;
    req.obj["material"].obj["available"].as_int = 1;

    auto rec = xpert::bayes::infer(m, req);
    ASSERT_TRUE(rec.has_value());
    // 均匀先验 → argmax 取最小索引（tie-break 契约 A1）
    EXPECT_EQ(rec.value().values.at("probe").get_int(), 0);

    SUCCEED();
}

TEST(SplitProbeBayesOnly, JsonRoundTripIsSelfContained) {
    const std::string text = R"({"a":[1,2,3],"b":"x","c":1.5})";
    auto parsed = xpert::bayes::parse_json(text);
    ASSERT_TRUE(parsed.has_value());
    EXPECT_EQ(xpert::bayes::serialize_json(parsed.value()), R"({"a":[1,2,3],"b":"x","c":1.500000})");
}
