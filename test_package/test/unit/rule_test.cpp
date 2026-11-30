#include <gtest/gtest.h>

#include "xpert/engine/rule/thresholds.hpp"
#include "xpert/examples/washing_machine/rule_pack.hpp"

using namespace xpert::examples::washing_machine;
using xpert::rule::ExternalThreshold;
using xpert::rule::guard_learnable;
using xpert::rule::ThresholdRole;

namespace {

WashRequest simple_request(MaterialMask mat = kCotton, SoilLevel soil = SoilLevel::Light,
                           float weight = 1000.0f, GarmentCategory cat = GarmentCategory::Top,
                           ConstructionMask con = kOrdinary, BulkOrFill bulk = BulkOrFill::None,
                           SpecialFinishMask fin = 0, StainTypeMask stain = kNoVisibleStain) {
    WashRequest r;
    r.item_count = 1;
    r.items[0].materials = mat;
    r.items[0].category = cat;
    r.items[0].dry_weight_g = weight;
    r.items[0].soil_level = soil;
    r.items[0].lint_giver = TriState::No;
    r.items[0].lint_taker = TriState::No;
    r.items[0].constructions = con;
    r.items[0].bulk_or_fill = bulk;
    r.items[0].special_finish = fin;
    r.items[0].stain_type = stain;
    r.color_strategy = ColorStrategy::Mixed;
    return r;
}

}  // namespace

// --- 阈值角色（D-09：Safety 永不学习） ---

TEST(ThresholdRole, SafetyAndEngineeringRejectUpdate) {
    EXPECT_EQ(guard_learnable(ThresholdRole::Safety), XPERT_ERR_ROLE);
    EXPECT_EQ(guard_learnable(ThresholdRole::Engineering), XPERT_ERR_ROLE);
    EXPECT_EQ(guard_learnable(ThresholdRole::Preference), XPERT_OK);
}

TEST(ExternalThreshold, ResetReturnsToFallback) {
    ExternalThreshold<int> t(30);
    EXPECT_EQ(t.expected(), 30);
    EXPECT_EQ(t.fallback(), 30);
    t.update(70);
    EXPECT_EQ(t.expected(), 70);
    t.reset();
    EXPECT_EQ(t.expected(), 30);
}

// --- 输出状态 ---

TEST(WashingRule, EmptyLoadRetries) {
    WashRequest r;
    r.item_count = 0;
    const auto out = WashingRulePack::evaluate(r);
    EXPECT_EQ(out.status, Status::RetryInput);
    EXPECT_EQ(out.retry_prompt, messages::kRetryEmpty);
}

TEST(WashingRule, Over9000gReloads) {
    const auto out = WashingRulePack::evaluate(simple_request(kCotton, SoilLevel::Light, 9001.0f));
    EXPECT_EQ(out.status, Status::ReloadReweigh);
    EXPECT_FALSE(out.reload_prompt.empty());
}

// --- 程序中文名（parity 只验数值，这里验消息字面量） ---

TEST(WashingRule, ProgramNames) {
    EXPECT_EQ(WashingRulePack::evaluate(simple_request(kCotton, SoilLevel::Light)).program_name,
              messages::kProgramDaily);
    EXPECT_EQ(WashingRulePack::evaluate(simple_request(kCotton, SoilLevel::Heavy)).program_name,
              messages::kProgramHeavy);
    EXPECT_EQ(WashingRulePack::evaluate(simple_request(kWool)).program_name,
              messages::kProgramWool);

    WashRequest denim = simple_request(kCotton, SoilLevel::Light, 1000.0f, GarmentCategory::Denim);
    denim.color_strategy = ColorStrategy::Separate;
    denim.has_color_group = true;
    denim.color_group = ColorGroup::Dark;
    EXPECT_EQ(WashingRulePack::evaluate(denim).program_name, messages::kProgramDenim);

    EXPECT_EQ(WashingRulePack::evaluate(simple_request(kCotton, SoilLevel::Light, 1000.0f,
                                                       GarmentCategory::Top, kLace)).program_name,
              messages::kProgramGentle);
    EXPECT_EQ(WashingRulePack::evaluate(simple_request(kNaturalLeather)).program_name,
              messages::kProgramProtect);
}
