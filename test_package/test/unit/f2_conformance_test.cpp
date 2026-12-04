#include <gtest/gtest.h>

#include "xpert/examples/dryer.hpp"
#include "xpert/pack/pack.hpp"

using namespace xpert::examples::dryer;

// F2 域包符合性（G15）：每域双引擎 + 保守回退 + manifest 完整
TEST(F2Conformance, DryerRulePackHasFivePieces) {
    static_assert(xpert::is_rule_pack_v<DryerRulePack>, "DryerRulePack must provide the five-piece");
    SUCCEED();
}

TEST(F2Conformance, DryerBayesPackHasSchema) {
    static_assert(xpert::is_bayes_pack_v<DryerBayesPack>, "DryerBayesPack must provide the schema");
    SUCCEED();
}

TEST(F2Conformance, DryerRuleConservativeFallback) {
    DryerRulePack::Input unknown_fabric;
    unknown_fabric.fabric = Fabric::Unknown;
    unknown_fabric.load = LoadSize::Medium;
    const DryResult a = DryerRulePack::evaluate(unknown_fabric);
    EXPECT_EQ(a.temperature, DryTemperature::Low);
    EXPECT_EQ(a.certainty, xpert::Certainty::Fallback);

    DryerRulePack::Input unknown_load;
    unknown_load.fabric = Fabric::Cotton;
    unknown_load.load = LoadSize::Unknown;
    const DryResult b = DryerRulePack::evaluate(unknown_load);
    EXPECT_EQ(b.temperature, DryTemperature::Low);

    DryerRulePack::Input known;
    known.fabric = Fabric::Cotton;
    known.load = LoadSize::Large;
    EXPECT_EQ(DryerRulePack::evaluate(known).certainty, xpert::Certainty::Deterministic);
}

TEST(F2Conformance, DryerRuleDecisionTableIsExhaustive) {
    EXPECT_EQ(DryerRulePack::input_case_count(), 16u);
    for (std::size_t i = 0; i < DryerRulePack::input_case_count(); ++i) {
        const auto in = DryerRulePack::input_case(i);
        const auto out = DryerRulePack::evaluate(in);
        EXPECT_FALSE(DryerRulePack::output_label(out).empty());
        if (DryerRulePack::input_is_unknown(in)) {
            EXPECT_TRUE(DryerRulePack::is_conservative(out));
        }
    }
}

TEST(F2Conformance, DryerManifestIsSkeletonUnverifiedClassA) {
    const auto m = DryerRulePack::manifest();
    EXPECT_EQ(m.id, "dryer_rule");
    EXPECT_EQ(m.safety_class, xpert::SafetyClass::ClassA);
    EXPECT_EQ(m.fidelity, xpert::Fidelity::Skeleton);
    EXPECT_EQ(m.validity, xpert::ModelValidity::Unverified);
}
