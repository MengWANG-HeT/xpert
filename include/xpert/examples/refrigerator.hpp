#pragma once

/**
 * @brief xpert 冰箱 F2 域包（规则 F2 + 贝叶斯 schema + 均匀先验）。
 *
 * 决策表穷尽：食材 5 × 环境 4 = 20 例。保守回退：任一维 Unknown → 最冷档 2 °C。
 * 三个档位都落在 FDA/USDA 的「冷藏 ≤ 4 °C」上限之内（Normal 恰为 4 °C）。
 *
 * @since 0.1
 */

#include <cstddef>
#include <cstdint>

#include "xpert/core/decision.hpp"
#include "xpert/pack/manifest.hpp"
#include "xpert/pack/uniform_model.hpp"

namespace xpert::examples::refrigerator {

inline constexpr StandardRef kStandards[] = {
    {"iec60730-1:2022", "IEC 60730-1:2022 Annex H (software classification)"},
    {"iec60335-2-24", "IEC 60335-2-24 (refrigerating appliances)"},
};
inline constexpr ClaimDecl kRuleClaims[] = {
    {"conservative fallback", "test_package/test/unit/f2_batch1_test.cpp", "任一维度 Unknown 时必须回退最冷档 2 °C"},
    {"cold chain ceiling", "include/xpert/examples/refrigerator.hpp", "任一档位设定温度不得高于 4 °C"},
};
inline constexpr ClaimDecl kBayesClaims[] = {
    {"uniform prior fallback", "test_package/test/unit/f2_batch1_test.cpp", "均匀先验下 argmax 必须取最冷档"},
};
inline constexpr SourceRef kSources[] = {
    {"fridge-foodsafety", "standard_summary", "Cold food storage chart (FoodSafety.gov, USDA/FDA)",
     "https://www.foodsafety.gov/food-safety-charts/cold-food-storage-charts", "2026-12-04",
     "美国政府公开出版物摘要；只存链接与 ≤2 句摘要，不存档正文", "冷藏上限 40 °F (4 °C)，冷冻 0 °F (-18 °C)", "high"},
    {"fridge-assumption", "model_knowledge", "conservative-fallback schema (F2)", "", "", "",
     "assumption: Unknown → 2 °C；2/3/4 °C 三档为示例设定值，非整机标定", "low"},
};

/** 食材类别。 */
enum class Food : std::uint8_t { RawMeat, ReadyToEat, Produce, Dairy, Unknown };

/** 环境温度。 */
enum class Ambient : std::uint8_t { Hot, Normal, Cold, Unknown };

/** 制冷档（设定温度越低越冷）。 */
enum class CoolLevel : std::uint8_t { Coldest, Cold, Normal };

/** 规则输出。 */
struct CoolOut {
    CoolLevel level = CoolLevel::Coldest;
    std::int16_t setpoint_c = 2;
    Certainty certainty = Certainty::Fallback;
};

/** 冰箱 F2 规则包。 */
struct RefrigeratorRulePack {
    struct Vocabulary {};
    struct Derivation {};
    struct Policy {};
    struct ThresholdRoles {};
    struct Messages {};

    struct Input {
        Food food = Food::Unknown;
        Ambient ambient = Ambient::Unknown;
    };
    using Output = CoolOut;

    static constexpr std::size_t kFoodCount = 5;
    static constexpr std::size_t kAmbientCount = 4;

    static constexpr std::int16_t kColdestC = 2;
    static constexpr std::int16_t kColdC = 3;
    static constexpr std::int16_t kNormalC = 4; // FDA/USDA 冷藏上限

    static Output evaluate(const Input& in) {
        CoolOut o;
        if (in.food == Food::Unknown || in.ambient == Ambient::Unknown) {
            return o; // Coldest 2 °C / Fallback
        }
        o.certainty = Certainty::Deterministic;
        switch (in.food) {
        case Food::RawMeat:
            o.level = CoolLevel::Coldest;
            break;
        case Food::Produce:
            // 蔬果不怕凉但怕冻；环境热时压一档。
            o.level = in.ambient == Ambient::Hot ? CoolLevel::Cold : CoolLevel::Normal;
            break;
        default: // ReadyToEat / Dairy
            o.level = in.ambient == Ambient::Hot ? CoolLevel::Coldest : CoolLevel::Cold;
            break;
        }
        o.setpoint_c = o.level == CoolLevel::Coldest ? kColdestC : o.level == CoolLevel::Cold ? kColdC : kNormalC;
        return o;
    }

    static std::size_t input_case_count() { return kFoodCount * kAmbientCount; }

    static Input input_case(std::size_t i) {
        Input in;
        in.food = static_cast<Food>(i % kFoodCount);
        in.ambient = static_cast<Ambient>((i / kFoodCount) % kAmbientCount);
        return in;
    }

    static etl::span<const std::size_t> input_dim_sizes() {
        static const std::size_t dims[] = {kFoodCount, kAmbientCount};
        return etl::span<const std::size_t>(dims);
    }

    static etl::span<const Name> output_labels() {
        static constexpr Name labels[] = {"coldest", "cold", "normal"};
        return etl::span<const Name>(labels);
    }

    static Name output_label(const Output& o) {
        switch (o.level) {
        case CoolLevel::Coldest:
            return "coldest";
        case CoolLevel::Cold:
            return "cold";
        default:
            return "normal";
        }
    }

    static bool input_is_unknown(const Input& in) { return in.food == Food::Unknown || in.ambient == Ambient::Unknown; }

    /** 保守 = 最冷档（冷链安全优先于口感）。 */
    static bool is_conservative(const Output& o) { return o.level == CoolLevel::Coldest; }

    static PackManifest manifest() {
        PackManifest m;
        m.id = "refrigerator_rule";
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

/** 冰箱 F2 贝叶斯包：均匀先验，「最冷」排第 0。 */
struct RefrigeratorBayesPack {
    struct Attributes {};
    struct ConditionSchema {};
    struct Support {};
    struct Gate {};
    struct Constraints {};
    struct TopologyOrder {};
    struct Shared {};

    static bayes::Model make_uniform_model() {
        return pack::UniformModelBuilder("refrigerator-uniform-v1")
            .add_condition("food", "food", {"raw_meat", "ready_to_eat", "produce", "dairy", "unknown"})
            .add_condition("ambient", "ambient", {"hot", "normal", "cold", "unknown"})
            .add_categorical("level", {"coldest", "cold", "normal"})
            .finish();
    }

    static PackManifest manifest() {
        PackManifest m;
        m.id = "refrigerator_bayes";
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

} // namespace xpert::examples::refrigerator
