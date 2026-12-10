#pragma once

/**
 * @ingroup group_examples
 * @file water_heater.hpp
 *
 * @brief [en] Water heater: use and inlet choose 49, 55 or 60 °C under a scald ceiling.
 * @brief [zh] 热水器域：用途与进水温度选 49/55/60 °C，并以防烫为上限。
 * @warning [en] The shower branch returns before `inlet` is read, so all three inlet values give the same answer for `Use::Shower`: one of the three uses collapses three input cases into one and the inlet reading is dropped without a trace in the output.
 * @warning [zh] 淋浴分支在读取 `inlet` 之前就返回，于是三个进水温度取值在 `Use::Shower` 下给出同一个答案：三种用途里有一种把三个输入格并成一格，进水读数被丢掉且输出里没有任何痕迹。
 * @note [en] Nine cells is the smallest table in this group, and these are the only labels that name a temperature: `safe49`, `warm55` and `store60` are the setpoint in degrees.
 * @note [zh] 九格是本组最小的决策表，这里的标签也是唯一直接写着温度的：`safe49`、`warm55`、`store60` 就是设定温度的度数。
 * @since 0.1.0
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
    {"conservative fallback", "test_package/test/unit/f2_batch2_test.cpp",
     "any dimension that is Unknown must fall back to 49 °C"},
    {"scald ceiling for showers", "test_package/test/unit/f2_batch2_test.cpp", "a shower must not be set above 49 °C"},
};
inline constexpr ClaimDecl kBayesClaims[] = {
    {"uniform prior fallback", "test_package/test/unit/f2_batch2_test.cpp",
     "under a uniform prior the argmax must land on the 49 °C step"},
};
inline constexpr SourceRef kSources[] = {
    {"wh-cdc-legionella", "standard_summary", "Monitoring building water to control Legionella (US CDC)",
     "https://www.cdc.gov/control-legionella/php/guidance/monitor-water-guidance.html", "2026-12-04",
     "a summary of a US government public document; only the link and at most two sentences are kept, "
     "no body text archived",
     "the 25-45 °C band Legionella grows in, storage at 60 °C or above and circulation at 49 °C or "
     "above",
     "high"},
    {"wh-cpsc-scald", "standard_summary",
     "What temperature should a water heater be set to (summary of CPSC/CDC guidance)",
     "https://plumbinginformationsite.com/guides/water-heater-temperature/", "2026-12-04",
     "a summary of public web pages; only the 49 °C scald ceiling and what the 60 °C storage advice "
     "assumes are excerpted",
     "the CPSC scald limit of 49 °C (120 °F), and that 60 °C needs a thermostatic mixing valve at the "
     "outlet",
     "medium"},
    {"wh-assumption", "model_knowledge", "conservative-fallback schema (uncalibrated)", "", "", "",
     "assumption: Unknown means 49 °C; the 55 and 60 °C steps are example setpoints, not a "
     "calibration of any particular appliance",
     "low"},
};

/**
 * @brief [en] What the hot water is used for.
 * @brief [zh] 用途。
 */
enum class Use : std::uint8_t { Shower, Dishwashing, Unknown };

/**
 * @brief [en] The inlet temperature.
 * @brief [zh] 进水温度。
 */
enum class Inlet : std::uint8_t { Cold, Normal, Unknown };

/**
 * @brief [en] A heating step, with scald safety first, which is why 49 °C sits at index 0.
 * @brief [zh] 加热档。防烫优先，49 °C 在首位。
 */
enum class HeatLevel : std::uint8_t { ScaldSafe49, Warm55, Store60 };

/**
 * @brief [en] The rule's output.
 * @brief [zh] 规则输出。
 */
struct HeatOut {
    HeatLevel level = HeatLevel::ScaldSafe49;
    std::int16_t setpoint_c = 49;
    Certainty certainty = Certainty::Fallback;
};

/**
 * @brief [en] The water heater rule pack, an uncalibrated example.
 * @brief [zh] 热水器规则包，示例，未标定。
 */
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
            return o; // 49 °C, a fallback answer
        }
        o.certainty = Certainty::Deterministic;
        if (in.use == Use::Shower) {
            // a shower has no mixing valve at the outlet, so the setpoint stops at the scald ceiling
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

    /**
     * @brief [en] Conservative means the scald-safe 49 °C step, which is below the burn threshold and above the band Legionella grows in best.
     * @brief [zh] 保守 = 防烫档 49 °C：既低于烫伤阈值，又高于军团菌最佳生长区间。
     */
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

/**
 * @brief [en] The water heater Bayesian pack, an uncalibrated example: a uniform prior with the scald-safe step at index 0, which is what makes it the conservative answer.
 * @brief [zh] 热水器贝叶斯包，示例，未标定；均匀先验，「防烫档」排第 0，这就是它保守的原因。
 */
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
