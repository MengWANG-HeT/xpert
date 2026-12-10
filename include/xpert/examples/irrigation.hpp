#pragma once

/**
 * @ingroup group_examples
 * @file irrigation.hpp
 *
 * @brief [en] Irrigation: moisture and weather pick skip, ten minutes or twenty-five minutes.
 * @brief [zh] 灌溉域：湿度与天气决定不浇、10 分钟或 25 分钟。
 * @warning [en] `Adequate` and `Wet` are the same answer: both return `Plan::Skip` under every weather, so two of the three determinate soil values cannot be told apart from the output and no caller can recover which one an input carried.
 * @warning [zh] `Adequate` 与 `Wet` 是同一个答案：任何天气下二者都返回 `Plan::Skip`，于是三个确定土壤值里有两个无法从输出上区分，调用方也复原不出输入带的是哪一个。
 * @note [en] Once the soil reads dry, the weather alone sets the duration: clear gets `kLongMin` and cloudy gets `kMediumMin`, while rain has already been absorbed by the skip branch.
 * @note [zh] 土壤一旦判为干，时长就只由天气决定：晴走 `kLongMin`，阴走 `kMediumMin`，而雨天已经被不灌溉分支接走了。
 * @since 0.1.0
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
    {"conservative fallback", "test_package/test/unit/f2_batch2_test.cpp",
     "any dimension that is Unknown must not irrigate"},
    {"skip when water is not needed", "test_package/test/unit/f2_batch2_test.cpp",
     "wet soil or rain must not irrigate"},
};
inline constexpr ClaimDecl kBayesClaims[] = {
    {"uniform prior fallback", "test_package/test/unit/f2_batch2_test.cpp",
     "under a uniform prior the argmax must land on not irrigating"},
};
inline constexpr SourceRef kSources[] = {
    {"irr-doe", "standard_summary",
     "Water-efficient technology opportunity: advanced irrigation controls (US DOE FEMP)",
     "https://www.energy.gov/cmei/femp/water-efficient-technology-opportunity-advanced-irrigation-controls",
     "2026-12-04",
     "a summary of a US government public document; only the link and at most two sentences are kept, "
     "no body text archived",
     "that pausing or postponing watering on wet soil is the core capability of an advanced controller", "high"},
    {"irr-epa", "standard_summary", "Soil moisture-based irrigation controllers (US EPA WaterSense)",
     "https://www.epa.gov/watersense/soil-moisture-based-irrigation-controllers", "2026-12-04",
     "a summary of a US government public document; only the link and at most two sentences are kept, "
     "no body text archived",
     "that a soil-moisture controller cancels a scheduled run once the threshold is reached", "high"},
    {"irr-assumption", "model_knowledge", "conservative-fallback schema (uncalibrated)", "", "", "",
     "assumption: Unknown means no irrigation; the 10 and 25 minute steps are example durations, not the "
     "output of a crop model",
     "low"},
};

/**
 * @brief [en] The soil moisture.
 * @brief [zh] 土壤湿度。
 */
enum class Soil : std::uint8_t { Dry, Adequate, Wet, Unknown };

/**
 * @brief [en] The weather.
 * @brief [zh] 天气。
 */
enum class Weather : std::uint8_t { Clear, Cloudy, Rain, Unknown };

/**
 * @brief [en] The irrigation decision.
 * @brief [zh] 灌溉决定。
 */
enum class Plan : std::uint8_t { Skip, Medium, Long };

/**
 * @brief [en] The rule's output.
 * @brief [zh] 规则输出。
 */
struct IrrigationOut {
    Plan plan = Plan::Skip;
    std::int16_t minutes = 0;
    Certainty certainty = Certainty::Fallback;
};

/**
 * @brief [en] The irrigation rule pack, an uncalibrated example.
 * @brief [zh] 灌溉规则包，示例，未标定。
 */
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
            return o; // no irrigation, a fallback answer
        }
        o.certainty = Certainty::Deterministic;
        if (in.weather == Weather::Rain || in.soil == Soil::Wet || in.soil == Soil::Adequate) {
            return o; // no water is needed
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

    /**
     * @brief [en] Conservative means no irrigation: water given cannot be taken back, whereas one skipped run can be made up.
     * @brief [zh] 保守 = 不灌溉：多浇的水收不回来，漏一次可以补。
     */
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

/**
 * @brief [en] The irrigation Bayesian pack, an uncalibrated example: a uniform prior with no irrigation at index 0, which is what makes it the conservative answer.
 * @brief [zh] 灌溉贝叶斯包，示例，未标定；均匀先验，「不灌溉」排第 0，这就是它保守的原因。
 */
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
