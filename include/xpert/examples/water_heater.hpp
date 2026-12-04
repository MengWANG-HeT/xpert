#pragma once

/**
 * @brief xpert 热水器 F2 域包（规则 F2 + 贝叶斯 schema + 均匀先验）。
 *
 * 决策表穷尽：用途 3 × 进水温度 3 = 9 例。保守回退：任一维 Unknown → 49 °C。
 *
 * 为什么 49 °C 是保守值，而不是「更低」或「更高」：
 *  - 49 °C（120 °F）是 CPSC 给出的防烫上限，也是 CDC 的循环热水下限；
 *  - 军团菌的最佳生长区间是 25–45 °C，49 °C 在该区间之上；
 *  - CDC 对储存水温的建议是 ≥60 °C，但它**必须**配合末端恒温混合阀，混合阀不在本库范围内，
 *    所以本域不把 60 °C 作为回退答案，只在明确用途为洗碗且进水偏冷时给出，并在页面写明前提。
 *
 * @since 0.1
 */

#include <cstddef>
#include <cstdint>

#include "xpert/core/decision.hpp"
#include "xpert/pack/manifest.hpp"
#include "xpert/pack/uniform_model.hpp"

namespace xpert::examples::water_heater {

inline constexpr StandardRef kStandards[] = {
    {"iec60730-1:2022", "IEC 60730-1:2022 Annex H (software classification)"},
    {"iec60335-2-21", "IEC 60335-2-21 (storage water heaters)"},
};
inline constexpr ClaimDecl kRuleClaims[] = {
    {"conservative fallback", "test_package/test/unit/f2_batch2_test.cpp", "任一维度 Unknown 时必须回退 49 °C"},
    {"scald ceiling for showers", "test_package/test/unit/f2_batch2_test.cpp", "用途为淋浴时设定温度不得高于 49 °C"},
};
inline constexpr ClaimDecl kBayesClaims[] = {
    {"uniform prior fallback", "test_package/test/unit/f2_batch2_test.cpp", "均匀先验下 argmax 必须取 49 °C 档"},
};
inline constexpr SourceRef kSources[] = {
    {"wh-cdc-legionella", "standard_summary", "Monitoring building water to control Legionella (US CDC)",
     "https://www.cdc.gov/control-legionella/php/guidance/monitor-water-guidance.html", "2026-12-04",
     "美国政府公开出版物摘要；只存链接与 ≤2 句摘要，不存档正文", "军团菌生长区间 25–45 °C；储存 ≥60 °C、循环 ≥49 °C",
     "high"},
    {"wh-cpsc-scald", "standard_summary",
     "What temperature should a water heater be set to (summary of CPSC/CDC guidance)",
     "https://plumbinginformationsite.com/guides/water-heater-temperature/", "2026-12-04",
     "公开网页摘要；只摘录 49 °C 防烫上限与 60 °C 储存建议的前提", "CPSC 防烫 49 °C（120 °F）；60 °C 需末端恒温混合阀",
     "medium"},
    {"wh-assumption", "model_knowledge", "conservative-fallback schema (F2)", "", "", "",
     "assumption: Unknown → 49 °C；55/60 °C 两档为示例设定值，非整机标定", "low"},
};

/** 用途。 */
enum class Use : std::uint8_t { Shower, Dishwashing, Unknown };

/** 进水温度。 */
enum class Inlet : std::uint8_t { Cold, Normal, Unknown };

/** 加热档（防烫优先：49 °C 在首位）。 */
enum class HeatLevel : std::uint8_t { ScaldSafe49, Warm55, Store60 };

/** 规则输出。 */
struct HeatOut {
    HeatLevel level = HeatLevel::ScaldSafe49;
    std::int16_t setpoint_c = 49;
    Certainty certainty = Certainty::Fallback;
};

/** 热水器 F2 规则包。 */
struct WaterHeaterRulePack {
    struct Vocabulary {};
    struct Derivation {};
    struct Policy {};
    struct ThresholdRoles {};
    struct Messages {};

    struct Input {
        Use use = Use::Unknown;
        Inlet inlet = Inlet::Unknown;
    };
    using Output = HeatOut;

    static constexpr std::size_t kUseCount = 3;
    static constexpr std::size_t kInletCount = 3;

    static constexpr std::int16_t kScaldSafe = 49;
    static constexpr std::int16_t kWarm = 55;
    static constexpr std::int16_t kStore = 60;

    static Output evaluate(const Input& in) {
        HeatOut o;
        if (in.use == Use::Unknown || in.inlet == Inlet::Unknown) {
            return o; // 49 °C / Fallback
        }
        o.certainty = Certainty::Deterministic;
        if (in.use == Use::Shower) {
            // 淋浴侧没有末端混合阀，所以封顶在防烫上限。
            return o;
        }
        if (in.inlet == Inlet::Cold) {
            o.level = HeatLevel::Store60;
            o.setpoint_c = kStore;
        } else {
            o.level = HeatLevel::Warm55;
            o.setpoint_c = kWarm;
        }
        return o;
    }

    static std::size_t input_case_count() { return kUseCount * kInletCount; }

    static Input input_case(std::size_t i) {
        Input in;
        in.use = static_cast<Use>(i % kUseCount);
        in.inlet = static_cast<Inlet>((i / kUseCount) % kInletCount);
        return in;
    }

    static etl::span<const std::size_t> input_dim_sizes() {
        static const std::size_t dims[] = {kUseCount, kInletCount};
        return etl::span<const std::size_t>(dims);
    }

    static etl::span<const Name> output_labels() {
        static constexpr Name labels[] = {"safe49", "warm55", "store60"};
        return etl::span<const Name>(labels);
    }

    static Name output_label(const Output& o) {
        switch (o.level) {
        case HeatLevel::ScaldSafe49:
            return "safe49";
        case HeatLevel::Warm55:
            return "warm55";
        default:
            return "store60";
        }
    }

    static bool input_is_unknown(const Input& in) { return in.use == Use::Unknown || in.inlet == Inlet::Unknown; }

    /** 保守 = 防烫档 49 °C：既低于烫伤阈值，又高于军团菌最佳生长区间。 */
    static bool is_conservative(const Output& o) { return o.level == HeatLevel::ScaldSafe49; }

    static PackManifest manifest() {
        PackManifest m;
        m.id = "water_heater_rule";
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

/** 热水器 F2 贝叶斯包：均匀先验，「防烫档」排第 0。 */
struct WaterHeaterBayesPack {
    struct Attributes {};
    struct ConditionSchema {};
    struct Support {};
    struct Gate {};
    struct Constraints {};
    struct TopologyOrder {};
    struct Shared {};

    static bayes::Model make_uniform_model() {
        return pack::UniformModelBuilder("water-heater-uniform-v1")
            .add_condition("use", "use", {"shower", "dishwashing", "unknown"})
            .add_condition("inlet", "inlet", {"cold", "normal", "unknown"})
            .add_categorical("heat_level", {"safe49", "warm55", "store60"})
            .finish();
    }

    static PackManifest manifest() {
        PackManifest m;
        m.id = "water_heater_bayes";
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

} // namespace xpert::examples::water_heater
