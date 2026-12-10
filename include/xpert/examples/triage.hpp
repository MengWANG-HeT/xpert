#pragma once

/**
 * @ingroup group_examples
 * @file triage.hpp
 *
 * @brief [en] Triage: impact and blocking raise a priority from immediate down to deferred.
 * @brief [zh] 分诊域：影响面与阻塞程度抬升优先级，从立即到延后。
 * @warning [en] `Impact::Department` and `Impact::Single` produce the same priority in all three determinate blocking rows, so the three-value impact axis behaves as two: only `Widespread` ever changes an answer, and one of the three values carries no information beyond another.
 * @warning [zh] `Impact::Department` 与 `Impact::Single` 在三个确定的阻塞行里给出同一个优先级，于是这个三值的影响面轴实际只有两档：只有 `Widespread` 会改变答案，三个取值里有一个相对另一个不携带任何信息。
 * @note [en] `TriageOut` defaults to `Priority::Immediate`, which is what `is_conservative` asks for, so a default-constructed result is already the conservative answer and `certainty` is the only field that reports the fallback.
 * @note [zh] `TriageOut` 默认就是 `Priority::Immediate`，正是 `is_conservative` 要的值，因此默认构造的结果已经是保守答案，报告回退的只有 `certainty` 一个字段。
 * @since 0.1.0
 */

#include <cstddef>
#include <cstdint>

#include "xpert/core/decision.hpp"
#include "xpert/pack/manifest.hpp"
#include "xpert/pack/uniform_model.hpp"

namespace xpert::examples::triage {

inline constexpr StandardRef kStandards[] = {
    {"iso20000-1:2018", "ISO/IEC 20000-1:2018 (service management system requirements)"},
    {"isoiec25010:2023", "ISO/IEC 25010:2023 (product quality model, prioritised requirements)"},
};
inline constexpr ClaimDecl kRuleClaims[] = {
    {"conservative fallback", "test_package/test/unit/f2_batch3_test.cpp",
     "any dimension that is Unknown must escalate immediately"},
    {"blocked work outranks degraded work", "test_package/test/unit/f2_batch3_test.cpp",
     "at the same impact, blocked work must rank no lower than degraded work"},
    {"fallback is the strongest priority", "test_package/test/unit/f2_batch3_test.cpp",
     "the fallback priority must be the strongest step in the vocabulary, not the mildest"},
};
inline constexpr ClaimDecl kBayesClaims[] = {
    {"uniform prior fallback", "test_package/test/unit/f2_batch3_test.cpp",
     "under a uniform prior the argmax must land on escalating immediately"},
};
inline constexpr SourceRef kSources[] = {
    {"tr-ibm-matrix", "vendor_manual", "Priority matrix application (IBM Maximo IT documentation)",
     "https://www.ibm.com/docs/en/max-it/cd.0.0_cd?topic=matrix-priority-application", "2026-12-04",
     "vendor documentation; only the single sentence saying priority is looked up from impact and "
     "urgency is excerpted",
     "the internal priority is a table lookup over impact and urgency", "high"},
    {"tr-itsm-matrix", "vendor_manual", "Incident priority matrix guide (service desk template)",
     "https://kcitsmtoolkit.com/guides/priority-matrix", "2026-12-04",
     "a vendor web page; only the shape of the 4x4 impact/urgency grid is excerpted, no table contents "
     "copied",
     "impact and urgency are deliberately two independent dimensions", "medium"},
    {"tr-assumption", "model_knowledge", "conservative-fallback schema (uncalibrated)", "", "", "",
     "assumption: blockingness stands in for urgency, so that only the two states anyone can observe are "
     "left; the three impact steps are an example grading, not calibrated against any SLA",
     "low"},
};

/**
 * @brief [en] Impact: how many people this item affects.
 * @brief [zh] 影响面。这一项影响了多少人。
 */
enum class Impact : std::uint8_t { Widespread, Department, Single, Unknown };

/**
 * @brief [en] Blockingness: whether the people affected can still work.
 * @brief [zh] 阻塞度。受影响的人还能不能干活。
 */
enum class Blocking : std::uint8_t { Blocked, Degraded, Cosmetic, Unknown };

/**
 * @brief [en] The priority to handle it at.
 * @brief [zh] 处理优先级。
 */
enum class Priority : std::uint8_t { Immediate, High, Normal, Deferred };

/**
 * @brief [en] The rule's output.
 * @brief [zh] 规则输出。
 */
struct TriageOut {
    Priority priority = Priority::Immediate;
    Certainty certainty = Certainty::Fallback;
};

/**
 * @brief [en] The work-item triage rule pack, an uncalibrated example.
 * @brief [zh] 工作项分诊规则包，示例，未标定。
 */
struct TriageRulePack {
    struct Vocabulary {};
    struct Derivation {};
    struct Policy {};
    struct ThresholdRoles {};
    struct Messages {};

    struct Input {
        Impact impact = Impact::Unknown;
        Blocking blocking = Blocking::Unknown;
    };
    using Output = TriageOut;

    static constexpr std::size_t kImpactCount = 4;
    static constexpr std::size_t kBlockingCount = 4;

    static Output evaluate(const Input& in) {
        TriageOut o;
        if (in.impact == Impact::Unknown || in.blocking == Blocking::Unknown) {
            return o; // escalate immediately, a fallback answer
        }
        o.certainty = Certainty::Deterministic;
        if (in.blocking == Blocking::Blocked) {
            o.priority = in.impact == Impact::Widespread ? Priority::Immediate : Priority::High;
            return o;
        }
        if (in.blocking == Blocking::Degraded) {
            o.priority = in.impact == Impact::Widespread ? Priority::High : Priority::Normal;
            return o;
        }
        o.priority = in.impact == Impact::Widespread ? Priority::Normal : Priority::Deferred;
        return o;
    }

    static std::size_t input_case_count() { return kImpactCount * kBlockingCount; }

    static Input input_case(std::size_t i) {
        Input in;
        in.impact = static_cast<Impact>(i % kImpactCount);
        in.blocking = static_cast<Blocking>((i / kImpactCount) % kBlockingCount);
        return in;
    }

    static etl::span<const std::size_t> input_dim_sizes() {
        static const std::size_t dims[] = {kImpactCount, kBlockingCount};
        return etl::span<const std::size_t>(dims);
    }

    static etl::span<const Name> output_labels() {
        static constexpr Name labels[] = {"immediate", "high", "normal", "deferred"};
        return etl::span<const Name>(labels);
    }

    static Name output_label(const Output& o) {
        switch (o.priority) {
        case Priority::Immediate:
            return "immediate";
        case Priority::High:
            return "high";
        case Priority::Normal:
            return "normal";
        default:
            return "deferred";
        }
    }

    static bool input_is_unknown(const Input& in) {
        return in.impact == Impact::Unknown || in.blocking == Blocking::Unknown;
    }

    /**
     * @brief [en] Conservative means waking someone now: an unnecessary call can be made up, an outage that was waved through cannot.
     * @brief [zh] 保守 = 立即叫醒人：多叫醒一次可以补救，漏判一次全局中断不行。
     */
    static bool is_conservative(const Output& o) { return o.priority == Priority::Immediate; }

    static PackManifest manifest() {
        PackManifest m;
        m.id = "triage_rule";
        m.version = "0.1.0";
        m.safety_class = SafetyClass::ClassA;
        m.fidelity = Fidelity::Skeleton;
        m.validity = ModelValidity::Unverified;
        m.claims = etl::span<const ClaimDecl>(kRuleClaims);
        m.standards = etl::span<const StandardRef>(kStandards);
        m.sources = etl::span<const SourceRef>(kSources);
        return m;
    }
};

/**
 * @brief [en] The triage Bayesian pack, an uncalibrated example: a uniform prior with escalating immediately at index 0, which is what makes it the conservative answer.
 * @brief [zh] 工作项分诊贝叶斯包，示例，未标定；均匀先验，「立即升级」排第 0，这就是它保守的原因。
 */
struct TriageBayesPack {
    struct Attributes {};
    struct ConditionSchema {};
    struct Support {};
    struct Gate {};
    struct Constraints {};
    struct TopologyOrder {};
    struct Shared {};

    static bayes::Model make_uniform_model() {
        return pack::UniformModelBuilder("triage-uniform-v1")
            .add_condition("impact", "impact", {"widespread", "department", "single", "unknown"})
            .add_condition("blocking", "blocking", {"blocked", "degraded", "cosmetic", "unknown"})
            .add_categorical("priority", {"immediate", "high", "normal", "deferred"})
            .finish();
    }

    static PackManifest manifest() {
        PackManifest m;
        m.id = "triage_bayes";
        m.version = "0.1.0";
        m.safety_class = SafetyClass::ClassA;
        m.fidelity = Fidelity::Skeleton;
        m.validity = ModelValidity::Unverified;
        m.claims = etl::span<const ClaimDecl>(kBayesClaims);
        m.standards = etl::span<const StandardRef>(kStandards);
        m.sources = etl::span<const SourceRef>(kSources);
        return m;
    }
};

} // namespace xpert::examples::triage
