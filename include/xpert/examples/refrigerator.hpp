#pragma once

/**
 * @ingroup group_examples
 * @file refrigerator.hpp
 *
 * @brief [en] Refrigerator: the food class sets the level; a hot room costs produce one step.
 * @brief [zh] 冰箱域：食材类别定档，环境偏热时蔬果再降一档。
 * @warning [en] `is_conservative` is `level == Coldest`, which holds both for the unknown fallback and for two determinate rows — raw meat at any ambient, and ready-to-eat or dairy in a hot room — so it cannot be used to tell whether the input was unknown; only `certainty` can.
 * @warning [zh] `is_conservative` 判的是 `level == Coldest`，而这条在未知回退上成立，在两个确定行上也成立——生肉不分环境，即食与乳制品在偏热环境——所以它分不出输入是不是未知，能分的只有 `certainty`。
 * @note [en] Ambient never reaches the raw-meat row: that row is `Coldest` whatever the ambient, and only produce and the ready-to-eat or dairy rows move with it.
 * @note [zh] 环境温度到不了生肉那一行：无论环境取值如何它都是 `Coldest`，跟着环境走的只有蔬果与即食/乳制品两类。
 * @since 0.1.0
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
    {"conservative fallback", "test_package/test/unit/f2_batch1_test.cpp",
     "any dimension that is Unknown must fall back to the coldest step, 2 °C"},
    {"cold chain ceiling", "include/xpert/examples/refrigerator.hpp", "no step may set a temperature above 4 °C"},
};
inline constexpr ClaimDecl kBayesClaims[] = {
    {"uniform prior fallback", "test_package/test/unit/f2_batch1_test.cpp",
     "under a uniform prior the argmax must land on the coldest step"},
};
inline constexpr SourceRef kSources[] = {
    {"fridge-foodsafety", "standard_summary", "Cold food storage chart (FoodSafety.gov, USDA/FDA)",
     "https://www.foodsafety.gov/food-safety-charts/cold-food-storage-charts", "2026-12-04",
     "a summary of a US government public document; only the link and at most two sentences are kept, "
     "no body text archived",
     "the refrigerator ceiling of 40 °F (4 °C) and the freezer at 0 °F (-18 °C)", "high"},
    {"fridge-assumption", "model_knowledge", "conservative-fallback schema (uncalibrated)", "", "", "",
     "assumption: Unknown means 2 °C; the 2/3/4 °C steps are example setpoints, not a calibration of any "
     "particular appliance",
     "low"},
};

/**
 * @brief [en] What food is being stored.
 * @brief [zh] 食材类别。
 */
enum class Food : std::uint8_t { RawMeat, ReadyToEat, Produce, Dairy, Unknown };

/**
 * @brief [en] The ambient temperature.
 * @brief [zh] 环境温度。
 */
enum class Ambient : std::uint8_t { Hot, Normal, Cold, Unknown };

/**
 * @brief [en] A cooling step; the lower the setpoint, the colder the compartment.
 * @brief [zh] 制冷档。设定温度越低越冷。
 */
enum class CoolLevel : std::uint8_t { Coldest, Cold, Normal };

/**
 * @brief [en] The rule's output.
 * @brief [zh] 规则输出。
 */
struct CoolOut {
    CoolLevel level = CoolLevel::Coldest;
    std::int16_t setpoint_c = 2;
    Certainty certainty = Certainty::Fallback;
};

/**
 * @brief [en] The refrigerator rule pack, an uncalibrated example.
 * @brief [zh] 冰箱规则包，示例，未标定。
 */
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
    static constexpr std::int16_t kNormalC = 4; // the FDA/USDA refrigerator ceiling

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
            // produce takes the cold but not the freeze, so a hot room moves it one step colder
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

    /**
     * @brief [en] Conservative means the coldest step: cold-chain safety comes before how the food tastes.
     * @brief [zh] 保守 = 最冷档：冷链安全优先于口感。
     */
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

/**
 * @brief [en] The refrigerator Bayesian pack, an uncalibrated example: a uniform prior with the coldest step at index 0, which is what makes it the conservative answer.
 * @brief [zh] 冰箱贝叶斯包，示例，未标定；均匀先验，「最冷」排第 0，这就是它保守的原因。
 */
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
