#include <gtest/gtest.h>

#include "xpert/examples/hvac_mode.hpp"
#include "xpert/examples/irrigation.hpp"
#include "xpert/examples/water_heater.hpp"

// P14 批次 2 的行为断言：三个域的「保守回退」与「安全上限」各自被一句可失败的断言钉住。
// claim-basis.json 的 test.anchor 指向这里，所以删掉断言会让 claim_gate C6 红。

TEST(F2Batch2Hvac, UnknownModeFallsBackToFanWithoutSetpoint) {
    xpert::examples::hvac_mode::HvacRulePack::Input in;
    in.mode = xpert::examples::hvac_mode::Mode::Unknown;
    in.room = xpert::examples::hvac_mode::RoomTemp::Hot;
    const auto out = xpert::examples::hvac_mode::HvacRulePack::evaluate(in);
    EXPECT_EQ(out.mode, xpert::examples::hvac_mode::Mode::Fan);
    EXPECT_FALSE(out.has_setpoint);
}

TEST(F2Batch2Hvac, CoolNeverGoesBelowTheCitedRange) {
    // 引用区间是制冷 24–26 °C；任何一条路径都不得设定更低的温度。
    using namespace xpert::examples::hvac_mode;
    for (std::size_t i = 0; i < HvacRulePack::input_case_count(); ++i) {
        const auto out = HvacRulePack::evaluate(HvacRulePack::input_case(i));
        if (out.has_setpoint && out.mode == Mode::Cool) {
            EXPECT_GE(out.setpoint_c, HvacRulePack::kCoolHot);
        }
    }
}

TEST(F2Batch2WaterHeater, UnknownFallsBackTo49) {
    xpert::examples::water_heater::WaterHeaterRulePack::Input in;
    in.use = xpert::examples::water_heater::Use::Unknown;
    in.inlet = xpert::examples::water_heater::Inlet::Cold;
    const auto out = xpert::examples::water_heater::WaterHeaterRulePack::evaluate(in);
    EXPECT_EQ(out.setpoint_c, 49);
    EXPECT_EQ(out.level, xpert::examples::water_heater::HeatLevel::ScaldSafe49);
}

TEST(F2Batch2WaterHeater, ShowerNeverExceedsTheScaldCeiling) {
    using namespace xpert::examples::water_heater;
    for (std::size_t i = 0; i < WaterHeaterRulePack::input_case_count(); ++i) {
        const auto in = WaterHeaterRulePack::input_case(i);
        const auto out = WaterHeaterRulePack::evaluate(in);
        if (in.use == Use::Shower) {
            EXPECT_LE(out.setpoint_c, WaterHeaterRulePack::kScaldSafe);
        }
    }
}

TEST(F2Batch2Irrigation, UnknownFallsBackToSkip) {
    xpert::examples::irrigation::IrrigationRulePack::Input in;
    in.soil = xpert::examples::irrigation::Soil::Dry;
    in.weather = xpert::examples::irrigation::Weather::Unknown;
    const auto out = xpert::examples::irrigation::IrrigationRulePack::evaluate(in);
    EXPECT_EQ(out.plan, xpert::examples::irrigation::Plan::Skip);
    EXPECT_EQ(out.minutes, 0);
}

TEST(F2Batch2Irrigation, NeverWatersWhenWaterIsNotNeeded) {
    using namespace xpert::examples::irrigation;
    for (std::size_t i = 0; i < IrrigationRulePack::input_case_count(); ++i) {
        const auto in = IrrigationRulePack::input_case(i);
        const auto out = IrrigationRulePack::evaluate(in);
        if (in.weather == Weather::Rain || in.soil == Soil::Wet || in.soil == Soil::Adequate) {
            EXPECT_EQ(out.plan, Plan::Skip);
            EXPECT_EQ(out.minutes, 0);
        }
    }
}

TEST(F2Batch2Bayes, EveryUniformPriorFallsBackToItsFirstCategory) {
    // F2 域没有训练数据：空 cell → m0_alpha（也均匀）→ argmax 取索引 0。
    // 三个域都把「最保守」排在索引 0，所以这条断言就是 DoD 4 在贝叶斯侧的证明。
    EXPECT_EQ(xpert::examples::hvac_mode::HvacBayesPack::make_uniform_model()
                  .attributes.at("mode")
                  .support.at("conservative_index")
                  .get_int(),
              0);
    EXPECT_EQ(xpert::examples::water_heater::WaterHeaterBayesPack::make_uniform_model()
                  .attributes.at("heat_level")
                  .support.at("conservative_index")
                  .get_int(),
              0);
    EXPECT_EQ(xpert::examples::irrigation::IrrigationBayesPack::make_uniform_model()
                  .attributes.at("plan")
                  .support.at("conservative_index")
                  .get_int(),
              0);
}
