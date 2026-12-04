#include <gtest/gtest.h>

#include <set>

#include "xpert/examples/ev_charging.hpp"
#include "xpert/examples/maintenance.hpp"
#include "xpert/examples/triage.hpp"

// P14 批次 3 的行为断言。三个域各自的「保守」含义不同，所以每条断言都必须能独立失败：
// EV 的保守是"最温和的充"、维护的保守是"立即派人"、分诊的保守是"立即升级"。

TEST(F2Batch3Ev, UnknownFallsBackToTrickle) {
    using namespace xpert::examples::ev_charging;
    EvChargingRulePack::Input in;
    in.soc = Soc::Low;
    in.window = Window::Unknown;
    const auto out = EvChargingRulePack::evaluate(in);
    EXPECT_EQ(out.plan, Plan::Trickle);
    EXPECT_EQ(out.certainty, xpert::Certainty::Fallback);
}

TEST(F2Batch3Ev, NeverFastChargesAboveTheDailyBand) {
    using namespace xpert::examples::ev_charging;
    for (std::size_t i = 0; i < EvChargingRulePack::input_case_count(); ++i) {
        const auto in = EvChargingRulePack::input_case(i);
        const auto out = EvChargingRulePack::evaluate(in);
        if (in.soc == Soc::High) {
            EXPECT_NE(out.plan, Plan::Fast);
        }
        if (out.plan == Plan::Defer) {
            EXPECT_EQ(out.certainty, xpert::Certainty::Deterministic);
        }
        EXPECT_LE(out.target_soc, EvChargingRulePack::kDailyCeiling);
    }
}

TEST(F2Batch3Maintenance, UnknownFallsBackToImmediate) {
    using namespace xpert::examples::maintenance;
    MaintenanceRulePack::Input in;
    in.condition = Condition::Nominal;
    in.criticality = Criticality::Unknown;
    const auto out = MaintenanceRulePack::evaluate(in);
    EXPECT_EQ(out.action, Action::Immediate);
    EXPECT_EQ(out.certainty, xpert::Certainty::Fallback);
}

TEST(F2Batch3Maintenance, SameConditionDifferentConsequence) {
    // RCM 的核心主张：同一状态、不同后果 -> 不同动作。关键设备的动作不得弱于非关键设备。
    using namespace xpert::examples::maintenance;
    auto rank = [](Action a) {
        switch (a) {
        case Action::Immediate:
            return 2;
        case Action::Scheduled:
            return 1;
        default:
            return 0;
        }
    };
    for (std::size_t i = 0; i < MaintenanceRulePack::input_case_count(); ++i) {
        const auto in = MaintenanceRulePack::input_case(i);
        if (in.condition == Condition::Unknown) {
            continue;
        }
        MaintenanceRulePack::Input essential = in;
        essential.criticality = Criticality::LineStopping;
        MaintenanceRulePack::Input optional = in;
        optional.criticality = Criticality::NonEssential;
        EXPECT_GE(rank(MaintenanceRulePack::evaluate(essential).action),
                  rank(MaintenanceRulePack::evaluate(optional).action));
    }
}

TEST(F2Batch3Triage, UnknownFallsBackToImmediate) {
    using namespace xpert::examples::triage;
    TriageRulePack::Input in;
    in.impact = Impact::Single;
    in.blocking = Blocking::Unknown;
    const auto out = TriageRulePack::evaluate(in);
    EXPECT_EQ(out.priority, Priority::Immediate);
    EXPECT_EQ(out.certainty, xpert::Certainty::Fallback);
}

TEST(F2Batch3Triage, BlockedWorkOutranksDegradedWork) {
    using namespace xpert::examples::triage;
    auto rank = [](Priority p) {
        switch (p) {
        case Priority::Immediate:
            return 3;
        case Priority::High:
            return 2;
        case Priority::Normal:
            return 1;
        default:
            return 0;
        }
    };
    for (std::size_t i = 0; i < TriageRulePack::input_case_count(); ++i) {
        const auto in = TriageRulePack::input_case(i);
        if (in.blocking == Blocking::Unknown) {
            continue;
        }
        TriageRulePack::Input blocked = in;
        blocked.blocking = Blocking::Blocked;
        TriageRulePack::Input degraded = in;
        degraded.blocking = Blocking::Degraded;
        EXPECT_GE(rank(TriageRulePack::evaluate(blocked).priority), rank(TriageRulePack::evaluate(degraded).priority));
    }
}

TEST(F2Batch3Triage, FallbackIsTheStrongestPriority) {
    // 这个域是本库里唯一「保守 = 最高优先级」的：漏判全局中断的代价远高于多叫醒一个人。
    // 所以断言不是"回退等于最小值"，而是"回退就是最高档，且最低档确实存在于词表里"——
    // 否则一个只有 Immediate 一个取值的包也能骗过一条更弱的断言。
    using namespace xpert::examples::triage;
    TriageRulePack::Input unknown;
    EXPECT_EQ(TriageRulePack::evaluate(unknown).priority, Priority::Immediate);

    TriageRulePack::Input mildest;
    mildest.impact = Impact::Single;
    mildest.blocking = Blocking::Cosmetic;
    EXPECT_EQ(TriageRulePack::evaluate(mildest).priority, Priority::Deferred);

    std::set<int> seen;
    for (std::size_t i = 0; i < TriageRulePack::input_case_count(); ++i) {
        seen.insert(static_cast<int>(TriageRulePack::evaluate(TriageRulePack::input_case(i)).priority));
    }
    EXPECT_EQ(seen.size(), TriageRulePack::output_labels().size());
}

TEST(F2Batch3, EveryUniformPriorFallsBackToItsFirstCategory) {
    EXPECT_EQ(xpert::examples::ev_charging::EvChargingBayesPack::make_uniform_model()
                  .attributes.at("plan")
                  .support.at("conservative_index")
                  .get_int(),
              0);
    EXPECT_EQ(xpert::examples::maintenance::MaintenanceBayesPack::make_uniform_model()
                  .attributes.at("action")
                  .support.at("conservative_index")
                  .get_int(),
              0);
    EXPECT_EQ(xpert::examples::triage::TriageBayesPack::make_uniform_model()
                  .attributes.at("priority")
                  .support.at("conservative_index")
                  .get_int(),
              0);
}
