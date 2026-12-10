#pragma once

/**
 * @ingroup group_examples
 * @file dishwasher.hpp
 *
 * @brief [en] Dishwasher: ware and soil pick the program, and heat-dry follows the soil level.
 * @brief [zh] 洗碗机域：器皿与污渍选程序，热烘开关跟随污渍等级。
 * @warning [en] `is_conservative` asks for `program == Glass40 && !heat_dry`, but `Glass40` survives only as the initialiser value on the two early returns, while `heat_dry` is assigned only on the switch path, where the program is never `Glass40`; the second conjunct cannot decide anything, so reading it as a guard assumes protection the code does not have.
 * @warning [zh] `is_conservative` 判的是 `program == Glass40 && !heat_dry`，但 `Glass40` 只在两条提前返回上停留在初始化值，而 `heat_dry` 只在那条程序绝不会是 `Glass40` 的 switch 路径上被赋值；第二个合取项永远起不到作用，把它当护栏就是读出了代码没有的保护。
 * @note [en] Both halves list the four programs in the same order, starting at `glass40`, so a uniform prior's argmax and `output_labels()` name the same program; `hvac_mode` is the one pack here where those orders differ.
 * @note [zh] 两半的四道程序同序排列，都以 `glass40` 打头，于是均匀先验的 argmax 与 `output_labels()` 指向同一个程序；`hvac_mode` 是本组里唯一顺序不一致的包。
 * @since 0.1.0
 */

#include <cstddef>
#include <cstdint>

#include "xpert/core/decision.hpp"
#include "xpert/pack/manifest.hpp"
#include "xpert/pack/uniform_model.hpp"

namespace xpert::examples::dishwasher {

inline constexpr StandardRef kStandards[] = {
    {"iec60730-1:2022", "IEC 60730-1:2022 Annex H (software classification)"},
    {"iec60335-2-5", "IEC 60335-2-5 (dishwashers)"},
};
inline constexpr ClaimDecl kRuleClaims[] = {
    {"conservative fallback", "test_package/test/unit/f2_batch1_test.cpp",
     "any dimension that is Unknown must fall back to glass at 40 °C"},
};
inline constexpr ClaimDecl kBayesClaims[] = {
    {"uniform prior fallback", "test_package/test/unit/f2_batch1_test.cpp",
     "under a uniform prior the argmax must land on the gentlest programme"},
};
inline constexpr SourceRef kSources[] = {
    {"dw-neff", "vendor_manual", "Dishwasher symbols and settings guide (NEFF UK)",
     "https://www.neff-home.com/uk/en/c/spotlight/blt0b075ff839ee0c8c/discover/symbols-guides/dishwasher-symbols-guide",
     "2026-12-04", "public web page; only the programme names and their temperature steps are excerpted",
     "programme to temperature (glass 40 / eco 50 / intensive 70)", "medium"},
    {"dw-beko", "vendor_manual", "Beko dishwasher programmes explained",
     "https://www.beko.com/bn-en/support/dishwasher--using--article/beko-dishwasher-programmes-explained", "2026-12-04",
     "public web page; only the programme temperature bands are excerpted",
     "the existence and purpose of the normal 60-65 °C step", "medium"},
    {"dw-assumption", "model_knowledge", "conservative-fallback schema (uncalibrated)", "", "", "",
     "assumption: Unknown means glass at 40 °C without heat drying, on the criterion of lowest temperature "
     "plus no heat drying; not a measurement",
     "low"},
};

/**
 * @brief [en] The ware the load is made of.
 * @brief [zh] 器皿材质。
 */
enum class Ware : std::uint8_t { Ceramic, Glass, Plastic, Steel, Unknown };

/**
 * @brief [en] How soiled the load is.
 * @brief [zh] 污渍程度。
 */
enum class Soil : std::uint8_t { Light, Medium, Heavy, Unknown };

/**
 * @brief [en] A programme. Its temperature is fixed and listed in the vocabulary.
 * @brief [zh] 程序。温度固定，见词表。
 */
enum class Program : std::uint8_t { Glass40, Eco50, Normal65, Intensive70 };

/**
 * @brief [en] The rule's output.
 * @brief [zh] 规则输出。
 */
struct WashOut {
    Program program = Program::Glass40;
    std::int16_t temperature_c = 40;
    bool heat_dry = false;
    Certainty certainty = Certainty::Fallback;
};

/**
 * @brief [en] The dishwasher rule pack, an uncalibrated example.
 * @brief [zh] 洗碗机规则包，示例，未标定。
 */
struct DishwasherRulePack {
    struct Vocabulary {};
    struct Derivation {};
    struct Policy {};
    struct ThresholdRoles {};
    struct Messages {};

    struct Input {
        Ware ware = Ware::Unknown;
        Soil soil = Soil::Unknown;
    };
    using Output = WashOut;

    static constexpr std::size_t kWareCount = 5;
    static constexpr std::size_t kSoilCount = 4;

    static Output evaluate(const Input& in) {
        Output o;
        if (in.ware == Ware::Unknown || in.soil == Soil::Unknown) {
            return o; // glass at 40 °C, no heat drying, a fallback answer
        }
        o.certainty = Certainty::Deterministic;
        if (in.ware == Ware::Plastic || in.ware == Ware::Glass) {
            // plastic and glass never go to a hot step, and even heavy soil only reaches 50 °C
            if (in.soil == Soil::Heavy) {
                o.program = Program::Eco50;
                o.temperature_c = 50;
            }
            return o;
        }
        switch (in.soil) {
        case Soil::Light:
            o.program = Program::Eco50;
            o.temperature_c = 50;
            break;
        case Soil::Medium:
            o.program = Program::Normal65;
            o.temperature_c = 65;
            break;
        default:
            o.program = Program::Intensive70;
            o.temperature_c = 70;
            break;
        }
        o.heat_dry = in.soil != Soil::Light;
        return o;
    }

    static std::size_t input_case_count() { return kWareCount * kSoilCount; }

    static Input input_case(std::size_t i) {
        Input in;
        in.ware = static_cast<Ware>(i % kWareCount);
        in.soil = static_cast<Soil>((i / kWareCount) % kSoilCount);
        return in;
    }

    static etl::span<const std::size_t> input_dim_sizes() {
        static const std::size_t dims[] = {kWareCount, kSoilCount};
        return etl::span<const std::size_t>(dims);
    }

    static etl::span<const Name> output_labels() {
        static constexpr Name labels[] = {"glass40", "eco50", "normal65", "intensive70"};
        return etl::span<const Name>(labels);
    }

    static Name output_label(const Output& o) {
        switch (o.program) {
        case Program::Glass40:
            return "glass40";
        case Program::Eco50:
            return "eco50";
        case Program::Normal65:
            return "normal65";
        default:
            return "intensive70";
        }
    }

    static bool input_is_unknown(const Input& in) { return in.ware == Ware::Unknown || in.soil == Soil::Unknown; }

    /**
     * @brief [en] Conservative means the gentlest programme -- glass at 40 °C -- with no heat drying.
     * @brief [zh] 保守 = 最温和程序，即玻璃 40 °C，且不热烘。
     */
    static bool is_conservative(const Output& o) { return o.program == Program::Glass40 && !o.heat_dry; }

    static PackManifest manifest() {
        PackManifest m;
        m.id = "dishwasher_rule";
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
 * @brief [en] The dishwasher Bayesian pack, an uncalibrated example: a uniform prior with the gentlest programme at index 0.
 * @brief [zh] 洗碗机贝叶斯包，示例，未标定；均匀先验，「最温和」排第 0。
 */
struct DishwasherBayesPack {
    struct Attributes {};
    struct ConditionSchema {};
    struct Support {};
    struct Gate {};
    struct Constraints {};
    struct TopologyOrder {};
    struct Shared {};

    static bayes::Model make_uniform_model() {
        return pack::UniformModelBuilder("dishwasher-uniform-v1")
            .add_condition("ware", "ware", {"ceramic", "glass", "plastic", "steel", "unknown"})
            .add_condition("soil", "soil", {"light", "medium", "heavy", "unknown"})
            .add_categorical("program", {"glass40", "eco50", "normal65", "intensive70"})
            .finish();
    }

    static PackManifest manifest() {
        PackManifest m;
        m.id = "dishwasher_bayes";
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

} // namespace xpert::examples::dishwasher
