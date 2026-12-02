#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "xpert/pack/conformance.hpp"
#include "xpert/pack/domain_list.hpp"

// F2 域包符合性套件（G15）：遍历域清单，逐域跑 conformance 检测。
//
// 框架层先行：域未提供扩展契约（input_case_count / make_uniform_model 等）时，
// 检测自动降级为基础契约（五件套/七件套 + manifest）；数据层补全后自动升级为
// 完整 7 条 DoD。这样框架与数据解耦，9 个域互不干扰。

namespace {

std::string join(const std::vector<std::string>& failures) {
    std::string out;
    for (const std::string& f : failures) {
        out += "    - " + f + "\n";
    }
    return out;
}

} // namespace

TEST(Conformance, EveryRulePackConforms) {
    xpert::for_each_type(xpert::RulePackList{}, [](auto* tag) {
        using Pack = std::remove_pointer_t<decltype(tag)>;
        const xpert::ConformanceReport r = xpert::check_rule_pack<Pack>();
        EXPECT_TRUE(r.ok()) << "rule pack '" << r.pack << "' conforms:\n" << join(r.failures);
    });
}

TEST(Conformance, EveryBayesPackConforms) {
    xpert::for_each_type(xpert::BayesPackList{}, [](auto* tag) {
        using Pack = std::remove_pointer_t<decltype(tag)>;
        const xpert::ConformanceReport r = xpert::check_bayes_pack<Pack>();
        EXPECT_TRUE(r.ok()) << "bayes pack '" << r.pack << "' conforms:\n" << join(r.failures);
    });
}

TEST(Conformance, DomainListIsRegistered) {
    // 域清单非空：至少含 F1 旗舰 + F2 烘干机（防止清单被误清空）。
    EXPECT_GE(xpert::RulePackList::size, 2u);
    EXPECT_GE(xpert::BayesPackList::size, 1u);
}
