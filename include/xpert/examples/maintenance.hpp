#pragma once

/**
 * @ingroup group_examples
 * @file maintenance.hpp
 *
 * @brief [en] Maintenance: condition decides, criticality shifts only degraded and critical rows.
 * @brief [zh] 维护域：状态决定动作，关键度只影响降级与关键两行。
 * @warning [en] `Condition::Nominal` returns `Action::Monitor` before `criticality` is read, so a nominal line-stopping asset is monitored exactly like a nominal non-essential one, and the axis that says what a failure costs never applies to the whole top row.
 * @warning [zh] `Condition::Nominal` 在读取 `criticality` 之前就返回 `Action::Monitor`，于是一个状态正常但停线代价极高的设备与一个无关紧要的设备得到同样的监视结论，衡量失效后果的那条轴对整行都不起作用。
 * @note [en] Of the sixteen cells, seven carry an unknown on one axis or both, so nine determinate cells are what the three actions are actually chosen from.
 * @note [zh] 十六个格子里有七格在某一轴或两轴上是未知，真正用来在三个动作之间做选择的只有九格。
 * @since 0.1.0
 */

#include <cstddef>
#include <cstdint>

#include "xpert/core/decision.hpp"
#include "xpert/pack/manifest.hpp"
#include "xpert/pack/uniform_model.hpp"

namespace xpert::examples::maintenance {

inline constexpr StandardRef kStandards[] = {
    {"iso13374-1:2003", "ISO 13374-1:2003 (condition monitoring and diagnostics of machines)"},
    {"iec60079-17:2020", "IEC 60079-17:2020 (inspection and maintenance of Ex installations)"},
};
inline constexpr ClaimDecl kRuleClaims[] = {
    {"conservative fallback", "test_package/test/unit/f2_batch3_test.cpp",
     "any dimension that is Unknown must act immediately"},
    {"same condition, different consequence", "test_package/test/unit/f2_batch3_test.cpp",
     "on the same condition, a critical asset's action must be no weaker than a non-critical one's"},
};
inline constexpr ClaimDecl kBayesClaims[] = {
    {"uniform prior fallback", "test_package/test/unit/f2_batch3_test.cpp",
     "under a uniform prior the argmax must land on acting immediately"},
};
inline constexpr SourceRef kSources[] = {
    {"mt-doe-om", "standard_summary", "Operations & Maintenance Best Practices Guide, Release 3.0 (US DOE FEMP)",
     "https://www1.eere.energy.gov/femp/pdfs/OM_3.pdf", "2026-12-04",
     "a summary of a US government public document; only the link and at most two sentences are kept, "
     "no body text archived",
     "chapter 5 sorts maintenance programmes into reactive, preventive, predictive and "
     "reliability-centred",
     "high"},
    {"mt-nasa-rcm", "standard_summary", "Reliability-Centered Maintenance Guide (NASA)",
     "https://www.nasa.gov/wp-content/uploads/2023/02/nasa_rcmguide.pdf", "2026-12-04",
     "a summary of a US government public document; only the link and at most two sentences are kept, "
     "no body text archived",
     "reliability-centred maintenance chooses by the consequence of failure: the same fan is maintained "
     "differently when it holds up a restroom than when it is part of a smoke extraction system",
     "high"},
    {"mt-assumption", "model_knowledge", "conservative-fallback schema (uncalibrated)", "", "", "",
     "assumption: Unknown means act immediately; the three condition steps and the three criticality "
     "steps are example gradings, not a failure model of any device",
     "low"},
};

/**
 * @brief [en] The asset's condition, as condition monitoring reports it rather than as a precise measurement.
 * @brief [zh] 设备状态。来自状态监测，不是精确测量值。
 */
enum class Condition : std::uint8_t { Critical, Degraded, Nominal, Unknown };

/**
 * @brief [en] The asset's criticality: how bad its failure would be.
 * @brief [zh] 设备关键度。失效后果的等级。
 */
enum class Criticality : std::uint8_t { LineStopping, Supporting, NonEssential, Unknown };

/**
 * @brief [en] The maintenance action.
 * @brief [zh] 维护动作。
 */
enum class Action : std::uint8_t { Immediate, Scheduled, Monitor };

/**
 * @brief [en] The rule's output.
 * @brief [zh] 规则输出。
 */
struct MaintenanceOut {
    Action action = Action::Immediate;
    Certainty certainty = Certainty::Fallback;
};

/**
 * @brief [en] The maintenance decision rule pack, an uncalibrated example.
 * @brief [zh] 维护决策规则包，示例，未标定。
 */
struct MaintenanceRulePack {
    struct Vocabulary {};
    struct Derivation {};
    struct Policy {};
    struct ThresholdRoles {};
    struct Messages {};

    struct Input {
        Condition condition = Condition::Unknown;
        Criticality criticality = Criticality::Unknown;
    };
    using Output = MaintenanceOut;

    static constexpr std::size_t kConditionCount = 4;
    static constexpr std::size_t kCriticalityCount = 4;

    static Output evaluate(const Input& in) {
        MaintenanceOut o;
        if (in.condition == Condition::Unknown || in.criticality == Criticality::Unknown) {
            return o; // act immediately, a fallback answer
        }
        o.certainty = Certainty::Deterministic;
        if (in.condition == Condition::Nominal) {
            o.action = Action::Monitor;
            return o;
        }
        if (in.condition == Condition::Critical) {
            // a critical asset running while degraded costs less to stop than to lose, whereas a
            // non-essential one can wait for a scheduled slot
            o.action = in.criticality == Criticality::NonEssential ? Action::Scheduled : Action::Immediate;
            return o;
        }
        o.action = in.criticality == Criticality::NonEssential ? Action::Monitor : Action::Scheduled;
        return o;
    }

    static std::size_t input_case_count() { return kConditionCount * kCriticalityCount; }

    static Input input_case(std::size_t i) {
        Input in;
        in.condition = static_cast<Condition>(i % kConditionCount);
        in.criticality = static_cast<Criticality>((i / kConditionCount) % kCriticalityCount);
        return in;
    }

    static etl::span<const std::size_t> input_dim_sizes() {
        static const std::size_t dims[] = {kConditionCount, kCriticalityCount};
        return etl::span<const std::size_t>(dims);
    }

    static etl::span<const Name> output_labels() {
        static constexpr Name labels[] = {"immediate", "scheduled", "monitor"};
        return etl::span<const Name>(labels);
    }

    static Name output_label(const Output& o) {
        switch (o.action) {
        case Action::Immediate:
            return "immediate";
        case Action::Scheduled:
            return "scheduled";
        default:
            return "monitor";
        }
    }

    static bool input_is_unknown(const Input& in) {
        return in.condition == Condition::Unknown || in.criticality == Criticality::Unknown;
    }

    /**
     * @brief [en] Conservative means sending someone now: a wasted trip can be made up, a stop that was due and did not happen cannot.
     * @brief [zh] 保守 = 立即派人看：多跑一趟可以补救，该停没停不行。
     */
    static bool is_conservative(const Output& o) { return o.action == Action::Immediate; }

    static PackManifest manifest() {
        PackManifest m;
        m.id = "maintenance_rule";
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
 * @brief [en] The maintenance decision Bayesian pack, an uncalibrated example: a uniform prior with acting immediately at index 0, which is what makes it the conservative answer.
 * @brief [zh] 维护决策贝叶斯包，示例，未标定；均匀先验，「立即介入」排第 0，这就是它保守的原因。
 */
struct MaintenanceBayesPack {
    struct Attributes {};
    struct ConditionSchema {};
    struct Support {};
    struct Gate {};
    struct Constraints {};
    struct TopologyOrder {};
    struct Shared {};

    static bayes::Model make_uniform_model() {
        return pack::UniformModelBuilder("maintenance-uniform-v1")
            .add_condition("condition", "condition", {"critical", "degraded", "nominal", "unknown"})
            .add_condition("criticality", "criticality", {"line_stopping", "supporting", "non_essential", "unknown"})
            .add_categorical("action", {"immediate", "scheduled", "monitor"})
            .finish();
    }

    static PackManifest manifest() {
        PackManifest m;
        m.id = "maintenance_bayes";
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

} // namespace xpert::examples::maintenance
