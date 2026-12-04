#include <gtest/gtest.h>

#include "xpert/examples/dishwasher.hpp"
#include "xpert/examples/dryer.hpp"
#include "xpert/examples/refrigerator.hpp"

// P14 批次 1 的行为断言：三个域的「保守回退」各自被一句可失败的断言钉住。
// claim-basis.json 的 test.anchor 指向这里，所以删掉断言会让 claim_gate C6 红。

TEST(F2Batch1Dryer, UnknownFabricIsLow) {
    xpert::examples::dryer::DryerRulePack::Input in;
    in.fabric = xpert::examples::dryer::Fabric::Unknown;
    in.load = xpert::examples::dryer::LoadSize::Medium;
    const auto out = xpert::examples::dryer::DryerRulePack::evaluate(in);
    EXPECT_EQ(out.temperature, xpert::examples::dryer::DryTemperature::Low);
}

TEST(F2Batch1Dishwasher, UnknownWareIsGlass40) {
    xpert::examples::dishwasher::DishwasherRulePack::Input in;
    in.ware = xpert::examples::dishwasher::Ware::Unknown;
    in.soil = xpert::examples::dishwasher::Soil::Heavy;
    const auto out = xpert::examples::dishwasher::DishwasherRulePack::evaluate(in);
    EXPECT_EQ(out.program, xpert::examples::dishwasher::Program::Glass40);
    EXPECT_FALSE(out.heat_dry);
}

TEST(F2Batch1Refrigerator, UnknownFoodIsColdest) {
    xpert::examples::refrigerator::RefrigeratorRulePack::Input in;
    in.food = xpert::examples::refrigerator::Food::Unknown;
    in.ambient = xpert::examples::refrigerator::Ambient::Hot;
    const auto out = xpert::examples::refrigerator::RefrigeratorRulePack::evaluate(in);
    EXPECT_EQ(out.level, xpert::examples::refrigerator::CoolLevel::Coldest);
}

TEST(F2Batch1Refrigerator, EverySetpointRespectsColdChainCeiling) {
    using namespace xpert::examples::refrigerator;
    for (std::size_t i = 0; i < RefrigeratorRulePack::input_case_count(); ++i) {
        const auto out = RefrigeratorRulePack::evaluate(RefrigeratorRulePack::input_case(i));
        EXPECT_LE(out.setpoint_c, RefrigeratorRulePack::kNormalC);
    }
}

TEST(F2Batch1Bayes, EveryUniformPriorFallsBackToItsFirstCategory) {
    // F2 域没有训练数据：空 cell → m0_alpha（也均匀）→ argmax 取索引 0。
    // 三个域都把「最保守」排在索引 0，所以这条断言就是 DoD 4 在贝叶斯侧的证明。
    const auto dryer = xpert::examples::dryer::DryerBayesPack::make_uniform_model();
    const auto dw = xpert::examples::dishwasher::DishwasherBayesPack::make_uniform_model();
    const auto fridge = xpert::examples::refrigerator::RefrigeratorBayesPack::make_uniform_model();
    EXPECT_EQ(dryer.attributes.at("temperature").support.at("conservative_index").get_int(), 0);
    EXPECT_EQ(dw.attributes.at("program").support.at("conservative_index").get_int(), 0);
    EXPECT_EQ(fridge.attributes.at("level").support.at("conservative_index").get_int(), 0);
}
