/**
 * @file bounds_test.cpp
 * @brief Q4 定容容器的上界拒绝路径（I19）。
 *
 * 每个用例做两件事：**恰好填满**上界（边界本身必须仍然被接受），以及**越界一次**
 * （必须被拒绝，而不是写越界）。缺了前者，一个"永远返回错误"的实现也能通过；
 * 缺了后者，`etl::vector` 会静默地把第 N+1 条写到对象外面。
 *
 * 这些用例对应 `.github/project/bounds.json` 的 `guarded` 条目，`bounds_gate` 会
 * 核对测试文件名与容量符号仍然存在，删掉断言会让 `bounds` 变红。
 */

#include <gtest/gtest.h>

#include <cstddef>
#include <string>
#include <vector>

#include "xpert/core/observation.hpp"
#include "xpert/engine/rule/rule.hpp"
#include "xpert/core/registry.hpp"
#include "xpert/examples/washing_machine/rule_pack.hpp"
#include "xpert/pack/vocabulary.hpp"

namespace {

/// 稳定的规范名池：容量符号是编译期常量，名字需要多少有多少。
std::vector<std::string> name_pool(std::size_t n) {
    std::vector<std::string> out;
    out.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        out.push_back("field_" + std::to_string(i));
    }
    return out;
}

} // namespace

// --- Observation -----------------------------------------------------------

TEST(Bounds, ObservationAcceptsExactlyItsCapacity) {
    xpert::Observation obs;
    const auto names = name_pool(xpert::kMaxObservationFields);
    for (std::size_t i = 0; i < xpert::kMaxObservationFields; ++i) {
        ASSERT_TRUE(obs.set(names[i], xpert::Modal<xpert::Value>::unknown()).has_value())
            << "the bound itself must still be accepted, at index " << i;
    }
    EXPECT_EQ(obs.size(), xpert::kMaxObservationFields);
}

TEST(Bounds, ObservationRefusesTheFieldPastItsCapacity) {
    xpert::Observation obs;
    const auto names = name_pool(xpert::kMaxObservationFields + 1);
    for (std::size_t i = 0; i < xpert::kMaxObservationFields; ++i) {
        ASSERT_TRUE(obs.set(names[i], xpert::Modal<xpert::Value>::unknown()).has_value());
    }

    const auto rejected = obs.set(names.back(), xpert::Modal<xpert::Value>::unknown());
    ASSERT_FALSE(rejected.has_value()) << "the 65th field must be refused, not written past the object";
    EXPECT_EQ(rejected.error(), XPERT_ERR_RANGE);
    EXPECT_EQ(obs.size(), xpert::kMaxObservationFields) << "a refused write must not change the size";
}

TEST(Bounds, ObservationOverwritesInPlaceWhenFull) {
    xpert::Observation obs;
    const auto names = name_pool(xpert::kMaxObservationFields);
    for (std::size_t i = 0; i < xpert::kMaxObservationFields; ++i) {
        ASSERT_TRUE(obs.set(names[i], xpert::Modal<xpert::Value>::unknown()).has_value());
    }

    // 满载时的"重复名覆盖"仍然是成功，否则一个满观测表就没法更新任何一个字段。
    EXPECT_TRUE(obs.set(names.front(), xpert::Modal<xpert::Value>::observed(xpert::Value::integer(7))).has_value());
    EXPECT_EQ(obs.size(), xpert::kMaxObservationFields);
}

// --- FieldRegistry ---------------------------------------------------------

TEST(Bounds, RegistryAcceptsExactlyItsCapacity) {
    xpert::FieldRegistry reg;
    const auto names = name_pool(xpert::kMaxRegistryEntries);
    for (std::size_t i = 0; i < xpert::kMaxRegistryEntries; ++i) {
        xpert::FieldDecl decl;
        decl.canonical = names[i];
        ASSERT_TRUE(reg.add(decl).has_value()) << "the bound itself must still be accepted, at index " << i;
    }
    EXPECT_EQ(reg.size(), xpert::kMaxRegistryEntries);
}

TEST(Bounds, RegistryRefusesTheEntryPastItsCapacity) {
    xpert::FieldRegistry reg;
    const auto names = name_pool(xpert::kMaxRegistryEntries + 1);
    for (std::size_t i = 0; i < xpert::kMaxRegistryEntries; ++i) {
        xpert::FieldDecl decl;
        decl.canonical = names[i];
        ASSERT_TRUE(reg.add(decl).has_value());
    }

    xpert::FieldDecl extra;
    extra.canonical = names.back();
    const auto rejected = reg.add(extra);
    ASSERT_FALSE(rejected.has_value());
    EXPECT_EQ(rejected.error(), XPERT_ERR_RANGE);
    EXPECT_EQ(reg.size(), xpert::kMaxRegistryEntries);
}

// --- Vocabulary ------------------------------------------------------------

TEST(Bounds, VocabularyAcceptsExactlyItsCapacity) {
    xpert::Vocabulary vocab;
    const auto names = name_pool(xpert::kMaxVocabularyFields);
    for (std::size_t i = 0; i < xpert::kMaxVocabularyFields; ++i) {
        xpert::FieldSpec spec;
        spec.canonical = names[i];
        spec.unit = "g";
        ASSERT_TRUE(vocab.add_input(spec).has_value()) << "the bound itself must still be accepted, at index " << i;
        ASSERT_TRUE(vocab.add_output(spec).has_value()) << "outputs have their own capacity";
    }
    EXPECT_EQ(vocab.input_size(), xpert::kMaxVocabularyFields);
    EXPECT_EQ(vocab.output_size(), xpert::kMaxVocabularyFields);
}

TEST(Bounds, VocabularyRefusesTheFieldPastItsCapacity) {
    xpert::Vocabulary vocab;
    const auto names = name_pool(xpert::kMaxVocabularyFields + 1);
    for (std::size_t i = 0; i < xpert::kMaxVocabularyFields; ++i) {
        xpert::FieldSpec spec;
        spec.canonical = names[i];
        ASSERT_TRUE(vocab.add_input(spec).has_value());
    }

    xpert::FieldSpec extra;
    extra.canonical = names.back();
    const auto rejected = vocab.add_input(extra);
    ASSERT_FALSE(rejected.has_value());
    EXPECT_EQ(rejected.error(), XPERT_ERR_RANGE);
    EXPECT_EQ(vocab.input_size(), xpert::kMaxVocabularyFields);
    EXPECT_EQ(vocab.output_size(), 0u) << "input capacity must not consume the output capacity";
}

// --- WashingRulePack::parse / evaluate -------------------------------------

namespace {

xpert::Observation observation_with_item_count(std::int64_t count) {
    xpert::Observation obs;
    EXPECT_TRUE(obs.set("item_count", xpert::Modal<xpert::Value>::observed(xpert::Value::integer(count)))
                    .has_value());
    return obs;
}

} // namespace

TEST(Bounds, WashingParseAcceptsTheLastLoadSlot) {
    using xpert::examples::washing_machine::kMaxLoadItems;
    using xpert::examples::washing_machine::WashingRulePack;

    const auto parsed = WashingRulePack::parse(observation_with_item_count(kMaxLoadItems));
    ASSERT_TRUE(parsed.has_value()) << "item_count == kMaxLoadItems fits items[] exactly";
    EXPECT_EQ(parsed.value().item_count, kMaxLoadItems);
}

TEST(Bounds, WashingParseRefusesOneItemPastTheLoadSlots) {
    using xpert::examples::washing_machine::kMaxLoadItems;
    using xpert::examples::washing_machine::WashingRulePack;

    const auto parsed = WashingRulePack::parse(observation_with_item_count(kMaxLoadItems + 1));
    ASSERT_FALSE(parsed.has_value()) << "40 items used to be cast to uint8_t and read past items[32]";
    EXPECT_EQ(parsed.error(), XPERT_ERR_RANGE);
}

TEST(Bounds, WashingEvaluateRefusesAHandBuiltOversizedRequest) {
    using xpert::examples::washing_machine::kMaxLoadItems;
    using xpert::examples::washing_machine::WashRequest;
    using xpert::examples::washing_machine::WashResult;
    using xpert::examples::washing_machine::WashingRulePack;

    // 绕过 parse 直接构造：字段是公开的，所以 evaluate 自己也得挡住。
    WashRequest req;
    req.item_count = static_cast<std::uint8_t>(kMaxLoadItems + 8);
    const WashResult r = WashingRulePack::evaluate(req);

    EXPECT_EQ(r.status, xpert::examples::washing_machine::Status::RetryInput);
    EXPECT_FALSE(r.retry_prompt.empty()) << "a refused request must say what to fix";
}

// --- RuleEngine::decide ----------------------------------------------------

namespace {

/// A pack that writes one field but *reports* a hundred: the engine must not turn that
/// into a span that reads past its buffer.
struct OverreportingPack {
    struct Vocabulary {};
    struct Derivation {};
    struct Policy {};
    struct ThresholdRoles {};
    struct Messages {};

    struct Result {};

    static xpert::Expected<int> parse(const xpert::Observation&) { return 0; }

    static Result evaluate(int) { return Result{}; }

    static std::size_t write_decision(const Result&, const etl::span<xpert::FieldValue>& out) {
        if (!out.empty()) {
            out[0] = xpert::FieldValue{};
        }
        return 100; // more than kMaxOutputFields, and more than it actually wrote
    }

    static xpert::PackManifest manifest() { return xpert::PackManifest{}; }
};

} // namespace

TEST(Bounds, RuleEngineNeverReturnsASpanLongerThanItsBuffer) {
    xpert::rule::RuleEngine<OverreportingPack> engine;
    const xpert::Decision d = engine.decide(xpert::Observation{});

    EXPECT_EQ(d.fields.size(), xpert::rule::kMaxOutputFields)
        << "a pack that reports more fields than the buffer holds must be capped, not trusted";
}
