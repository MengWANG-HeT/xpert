#pragma once

/**
 * @brief xpert 灌溉 F2 域包（规则 F2 + 贝叶斯 schema + 均匀先验）。
 *
 * 决策表穷尽：土壤 4 × 天气 4 = 16 例。保守回退：任一维 Unknown → 不灌溉。
 *
 * 「不灌溉」在这里是保守答案而不是省事答案：DOE 与 EPA 都把「跳过灌溉」当作高级控制器的
 * 核心能力（土壤够湿或有雨即取消），过量浇水是这类设备成本最高的错误且不可撤回；而漏一次
 * 浇水可以补，淹一次不行。
 *
 * @since 0.1
 */

#include <cstddef>
#include <cstdint>

#include "xpert/core/decision.hpp"
#include "xpert/pack/manifest.hpp"
#include "xpert/pack/uniform_model.hpp"

namespace xpert::examples::irrigation {

inline constexpr StandardRef kStandards[] = {
    {"iec60730-1:2022", "IEC 60730-1:2022 Annex H (software classification)"},
    {"iec60335-2-98", "IEC 60335-2-98 (humidifiers and irrigation appliances)"},
};
inline constexpr ClaimDecl kRuleClaims[] = {
    {"conservative fallback", "test_package/test/unit/f2_batch2_test.cpp", "任一维度 Unknown 时必须不灌溉"},
    {"skip when water is not needed", "test_package/test/unit/f2_batch2_test.cpp", "土壤够湿或有雨时必须不灌溉"},
};
inline constexpr ClaimDecl kBayesClaims[] = {
    {"uniform prior fallback", "test_package/test/unit/f2_batch2_test.cpp", "均匀先验下 argmax 必须取不灌溉"},
};
inline constexpr SourceRef kSources[] = {
    {"irr-doe", "standard_summary",
     "Water-efficient technology opportunity: advanced irrigation controls (US DOE FEMP)",
     "https://www.energy.gov/cmei/femp/water-efficient-technology-opportunity-advanced-irrigation-controls",
     "2026-12-04", "美国政府公开出版物摘要；只存链接与 ≤2 句摘要，不存档正文",
     "「土壤够湿即暂停/推迟灌溉」是高级控制器的核心能力", "high"},
    {"irr-epa", "standard_summary", "Soil moisture-based irrigation controllers (US EPA WaterSense)",
     "https://www.epa.gov/watersense/soil-moisture-based-irrigation-controllers", "2026-12-04",
     "美国政府公开出版物摘要；只存链接与 ≤2 句摘要，不存档正文", "SMS 控制器在达到湿度阈值时取消计划灌溉", "high"},
    {"irr-assumption", "model_knowledge", "conservative-fallback schema (F2)", "", "", "",
     "assumption: Unknown → 不灌溉；10/25 分钟两档为示例时长，非作物模型输出", "low"},
};

/** 土壤湿度。 */
enum class Soil : std::uint8_t { Dry, Adequate, Wet, Unknown };

/** 天气。 */
enum class Weather : std::uint8_t { Clear, Cloudy, Rain, Unknown };

/** 灌溉决定。 */
enum class Plan : std::uint8_t { Skip, Medium, Long };

/** 规则输出。 */
struct IrrigationOut {
    Plan plan = Plan::Skip;
    std::int16_t minutes = 0;
    Certainty certainty = Certainty::Fallback;
};

/** 灌溉 F2 规则包。 */
struct IrrigationRulePack {
    struct Vocabulary {};
    struct Derivation {};
    struct Policy {};
    struct ThresholdRoles {};
    struct Messages {};

    struct Input {
        Soil soil = Soil::Unknown;
        Weather weather = Weather::Unknown;
    };
    using Output = IrrigationOut;

    static constexpr std::size_t kSoilCount = 4;
    static constexpr std::size_t kWeatherCount = 4;

    static constexpr std::int16_t kMediumMin = 10;
    static constexpr std::int16_t kLongMin = 25;

    static Output evaluate(const Input& in) {
        IrrigationOut o;
        if (in.soil == Soil::Unknown || in.weather == Weather::Unknown) {
            return o; // 不灌溉 / Fallback
        }
        o.certainty = Certainty::Deterministic;
        if (in.weather == Weather::Rain || in.soil == Soil::Wet || in.soil == Soil::Adequate) {
            return o; // 不需要水
        }
        if (in.weather == Weather::Clear) {
            o.plan = Plan::Long;
            o.minutes = kLongMin;
        } else {
            o.plan = Plan::Medium;
            o.minutes = kMediumMin;
        }
        return o;
    }

    static std::size_t input_case_count() { return kSoilCount * kWeatherCount; }

    static Input input_case(std::size_t i) {
        Input in;
        in.soil = static_cast<Soil>(i % kSoilCount);
        in.weather = static_cast<Weather>((i / kSoilCount) % kWeatherCount);
        return in;
    }

    static etl::span<const std::size_t> input_dim_sizes() {
        static const std::size_t dims[] = {kSoilCount, kWeatherCount};
        return etl::span<const std::size_t>(dims);
    }

    static etl::span<const Name> output_labels() {
        static constexpr Name labels[] = {"skip", "medium", "long"};
        return etl::span<const Name>(labels);
    }

    static Name output_label(const Output& o) {
        switch (o.plan) {
        case Plan::Skip:
            return "skip";
        case Plan::Medium:
            return "medium";
        default:
            return "long";
        }
    }

    static bool input_is_unknown(const Input& in) { return in.soil == Soil::Unknown || in.weather == Weather::Unknown; }

    /** 保守 = 不灌溉：多浇的水收不回来，漏一次可以补。 */
    static bool is_conservative(const Output& o) { return o.plan == Plan::Skip; }

    static PackManifest manifest() {
        PackManifest m;
        m.id = "irrigation_rule";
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

/** 灌溉 F2 贝叶斯包：均匀先验，「不灌溉」排第 0。 */
struct IrrigationBayesPack {
    struct Attributes {};
    struct ConditionSchema {};
    struct Support {};
    struct Gate {};
    struct Constraints {};
    struct TopologyOrder {};
    struct Shared {};

    static bayes::Model make_uniform_model() {
        return pack::UniformModelBuilder("irrigation-uniform-v1")
            .add_condition("soil", "soil", {"dry", "adequate", "wet", "unknown"})
            .add_condition("weather", "weather", {"clear", "cloudy", "rain", "unknown"})
            .add_categorical("plan", {"skip", "medium", "long"})
            .finish();
    }

    static PackManifest manifest() {
        PackManifest m;
        m.id = "irrigation_bayes";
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

} // namespace xpert::examples::irrigation
