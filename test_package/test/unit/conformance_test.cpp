#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <type_traits>
#include <vector>

#include "xpert/pack/conformance.hpp"
#include "xpert/pack/domain_list.hpp"

// F2 域包符合性套件（G15）：遍历域清单，逐域跑 conformance 检测。
//
// 这里同时放两类用例，缺一不可：
//   1. 正向：清单里的每个包都通过（ok()）。
//   2. 负向 fixture：每条检查都必须能被**证明会红**。一个不能演示失败的检查
//      等于没有检查（模板契约 3.3），而 A1/A2/B1 正是本仓「绿而不真」的历史形状。
//
// 另有一张显式的「还不完整的包」清单：P14 每推进一批少一行，清空即 9/9。
// 「还没做」因此是被点名的，而不是静默消失的。

namespace {

std::string join(const std::vector<std::string>& lines) {
    std::string out;
    for (const std::string& l : lines) {
        out += "    - " + l + "\n";
    }
    return out;
}

bool has_failure(const xpert::ConformanceReport& r, const std::string& needle) {
    return std::any_of(r.failures.begin(), r.failures.end(),
                       [&needle](const std::string& f) { return f.find(needle) != std::string::npos; });
}

} // namespace

// ---------------------------------------------------------------------------
// 正向：清单里的每个包都必须通过
// ---------------------------------------------------------------------------

TEST(Conformance, EveryRulePackConforms) {
    xpert::for_each_type(xpert::RulePackList{}, [](auto* tag) {
        using Pack = std::remove_pointer_t<decltype(tag)>;
        const xpert::ConformanceReport r = xpert::check_rule_pack<Pack>();
        EXPECT_TRUE(r.ok()) << "pack '" << r.pack << "'\n" << join(r.failures);
    });
}

TEST(Conformance, EveryBayesPackConforms) {
    xpert::for_each_type(xpert::BayesPackList{}, [](auto* tag) {
        using Pack = std::remove_pointer_t<decltype(tag)>;
        const xpert::ConformanceReport r = xpert::check_bayes_pack<Pack>();
        EXPECT_TRUE(r.ok()) << "pack '" << r.pack << "'\n" << join(r.failures);
    });
}

TEST(Conformance, DomainListIsRegistered) {
    // 域清单非空：至少含 F1 旗舰 + F2 烘干机（防止清单被误清空）。
    EXPECT_GE(xpert::RulePackList::size, 2u);
    EXPECT_GE(xpert::BayesPackList::size, 1u);
}

// ---------------------------------------------------------------------------
// 进度账：还不完整的包，按 id 点名
// ---------------------------------------------------------------------------

TEST(Conformance, IncompletePacksAreNamedNotSilent) {
    // P14 收尾时这张表必须为空。每推进一批就删掉对应的行；
    // 任何包悄悄退化为「契约缺失」都会改变这个集合，测试随即红。
    // P14 收尾时这张表必须为空，而现在它已经空了：两个已交付域都实现了完整契约。
    // 新增域要在同一批里补齐契约，否则这行测试立刻红——这正是它存在的意义。
    const std::vector<std::string> kExpectedIncomplete = {};

    std::vector<std::string> actual;
    xpert::for_each_type(xpert::RulePackList{}, [&actual](auto* tag) {
        using Pack = std::remove_pointer_t<decltype(tag)>;
        const xpert::ConformanceReport r = xpert::check_rule_pack<Pack>();
        if (!r.skipped.empty()) {
            actual.push_back(r.pack);
        }
    });
    xpert::for_each_type(xpert::BayesPackList{}, [&actual](auto* tag) {
        using Pack = std::remove_pointer_t<decltype(tag)>;
        const xpert::ConformanceReport r = xpert::check_bayes_pack<Pack>();
        if (!r.skipped.empty()) {
            actual.push_back(r.pack);
        }
    });
    std::sort(actual.begin(), actual.end());
    std::vector<std::string> expected = kExpectedIncomplete;
    std::sort(expected.begin(), expected.end());

    EXPECT_EQ(actual, expected) << "incomplete pack set changed; if a domain gained its contracts, remove its "
                                   "line from kExpectedIncomplete";
}

// ---------------------------------------------------------------------------
// 负向 fixture：每条检查都必须能被证明会红
// ---------------------------------------------------------------------------

namespace {

using xpert::Name;
using xpert::PackManifest;

PackManifest stub_manifest(const char* id) {
    PackManifest m;
    m.id = id;
    m.version = "0.0.0";
    m.safety_class = xpert::SafetyClass::ClassA;
    m.fidelity = xpert::Fidelity::Skeleton;
    m.validity = xpert::ModelValidity::Unverified;
    return m;
}

// 一个最小的 F2 规则包骨架：五件套 + manifest，但**没有**决策表契约。
// 「缺契约」fixture 必须真的缺，所以契约放在派生类里。
struct MinimalRule {
    struct Vocabulary {};
    struct Derivation {};
    struct Policy {};
    struct ThresholdRoles {};
    struct Messages {};

    static PackManifest manifest() {
        static constexpr xpert::ClaimDecl claims[] = {{"c", "test_package/test/unit/conformance_test.cpp", "f"}};
        static constexpr xpert::SourceRef sources[] = {{"s", "model_knowledge", "t", "", "", "", "", "low"}};
        PackManifest m = stub_manifest("minimal_rule");
        m.claims = etl::span<const xpert::ClaimDecl>(claims);
        m.sources = etl::span<const xpert::SourceRef>(sources);
        return m;
    }
};

// 一个最小但"完整"的 F2 规则包：两维 × 两维 = 4 例，两个已命名输出。
struct GoodRule : MinimalRule {
    struct Input {
        bool unknown = false;
        int level = 0;
    };
    struct Output {
        bool conservative = false;
    };

    static PackManifest manifest() {
        PackManifest m = MinimalRule::manifest();
        m.id = "good_rule";
        return m;
    }

    static std::size_t input_case_count() { return 4; }
    static Input input_case(std::size_t i) {
        Input in;
        in.unknown = (i % 2) != 0;
        in.level = static_cast<int>(i / 2);
        return in;
    }
    static etl::span<const std::size_t> input_dim_sizes() {
        static const std::size_t dims[] = {2, 2};
        return etl::span<const std::size_t>(dims);
    }
    static etl::span<const Name> output_labels() {
        static constexpr Name labels[] = {"low", "high"};
        return etl::span<const Name>(labels);
    }
    static Name output_label(const Output& o) { return o.conservative ? Name("low") : Name("high"); }
    static bool input_is_unknown(const Input& in) { return in.unknown; }
    static bool is_conservative(const Output& o) { return o.conservative; }
    static Output evaluate(const Input& in) {
        Output o;
        o.conservative = in.unknown || in.level == 0;
        return o;
    }
};

// A1：申报 4 例，但维度只解释 2 例 —— 决策表没穷尽。
struct UndercountedRule : GoodRule {
    static PackManifest manifest() {
        PackManifest m = GoodRule::manifest();
        m.id = "undercounted_rule";
        return m;
    }
    static std::size_t input_case_count() { return 2; }
};

// A1：维度乘积超过上限。
struct OversizedRule : GoodRule {
    static PackManifest manifest() {
        PackManifest m = GoodRule::manifest();
        m.id = "oversized_rule";
        return m;
    }
    static std::size_t input_case_count() { return 40000; }
    static etl::span<const std::size_t> input_dim_sizes() {
        static const std::size_t dims[] = {200, 200};
        return etl::span<const std::size_t>(dims);
    }
};

// B1：声明了一个谁都产不出的标签。
struct UnreachableLabelRule : GoodRule {
    static PackManifest manifest() {
        PackManifest m = GoodRule::manifest();
        m.id = "unreachable_label_rule";
        return m;
    }
    static etl::span<const Name> output_labels() {
        static constexpr Name labels[] = {"low", "high", "never"};
        return etl::span<const Name>(labels);
    }
};

// B1：产出了一个没名字的标签。
struct UnnamedLabelRule : GoodRule {
    static PackManifest manifest() {
        PackManifest m = GoodRule::manifest();
        m.id = "unnamed_label_rule";
        return m;
    }
    static Name output_label(const Output& o) { return o.conservative ? Name("low") : Name("undeclared"); }
};

// B4：来源数超过 §7.6 的 8 条上限。
struct TooManySourcesRule : GoodRule {
    static PackManifest manifest() {
        static constexpr xpert::SourceRef sources[] = {
            {"s1", "model_knowledge", "t", "", "", "", "", "low"},
            {"s2", "model_knowledge", "t", "", "", "", "", "low"},
            {"s3", "model_knowledge", "t", "", "", "", "", "low"},
            {"s4", "model_knowledge", "t", "", "", "", "", "low"},
            {"s5", "model_knowledge", "t", "", "", "", "", "low"},
            {"s6", "model_knowledge", "t", "", "", "", "", "low"},
            {"s7", "model_knowledge", "t", "", "", "", "", "low"},
            {"s8", "model_knowledge", "t", "", "", "", "", "low"},
            {"s9", "model_knowledge", "t", "", "", "", "", "low"},
        };
        PackManifest m = GoodRule::manifest();
        m.id = "too_many_sources_rule";
        m.sources = etl::span<const xpert::SourceRef>(sources);
        return m;
    }
};

// 缺契约：必须记 skipped，而不是静默通过。
struct NoContractsRule : MinimalRule {
    static PackManifest manifest() {
        PackManifest m = MinimalRule::manifest();
        m.id = "no_contracts_rule";
        return m;
    }
};

// 一个最小但"完整"的 F2 贝叶斯包：单属性、三分类、conservative_index 显式。
struct GoodBayes {
    struct Attributes {};
    struct ConditionSchema {};
    struct Support {};
    struct Gate {};
    struct Constraints {};
    struct TopologyOrder {};
    struct Shared {};

    static PackManifest manifest() {
        static constexpr xpert::ClaimDecl claims[] = {{"c", "test_package/test/unit/conformance_test.cpp", "f"}};
        static constexpr xpert::SourceRef sources[] = {{"s", "model_knowledge", "t", "", "", "", "", "low"}};
        PackManifest m = stub_manifest("good_bayes");
        m.claims = etl::span<const xpert::ClaimDecl>(claims);
        m.sources = etl::span<const xpert::SourceRef>(sources);
        return m;
    }

    static xpert::bayes::Model make_uniform_model_at(std::int64_t conservative_index) {
        using xpert::bayes::Array;
        using xpert::bayes::Attribute;
        using xpert::bayes::Json;
        using xpert::bayes::Model;

        Model m;
        m.schema_version = "test-v1";
        m.model_version = "test-v1";
        m.topology_order.emplace_back("mode");

        Attribute a;
        a.target_attribute = "mode";
        a.model_kind = "global_categorical";

        Json categories;
        categories.kind = Json::Kind::Array;
        for (const char* c : {"off", "low", "high"}) {
            Json j;
            j.kind = Json::Kind::Str;
            j.as_str = c;
            categories.arr.push_back(j);
        }
        a.support.kind = Json::Kind::Object;
        a.support.obj["categories"] = categories;
        Json ci;
        ci.kind = Json::Kind::Int;
        ci.as_int = conservative_index;
        a.support.obj["conservative_index"] = ci;

        Array alpha;
        alpha.dtype = "float32";
        alpha.shape = {1, 3};
        alpha.f32 = {1.0f, 1.0f, 1.0f};
        a.arrays["alpha"] = alpha;
        Array m0;
        m0.dtype = "float32";
        m0.shape = {3};
        m0.f32 = {1.0f, 1.0f, 1.0f};
        a.arrays["m0_alpha"] = m0;

        m.attributes["mode"] = a;
        return m;
    }

    static xpert::bayes::Model make_uniform_model() { return make_uniform_model_at(0); }
};

// A2：support 顺序是 [off, low, high]，却宣称保守值在索引 2 —— 声明与数据打架。
struct MisorderedBayes : GoodBayes {
    static PackManifest manifest() {
        PackManifest m = GoodBayes::manifest();
        m.id = "misordered_bayes";
        return m;
    }
    static xpert::bayes::Model make_uniform_model() { return GoodBayes::make_uniform_model_at(2); }
};

// B5：先验不平（alpha 带偏）却仍声称均匀。argmax 仍是索引 0，所以只有等概率断言能抓到它。
struct SkewedPriorBayes : GoodBayes {
    static PackManifest manifest() {
        PackManifest m = GoodBayes::manifest();
        m.id = "skewed_prior_bayes";
        return m;
    }
    static xpert::bayes::Model make_uniform_model() {
        xpert::bayes::Model m = GoodBayes::make_uniform_model_at(0);
        m.attributes["mode"].arrays["alpha"].f32 = {5.0f, 1.0f, 1.0f};
        m.attributes["mode"].arrays["m0_alpha"].f32 = {5.0f, 1.0f, 1.0f};
        return m;
    }
};

// A2：根本没声明 conservative_index。
struct SilentDefaultBayes : GoodBayes {
    static PackManifest manifest() {
        PackManifest m = GoodBayes::manifest();
        m.id = "silent_default_bayes";
        return m;
    }
    static xpert::bayes::Model make_uniform_model() {
        xpert::bayes::Model m = GoodBayes::make_uniform_model_at(0);
        m.attributes["mode"].support.obj.erase("conservative_index");
        return m;
    }
};

} // namespace

TEST(ConformanceFixtures, GoodRulePasses) {
    const auto r = xpert::check_rule_pack<GoodRule>();
    EXPECT_TRUE(r.ok()) << join(r.failures);
    EXPECT_TRUE(r.skipped.empty()) << join(r.skipped);
}

TEST(ConformanceFixtures, A1UndercountedDecisionTableFails) {
    const auto r = xpert::check_rule_pack<UndercountedRule>();
    EXPECT_FALSE(r.ok());
    EXPECT_TRUE(has_failure(r, "the table is not exhaustive")) << join(r.failures);
}

TEST(ConformanceFixtures, A1OversizedProductFails) {
    const auto r = xpert::check_rule_pack<OversizedRule>();
    EXPECT_FALSE(r.ok());
    EXPECT_TRUE(has_failure(r, "exceeds")) << join(r.failures);
}

TEST(ConformanceFixtures, B1UnreachableLabelFails) {
    const auto r = xpert::check_rule_pack<UnreachableLabelRule>();
    EXPECT_FALSE(r.ok());
    EXPECT_TRUE(has_failure(r, "no input combination produces it")) << join(r.failures);
}

TEST(ConformanceFixtures, B1UnnamedLabelFails) {
    const auto r = xpert::check_rule_pack<UnnamedLabelRule>();
    EXPECT_FALSE(r.ok());
    EXPECT_TRUE(has_failure(r, "never declares")) << join(r.failures);
}

TEST(ConformanceFixtures, B4TooManySourcesFails) {
    const auto r = xpert::check_rule_pack<TooManySourcesRule>();
    EXPECT_FALSE(r.ok());
    EXPECT_TRUE(has_failure(r, "more than the 8 a domain may declare")) << join(r.failures);
}

TEST(ConformanceFixtures, MissingContractsIsSkippedNotPassed) {
    const auto r = xpert::check_rule_pack<NoContractsRule>();
    EXPECT_TRUE(r.ok());
    EXPECT_FALSE(r.skipped.empty());
}

TEST(ConformanceFixtures, GoodBayesPasses) {
    const auto r = xpert::check_bayes_pack<GoodBayes>();
    EXPECT_TRUE(r.ok()) << join(r.failures);
    EXPECT_TRUE(r.skipped.empty()) << join(r.skipped);
}

TEST(ConformanceFixtures, A2NonConservativeIndexFails) {
    const auto r = xpert::check_bayes_pack<MisorderedBayes>();
    EXPECT_FALSE(r.ok());
    EXPECT_TRUE(has_failure(r, "not conservative")) << join(r.failures);
}

TEST(ConformanceFixtures, B5NonUniformPriorFails) {
    const auto r = xpert::check_bayes_pack<SkewedPriorBayes>();
    EXPECT_FALSE(r.ok());
    EXPECT_TRUE(has_failure(r, "is not uniform")) << join(r.failures);
}

TEST(ConformanceFixtures, A2MissingConservativeIndexFails) {
    const auto r = xpert::check_bayes_pack<SilentDefaultBayes>();
    EXPECT_FALSE(r.ok());
    EXPECT_TRUE(has_failure(r, "no support.conservative_index")) << join(r.failures);
}
