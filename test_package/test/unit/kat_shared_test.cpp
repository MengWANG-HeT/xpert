#include <gtest/gtest.h>

// 相对路径是刻意的：`test_package/CMakeLists.txt` 只把 resources 目录做成
// RESOURCES_PATH 宏（一个字符串），不是 include 目录，而它是模板文件、不归本项目改。
// 引号包含会先在被包含文件自己的目录里找，所以下一行的 `"rule_kat_cases.h"`
// 自然解析到同一目录——两侧读的仍然是同一份文件，不是拷贝。
#include "../../resources/kat/rule_kat/rule_kat_check.hpp"

// 板级与 PC 的逐一对比，以「同一份代码 + 同一份常量」的形式成立。
//
// 这个测试包含的文件，与 QEMU 和 Renode 的裸机 driver 包含的**完全一样**：
// `rule_kat_check.hpp` 里那个 `check_cases()`，以及它读的 `kRuleKatCases[]`。
// 于是宿主编译一次、目标编译一次，两侧跑的是同一个循环、同一批输入、同一批期望值。
// 「board == PC」不需要另做转录比对——它是这条包含关系的推论。
//
// 为什么这条推论成立，取决于两个前提，两者都由 kat_gate.py 在 CI 里复核：
//   K1 每条向量的输入真的出现在 `parity_cases.sample.csv` 里；
//   K2 每条向量的期望值等于那一行的输出列（不是另算的一套数字）。
// 少了 K1，板级就在测 PC 从未走过的分支（旧 12 条里有 6 条是这种情况：两个保护洗档、
// 牛仔、以及全部三种非推荐状态）。少了 K2，两侧各自与不同的数字一致，相等无从谈起。

TEST(KatShared, TheHostRunsTheSameVectorsAsTheTarget) {
    // 数量断言不是装饰：如果 KAT 被换成空表，check_cases() 会立刻返回 0——
    // 一个空循环永远正确。这里要求表里真的有 256 条，否则整个文件是空转。
    EXPECT_EQ(kRuleKatCount, 256u);
}

TEST(KatShared, TheHostMatchesEveryFrozenVector) {
    const std::uint32_t failed = check_cases();
    // 返回值语义与目标完全相同：0 = 全对；否则 i+1 = 第 i 条不符。
    EXPECT_EQ(failed, 0u) << "first differing vector index (1-based): " << failed;
}

TEST(KatShared, TheVectorsCoverEveryProgramAndStatusCode) {
    // 目标侧若只覆盖一半分支也会全绿，所以覆盖范围本身要断言。
    bool program_seen[9] = {false};
    bool status_seen[4] = {false};
    for (std::uint32_t i = 0; i < kRuleKatCount; ++i) {
        const RuleKatCase& c = kRuleKatCases[i];
        ASSERT_LT(c.program, 9u) << "vector " << i;
        ASSERT_LT(c.status, 4u) << "vector " << i;
        program_seen[c.program] = true;
        status_seen[c.status] = true;
    }
    for (int p = 0; p <= 8; ++p) {
        EXPECT_TRUE(program_seen[p]) << "program id " << p << " is never exercised on target";
    }
    for (int s = 0; s < 4; ++s) {
        EXPECT_TRUE(status_seen[s]) << "status " << s << " is never exercised on target";
    }
}

TEST(KatShared, LongStabilityIsNotVacuous) {
    // 目标侧跑 kLongStabilityRounds 轮以捕捉跨调用的状态泄漏。宿主这里把同样的轮数
    // 走一遍，证明它确实是一个会失败的检查：规则引擎是纯函数，所以每轮都必须返回 0，
    // 而轮数大于 0 才是「跑了」。
    ASSERT_GT(kLongStabilityRounds, 1u);
    for (std::uint32_t round = 0; round < kLongStabilityRounds; ++round) {
        ASSERT_EQ(check_cases(), 0u) << "round " << round;
    }
}
