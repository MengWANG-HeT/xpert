#pragma once

/**
 * @brief xpert 烘干机 F2 域包（贯通骨架：规则 F2 + 贝叶斯 schema + 均匀先验）。
 *
 * F2 保真度：可运行、可解释、可扩展；不声称精度（validity=Unverified）。
 * 保守回退：Unknown → 低温 + 短时；贝叶斯空 cell → 回退 m0_alpha（均匀 → Fallback）。
 *
 * 决策表穷尽：面料 4 × 负载 4 = 16 例，每例都有已命名输出（DoD 3）。
 *
 * @since 0.1
 */

#include <cstddef>
#include <cstdint>

#include "xpert/core/decision.hpp"
#include "xpert/pack/manifest.hpp"
#include "xpert/pack/uniform_model.hpp"

namespace xpert::examples::dryer {

// 标准 / 能力 / 溯源（F2 域单一事实源，§7.5.5）。
inline constexpr StandardRef kDryerStandards[] = {
    {"iec60730-1:2022", "IEC 60730-1:2022 Annex H (software classification)"},
    {"iec60335-2-11", "IEC 60335-2-11 (tumble dryers)"},
};
inline constexpr ClaimDecl kDryerRuleClaims[] = {
    {"conservative fallback", "test_package/test/unit/f2_batch1_test.cpp", "任一维度 Unknown 时必须回退低温"},
};
inline constexpr ClaimDecl kDryerBayesClaims[] = {
    {"uniform prior fallback", "test_package/test/unit/f2_batch1_test.cpp", "均匀先验下 argmax 必须取保守档"},
};
inline constexpr SourceRef kDryerSources[] = {
    {"dryer-laundromat-guide", "vendor_manual", "Tumble dryer settings by fabric (laundromat operator guide)",
     "https://laveries-speed-queen.fr/en/blog/tumble-dryer-guide/", "2026-12-04",
     "公开网页；只摘录面料对应的温度区间，不复制正文", "面料→温度档位区间（约 45/65/80 °C，本包取保守下段）", "medium"},
    {"dryer-maytag", "vendor_manual", "Tumble dry: what it means and how to use it (Maytag)",
     "https://www.maytag.com/blog/washers-and-dryers/what-is-tumble-dry.html", "2026-12-04",
     "公开网页；只摘录 low/medium/high 的用途描述", "「低温用于针织/娇贵面料」→ 保守档选择依据", "medium"},
    {"dryer-assumption", "model_knowledge", "conservative-fallback schema (F2)", "", "", "",
     "assumption: Unknown → 低温短时，非实测；时长数值为示例常量，不是安全限值", "low"},
};

/** 面料（保守档位于枚举首位，便于阅读；判定不依赖枚举顺序）。 */
enum class Fabric : std::uint8_t { Cotton, Synthetic, Wool, Unknown };

/** 装载量档。 */
enum class LoadSize : std::uint8_t { Small, Medium, Large, Unknown };

/** 烘干温度档（50/60/70 °C；本包取文献区间的保守下段）。 */
enum class DryTemperature : std::uint8_t { Low = 50, Medium = 60, High = 70 };

/** 规则输出。 */
struct DryResult {
    DryTemperature temperature = DryTemperature::Low;
    std::int16_t dry_minutes = 40;
    bool dry_enabled = true;
    Certainty certainty = Certainty::Fallback;
};

/** 烘干机 F2 规则包（五件套 + 完整决策表）。 */
struct DryerRulePack {
    struct Vocabulary {};
    struct Derivation {};
    struct Policy {};
    struct ThresholdRoles {};
    struct Messages {};

    struct Input {
        Fabric fabric = Fabric::Unknown;
        LoadSize load = LoadSize::Unknown;
    };
    using Output = DryResult;

    static constexpr std::size_t kFabricCount = 4;
    static constexpr std::size_t kLoadCount = 4;

    /** 决策表：16 例全覆盖，Unknown 落低温。 */
    static DryResult evaluate(const Input& in) {
        DryResult r;
        if (in.fabric == Fabric::Unknown || in.load == LoadSize::Unknown) {
            r.temperature = DryTemperature::Low;
            r.dry_minutes = 40;
            r.certainty = Certainty::Fallback;
            return r;
        }
        r.certainty = Certainty::Deterministic;
        switch (in.fabric) {
        case Fabric::Wool:
            r.temperature = DryTemperature::Low;
            r.dry_minutes = 40;
            break;
        case Fabric::Synthetic:
            r.temperature = DryTemperature::Low;
            r.dry_minutes = 50;
            break;
        case Fabric::Cotton:
            r.temperature = in.load == LoadSize::Large ? DryTemperature::Medium : DryTemperature::High;
            r.dry_minutes = static_cast<std::int16_t>(in.load == LoadSize::Small    ? 40
                                                      : in.load == LoadSize::Medium ? 60
                                                                                    : 80);
            break;
        default:
            r.temperature = DryTemperature::Low;
            r.dry_minutes = 40;
            break;
        }
        return r;
    }

    static std::size_t input_case_count() { return kFabricCount * kLoadCount; }

    static Input input_case(std::size_t i) {
        Input in;
        in.fabric = static_cast<Fabric>(i % kFabricCount);
        in.load = static_cast<LoadSize>((i / kFabricCount) % kLoadCount);
        return in;
    }

    static etl::span<const std::size_t> input_dim_sizes() {
        static const std::size_t dims[] = {kFabricCount, kLoadCount};
        return etl::span<const std::size_t>(dims);
    }

    /** 输出域全部标签（DoD 2：每个值有名字）。 */
    static etl::span<const Name> output_labels() {
        static constexpr Name labels[] = {"low", "medium", "high"};
        return etl::span<const Name>(labels);
    }

    static Name output_label(const Output& o) {
        switch (o.temperature) {
        case DryTemperature::Low:
            return "low";
        case DryTemperature::Medium:
            return "medium";
        default:
            return "high";
        }
    }

    static bool input_is_unknown(const Input& in) {
        return in.fabric == Fabric::Unknown || in.load == LoadSize::Unknown;
    }

    /** 保守 = 低温（不热伤纤维）。 */
    static bool is_conservative(const Output& o) { return o.temperature == DryTemperature::Low; }

    static PackManifest manifest() {
        PackManifest m;
        m.id = "dryer_rule";
        m.version = "0.1.0";
        m.safety_class = SafetyClass::ClassA;
        m.fidelity = Fidelity::Skeleton;
        m.validity = ModelValidity::Unverified;
        m.claims = etl::span<const ClaimDecl>(kDryerRuleClaims);
        m.standards = etl::span<const StandardRef>(kDryerStandards);
        m.sources = etl::span<const SourceRef>(kDryerSources);
        return m;
    }
};

/** 烘干机 F2 贝叶斯包：均匀先验，「低温」排第 0（A2 保守索引）。 */
struct DryerBayesPack {
    struct Attributes {};
    struct ConditionSchema {};
    struct Support {};
    struct Gate {};
    struct Constraints {};
    struct TopologyOrder {};
    struct Shared {};

    static bayes::Model make_uniform_model() {
        return pack::UniformModelBuilder("dryer-uniform-v1")
            .add_condition("fabric", "fabric", {"cotton", "synthetic", "wool", "unknown"})
            .add_condition("load_size", "load_size", {"small", "medium", "large", "unknown"})
            .add_categorical("temperature", {"low", "medium", "high"})
            .finish();
    }

    static PackManifest manifest() {
        PackManifest m;
        m.id = "dryer_bayes";
        m.version = "0.1.0";
        m.safety_class = SafetyClass::ClassA;
        m.fidelity = Fidelity::Skeleton;
        m.validity = ModelValidity::Unverified;
        m.claims = etl::span<const ClaimDecl>(kDryerBayesClaims);
        m.standards = etl::span<const StandardRef>(kDryerStandards);
        m.sources = etl::span<const SourceRef>(kDryerSources);
        return m;
    }
};

} // namespace xpert::examples::dryer
