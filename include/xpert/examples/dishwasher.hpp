#pragma once

/**
 * @brief xpert 洗碗机 F2 域包（规则 F2 + 贝叶斯 schema + 均匀先验）。
 *
 * 决策表穷尽：器皿 5 × 污渍 4 = 20 例。保守回退：任一维 Unknown → 玻璃 40 °C 且不加热烘干
 * （最低温、最温和，不裂不变形）。温度档取自公开程序说明（40/50/60/70 °C）。
 *
 * @since 0.1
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
    {"conservative fallback", "test_package/test/unit/f2_batch1_test.cpp", "任一维度 Unknown 时必须回退玻璃 40 °C"},
};
inline constexpr ClaimDecl kBayesClaims[] = {
    {"uniform prior fallback", "test_package/test/unit/f2_batch1_test.cpp", "均匀先验下 argmax 必须取最温和程序"},
};
inline constexpr SourceRef kSources[] = {
    {"dw-neff", "vendor_manual", "Dishwasher symbols and settings guide (NEFF UK)",
     "https://www.neff-home.com/uk/en/c/spotlight/blt0b075ff839ee0c8c/discover/symbols-guides/dishwasher-symbols-guide",
     "2026-12-04", "公开网页；只摘录程序名与温度档", "程序→温度（玻璃 40 / 节能 50 / 强效 70）", "medium"},
    {"dw-beko", "vendor_manual", "Beko dishwasher programmes explained",
     "https://www.beko.com/bn-en/support/dishwasher--using--article/beko-dishwasher-programmes-explained", "2026-12-04",
     "公开网页；只摘录程序温度区间", "常规 60~65 °C 档的存在与用途", "medium"},
    {"dw-assumption", "model_knowledge", "conservative-fallback schema (F2)", "", "", "",
     "assumption: Unknown → 玻璃 40 °C 不热烘；判据为「最低温 + 无热烘」，非实测", "low"},
};

/** 器皿材质。 */
enum class Ware : std::uint8_t { Ceramic, Glass, Plastic, Steel, Unknown };

/** 污渍程度。 */
enum class Soil : std::uint8_t { Light, Medium, Heavy, Unknown };

/** 程序（温度固定，见词表）。 */
enum class Program : std::uint8_t { Glass40, Eco50, Normal65, Intensive70 };

/** 规则输出。 */
struct WashOut {
    Program program = Program::Glass40;
    std::int16_t temperature_c = 40;
    bool heat_dry = false;
    Certainty certainty = Certainty::Fallback;
};

/** 洗碗机 F2 规则包。 */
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
            return o; // 玻璃 40 °C / 不热烘 / Fallback
        }
        o.certainty = Certainty::Deterministic;
        if (in.ware == Ware::Plastic || in.ware == Ware::Glass) {
            // 塑料与玻璃不上高温；重污也只能到 50 °C。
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

    /** 保守 = 最温和程序（玻璃 40 °C）且不热烘。 */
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

/** 洗碗机 F2 贝叶斯包：均匀先验，「最温和」排第 0。 */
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
