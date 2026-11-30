#include <gtest/gtest.h>

#include <cstdint>

#include "xpert/engine/bayes/infer.hpp"
#include "xpert/examples/washing_machine/rule_pack.hpp"

using namespace xpert::examples::washing_machine;

namespace {

WashRequest make_request(MaterialMask mat = kCotton, SoilLevel soil = SoilLevel::Light) {
    WashRequest req;
    req.item_count = 1;
    req.items[0].materials = mat;
    req.items[0].category = GarmentCategory::Top;
    req.items[0].dry_weight_g = 1000.0f;
    req.items[0].soil_level = soil;
    req.items[0].lint_giver = TriState::No;
    req.items[0].lint_taker = TriState::No;
    req.items[0].constructions = kOrdinary;
    req.items[0].bulk_or_fill = BulkOrFill::None;
    req.items[0].special_finish = 0;
    req.items[0].stain_type = kNoVisibleStain;
    req.color_strategy = ColorStrategy::Mixed;
    return req;
}

}  // namespace

// 压力/稳定性：规则引擎同输入反复评估，输出必须逐位一致（纯函数不变式，§5.8 不变式 4）。
TEST(EngineStress, RuleEngineIsDeterministicOverManyCalls) {
    const WashRequest req = make_request(kCotton, SoilLevel::Heavy);
    const WashResult expected = WashingRulePack::evaluate(req);

    for (int i = 0; i < 10000; ++i) {
        const WashResult r = WashingRulePack::evaluate(req);
        ASSERT_EQ(r.status, expected.status);
        ASSERT_EQ(r.program, expected.program);
        ASSERT_EQ(r.spin_rpm, expected.spin_rpm);
        ASSERT_EQ(r.wash_duration_min, expected.wash_duration_min);
        ASSERT_EQ(r.temperature_c, expected.temperature_c);
    }
}

// 压力/稳定性：贝叶斯 argmax 在大量均匀分布上稳定返回最小索引（tie-break 契约 A1）。
TEST(EngineStress, BayesArgmaxIsStableOnUniform) {
    xpert::bayes::Array alpha;
    alpha.dtype = "float32";
    alpha.shape = {4};
    alpha.f32 = {1.0f, 1.0f, 1.0f, 1.0f};

    xpert::bayes::Attribute attr;
    attr.arrays["alpha"] = alpha;

    for (int i = 0; i < 10000; ++i) {
        auto dist = xpert::bayes::cell_dist(attr, 0);
        ASSERT_TRUE(dist.has_value());
        ASSERT_EQ(xpert::bayes::argmax_index(dist.value()), 0);
    }
}
