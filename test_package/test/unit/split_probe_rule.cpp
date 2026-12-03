#include <gtest/gtest.h>

// G19 拆分探针（规则-only 侧）：
// 只 include 规则引擎 + core，断言「规则引擎不依赖贝叶斯引擎的任何符号」。
// 若有人误在规则引擎里 include 贝叶斯头、或引入贝叶斯类型，这里会编译失败 / 断言失败。

#include <type_traits>

#include "xpert/core/decision.hpp"
#include "xpert/core/error.hpp"
#include "xpert/core/observation.hpp"
#include "xpert/engine/rule/rule.hpp"
#include "xpert/engine/rule/thresholds.hpp"
#include "xpert/pack/pack.hpp"

namespace {

// 规则引擎必须能独立实例化（不依赖贝叶斯符号）。
struct MinimalRulePack {
    struct Vocabulary {};
    struct Derivation {};
    struct Policy {};
    struct ThresholdRoles {};
    struct Messages {};

    using Request = int;
    using Result = int;

    static xpert::Expected<int> parse(const xpert::Observation&) { return 0; }
    static int evaluate(int) { return 0; }
    static xpert::Expected<std::size_t> write_decision(int, etl::span<xpert::FieldValue>) { return 0; }
    static xpert::PackManifest manifest() { return xpert::PackManifest{}; }
};

}  // namespace

// 编译期断言：规则引擎是 header-only 模板，且 RulePack 五件套完整。
static_assert(xpert::is_rule_pack_v<MinimalRulePack>, "MinimalRulePack must satisfy the five-piece contract");

TEST(SplitProbeRuleOnly, RuleEngineCompilesWithoutBayesSymbols) {
    // 规则-only 编译探针：能实例化 RuleEngine，说明不依赖贝叶斯侧符号。
    xpert::rule::RuleEngine<MinimalRulePack> engine;
    (void)engine;

    // 阈值角色（规则侧独占）可用。
    xpert::rule::EngineeringThreshold<int> t(30);
    EXPECT_EQ(t.value(), 30);

    SUCCEED();
}

TEST(SplitProbeRuleOnly, ThresholdRoleSafetyRejectsUpdate) {
    EXPECT_EQ(xpert::rule::guard_learnable(xpert::rule::ThresholdRole::Safety), XPERT_ERR_ROLE);
}
