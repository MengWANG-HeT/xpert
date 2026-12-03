#pragma once

/**
 * @brief xpert 烘干机 F2 域包（贯通骨架：规则 F2 + 贝叶斯 schema + 均匀先验）。
 *
 * F2 保真度：可运行、可解释、可扩展；不声称精度（validity=Unverified）。
 * 保守回退：Unknown → 最安全输出；贝叶斯空 cell → 回退 m0_alpha（均匀先验 → Fallback）。
 *
 * @since 0.1
 */

#include <cstdint>

#include "xpert/core/decision.hpp"
#include "xpert/pack/manifest.hpp"

namespace xpert::examples::dryer {

// 标准 / 能力 / 溯源（F2 域单一事实源，§7.5.5）。烘干机为 F2：无 vendor manual，
// 溯源为 assumption（保守回退语义）。
inline constexpr StandardRef kDryerStandards[] = {
    {"iec60730-1:2022", "IEC 60730-1:2022 Annex H (software classification)"},
    {"iec60335-2-11", "IEC 60335-2-11 (tumble dryers)"},
};
inline constexpr ClaimDecl kDryerClaims[] = {
    {"conservative fallback", "test_package/test/unit/f2_conformance_test.cpp", "Unknown 必须回退最安全输出"},
};
inline constexpr SourceRef kDryerSources[] = {
    {"dryer_assumption", "model_knowledge", "conservative-fallback schema (F2)", "", "", "", "", "low"},
};

/** 烘干温度档（保守：低温）。 */
enum class DryTemperature : std::uint8_t { Low = 50, Medium = 60, High = 70 };

/** 烘干规则结果。 */
struct DryResult {
    DryTemperature temperature = DryTemperature::Low;
    std::int16_t dry_minutes = 60;
    bool dry_enabled = true;
    Certainty certainty = Certainty::Fallback;
};

/** 烘干机 F2 规则包（五件套 + evaluate）。 */
struct DryerRulePack {
    struct Vocabulary {};
    struct Derivation {};
    struct Policy {};
    struct ThresholdRoles {};
    struct Messages {};

    /** 保守回退：Unknown 输入 → 最安全（低温 + 短时）。 */
    static DryResult evaluate(bool fabric_known) {
        DryResult r;
        if (!fabric_known) {
            r.temperature = DryTemperature::Low; // 未知 → 保守回退
            r.certainty = Certainty::Fallback;
        } else {
            r.temperature = DryTemperature::Medium;
            r.certainty = Certainty::Deterministic;
        }
        return r;
    }

    static PackManifest manifest() {
        PackManifest m;
        m.id = "dryer_rule";
        m.version = "0.1.0";
        m.safety_class = SafetyClass::ClassA;
        m.fidelity = Fidelity::Skeleton;
        m.validity = ModelValidity::Unverified;
        m.claims = etl::span<const ClaimDecl>(kDryerClaims);
        m.standards = etl::span<const StandardRef>(kDryerStandards);
        m.sources = etl::span<const SourceRef>(kDryerSources);
        return m;
    }
};

/** 烘干机 F2 贝叶斯包（schema + 均匀先验；argmax 取第一索引 → Fallback）。 */
struct DryerBayesPack {
    struct Attributes {};
    struct ConditionSchema {};
    struct Support {};
    struct Gate {};
    struct Constraints {};
    struct TopologyOrder {};
    struct Shared {};

    static PackManifest manifest() {
        PackManifest m;
        m.id = "dryer_bayes";
        m.version = "0.1.0";
        m.safety_class = SafetyClass::ClassA;
        m.fidelity = Fidelity::Skeleton;
        m.validity = ModelValidity::Unverified;
        m.claims = etl::span<const ClaimDecl>(kDryerClaims);
        m.standards = etl::span<const StandardRef>(kDryerStandards);
        m.sources = etl::span<const SourceRef>(kDryerSources);
        return m;
    }
};

} // namespace xpert::examples::dryer
