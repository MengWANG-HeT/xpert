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
    const DryResult unknown = DryerRulePack::evaluate(false);
    EXPECT_EQ(unknown.temperature, DryTemperature::Low);          // 未知 → 最安全
    EXPECT_EQ(unknown.certainty, xpert::Certainty::Fallback);

    const DryResult known = DryerRulePack::evaluate(true);
    EXPECT_EQ(known.certainty, xpert::Certainty::Deterministic);
}

TEST(F2Conformance, DryerManifestIsSkeletonUnverifiedClassA) {
    const auto m = DryerRulePack::manifest();
    EXPECT_EQ(m.id, "dryer_rule");
    EXPECT_EQ(m.safety_class, xpert::SafetyClass::ClassA);
    EXPECT_EQ(m.fidelity, xpert::Fidelity::Skeleton);
    EXPECT_EQ(m.validity, xpert::ModelValidity::Unverified);
}
