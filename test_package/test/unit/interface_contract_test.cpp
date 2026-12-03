/**
 * @file interface_contract_test.cpp
 * @brief Q6 关闭项：`is_expert_system_v` 在**真实域包**上被编译器逐个检查（I15）。
 *
 * `interfaces.json` 声明 `mode: split`，`interface_gate` 的 V4 只能证明「没人错误地断言」——
 * 它读不到编译器。这条缺口在台账里挂了很久，原文是「`is_expert_system_v` 只在测试里的合成
 * `FullSystem` 上被断言过，真实包从未被编译器逐个检查」。
 *
 * 下面三条断言把它关掉：
 *   - 两个规则引擎（规则包由引擎代为实现接口）**满足** trait；
 *   - 贝叶斯包本身**不满足** trait。
 *
 * 第三条是**否定**断言，它不违反 V4 —— V4 只把肯定断言当作"声称实现了 trait"，
 * 而否定断言正是记录 split 的方式；`interface_gate` 为此专门放过了带 `!` 的形式。
 *
 * 这些断言故意不写在 `bounds_test.cpp`：那里测的是定容边界，混进来会让两个门禁
 * 各自的红证明说不清。
 */

#include <gtest/gtest.h>

#include <type_traits>

#include "xpert/core/system.hpp"
#include "xpert/engine/rule/rule.hpp"
#include "xpert/examples/dryer.hpp"
#include "xpert/examples/washing_machine/rule_pack.hpp"

namespace {

using WashingEngine = xpert::rule::RuleEngine<xpert::examples::washing_machine::WashingRulePack>;
using DryerEngine = xpert::rule::RuleEngine<xpert::examples::dryer::DryerRulePack>;

} // namespace

// 规则引擎代域包满足 ExpertSystem：`decide` 返回 `Expected<Decision>`，`adapt` 是 no-op，
// `export_state`/`import_state` 无状态体，`manifest()` 转发给域包。
static_assert(xpert::is_expert_system_v<WashingEngine>,
              "RuleEngine<WashingRulePack> must satisfy ExpertSystem -- the split is per pack, not per engine");
static_assert(xpert::is_expert_system_v<DryerEngine>,
              "RuleEngine<DryerRulePack> must satisfy ExpertSystem");

// 贝叶斯包是 header-only 的 schema，经 `bayes::infer` / `bayes::update` 自由函数消费。
// 断言它为假，等于让编译器替 `interfaces.json: mode=split` 作证。
static_assert(!xpert::is_expert_system_v<xpert::examples::dryer::DryerBayesPack>,
              "DryerBayesPack is a schema consumed by free functions; if this ever becomes true, "
              "interfaces.json's mode must change in the same commit");

TEST(InterfaceContract, TheSplitIsWhatTheCompilerSees) {
    // static_assert 是编译期结论；用例存在是为了让它在测试名单里可见、并让一次失败有名字。
    EXPECT_TRUE(xpert::is_expert_system_v<WashingEngine>);
    EXPECT_TRUE(xpert::is_expert_system_v<DryerEngine>);
    EXPECT_FALSE(xpert::is_expert_system_v<xpert::examples::dryer::DryerBayesPack>);
}

TEST(InterfaceContract, AnEngineManifestIsItsPacksManifest) {
    const xpert::PackManifest from_engine = WashingEngine::manifest();
    const xpert::PackManifest from_pack = xpert::examples::washing_machine::WashingRulePack::manifest();
    EXPECT_EQ(from_engine.id, from_pack.id);
    EXPECT_EQ(from_engine.version, from_pack.version);
}
