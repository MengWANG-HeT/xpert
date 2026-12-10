#pragma once

/**
 * @ingroup group_examples
 * @file hvac_mode.hpp
 *
 * @brief [en] HVAC: three comfort modes with a fan fallback, each carrying speed and setpoint.
 * @brief [zh] 空调域：三种模式加送风兜底，各带风速与设定温度。
 * @warning [en] `output_labels()` orders the modes `cool`, `heat`, `dry`, `fan` while the Bayesian categorical lists them `fan`, `cool`, `heat`, `dry`, so one argmax index names a different mode in each half and comparing the two by index pairs `cool` with `fan`.
 * @warning [zh] `output_labels()` 的顺序是 `cool`、`heat`、`dry`、`fan`，贝叶斯 categorical 的顺序是 `fan`、`cool`、`heat`、`dry`，同一个 argmax 下标在两半指向不同模式，按下标对照就会把 `cool` 与 `fan` 当成同一个。
 * @warning [en] The `mode` condition declares five values including `unknown`, but the categorical declares four, so no inference here can return `unknown` and observing it can only move the other four.
 * @warning [zh] `mode` 条件声明了包含 `unknown` 的五个取值，而 categorical 只有四个，于是这里的推断永远返回不了 `unknown`，观测到它时只能去推动另外四个。
 * @note [en] `HvacOut` defaults to `fan` at `Low` speed with no setpoint, which is exactly what `is_conservative` asks for, so a default-constructed result is already the conservative answer.
 * @note [zh] `HvacOut` 默认就是 `fan` + `Low` + 无设定温度，正好是 `is_conservative` 要的组合，因此默认构造的结果已经是保守答案。
 * @since 0.1.0
 */

#include <cstddef>
#include <cstdint>

#include "xpert/core/decision.hpp"
#include "xpert/pack/manifest.hpp"
#include "xpert/pack/uniform_model.hpp"

namespace xpert::examples::hvac_mode {

inline constexpr StandardRef kStandards[] = {
    {"iec60730-1:2022", "IEC 60730-1:2022 Annex H (software classification)"},
    {"iec60335-2-40", "IEC 60335-2-40 (electrical heat pumps and air conditioners)"},
};
inline constexpr ClaimDecl kRuleClaims[] = {
    {"conservative fallback", "test_package/test/unit/f2_batch2_test.cpp",
     "任一维度 Unknown 时必须回退送风且不给设定温度"},
};
inline constexpr ClaimDecl kBayesClaims[] = {
    {"uniform prior fallback", "test_package/test/unit/f2_batch2_test.cpp", "均匀先验下 argmax 必须取送风"},
};
inline constexpr SourceRef kSources[] = {
    {"hvac-efficiency-guide", "vendor_manual", "Air conditioner modes explained (industry retailer guide)",
     "https://www.ozaironline.com.au/blogs/guides/air-conditioner-modes-explained", "2026-12-04",
     "公开网页；只摘录模式语义与推荐温度区间，不复制正文",
     "五种模式的语义（cool/heat/fan/dry/auto）与 24–26 °C 制冷区间", "medium"},
    {"hvac-energy-settings", "vendor_manual", "How do I set my air conditioner to use less energy (installer guide)",
     "https://australianenergyupgrades.com.au/support-centre/hvac/ac-energy-efficiency-settings/", "2026-12-04",
     "公开网页；只摘录温度区间", "制冷 24–26 °C、制热 18–20 °C 的区间依据", "medium"},
    {"hvac-assumption", "model_knowledge", "conservative-fallback schema (uncalibrated)", "", "", "",
     "assumption: Unknown → 送风 + 低风速 + 无设定温度；风速分档与除湿档位为示例常量，非标定", "low"},
};

/** 模式。Unknown 在末位，便于阅读；判定不依赖枚举顺序。 */
enum class Mode : std::uint8_t { Cool, Heat, Dry, Fan, Unknown };

/** 室温（相对舒适，不是绝对温标）。 */
enum class RoomTemp : std::uint8_t { Hot, Comfortable, Cold, Unknown };

/** 风速。 */
enum class FanSpeed : std::uint8_t { Low, Medium, High };

/** 规则输出。 */
struct HvacOut {
    Mode mode = Mode::Fan;
    FanSpeed fan = FanSpeed::Low;
    std::int16_t setpoint_c = 0;
    bool has_setpoint = false;
    Certainty certainty = Certainty::Fallback;
};

/** 空调规则包（示例，未标定）。 */
struct HvacRulePack {
    struct Vocabulary {};
    struct Derivation {};
    struct Policy {};
    struct ThresholdRoles {};
    struct Messages {};

    struct Input {
        Mode mode = Mode::Unknown;
        RoomTemp room = RoomTemp::Unknown;
    };
    using Output = HvacOut;

    static constexpr std::size_t kModeCount = 5;
    static constexpr std::size_t kRoomCount = 4;

    /** 制冷设定 24–26 °C、制热 20 °C：取自所引区间，且不做下限以外的激进设置。 */
    static constexpr std::int16_t kCoolHot = 24;
    static constexpr std::int16_t kCoolMild = 26;
    static constexpr std::int16_t kHeat = 20;

    static Output evaluate(const Input& in) {
        HvacOut o;
        if (in.mode == Mode::Unknown || in.room == RoomTemp::Unknown) {
            return o; // 送风 + 低风速 + 无设定温度 + Fallback
        }
        o.certainty = Certainty::Deterministic;
        switch (in.mode) {
        case Mode::Cool:
            if (in.room == RoomTemp::Cold) {
                o.mode = Mode::Fan; // 已经够凉，不再降温
                break;
            }
            o.mode = Mode::Cool;
            o.fan = in.room == RoomTemp::Hot ? FanSpeed::Medium : FanSpeed::Low;
            o.setpoint_c = in.room == RoomTemp::Hot ? kCoolHot : kCoolMild;
            o.has_setpoint = true;
            break;
        case Mode::Heat:
            if (in.room == RoomTemp::Hot) {
                o.mode = Mode::Fan; // 已经够暖，不再加热
                break;
            }
            o.mode = Mode::Heat;
            o.fan = in.room == RoomTemp::Cold ? FanSpeed::Medium : FanSpeed::Low;
            o.setpoint_c = kHeat;
            o.has_setpoint = true;
            break;
        case Mode::Dry:
            if (in.room == RoomTemp::Cold) {
                o.mode = Mode::Fan; // 除湿会继续降温，冷房间里不用
                break;
            }
            o.mode = Mode::Dry;
            o.setpoint_c = kCoolMild;
            o.has_setpoint = true;
            break;
        default: // Fan
            o.mode = Mode::Fan;
            o.fan = in.room == RoomTemp::Hot ? FanSpeed::Medium : FanSpeed::Low;
            break;
        }
        return o;
    }

    static std::size_t input_case_count() { return kModeCount * kRoomCount; }

    static Input input_case(std::size_t i) {
        Input in;
        in.mode = static_cast<Mode>(i % kModeCount);
        in.room = static_cast<RoomTemp>((i / kModeCount) % kRoomCount);
        return in;
    }

    static etl::span<const std::size_t> input_dim_sizes() {
        static const std::size_t dims[] = {kModeCount, kRoomCount};
        return etl::span<const std::size_t>(dims);
    }

    static etl::span<const Name> output_labels() {
        static constexpr Name labels[] = {"cool", "heat", "dry", "fan"};
        return etl::span<const Name>(labels);
    }

    static Name output_label(const Output& o) {
        switch (o.mode) {
        case Mode::Cool:
            return "cool";
        case Mode::Heat:
            return "heat";
        case Mode::Dry:
            return "dry";
        default:
            return "fan";
        }
    }

    static bool input_is_unknown(const Input& in) { return in.mode == Mode::Unknown || in.room == RoomTemp::Unknown; }

    /** 保守 = 只送风、低风速、不给设定温度：不主动改变房间状态。 */
    static bool is_conservative(const Output& o) {
        return o.mode == Mode::Fan && o.fan == FanSpeed::Low && !o.has_setpoint;
    }

    static PackManifest manifest() {
        PackManifest m;
        m.id = "hvac_mode_rule";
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

/** 空调贝叶斯包（示例，未标定）：均匀先验，「送风」排第 0（保守索引）。 */
struct HvacBayesPack {
    struct Attributes {};
    struct ConditionSchema {};
    struct Support {};
    struct Gate {};
    struct Constraints {};
    struct TopologyOrder {};
    struct Shared {};

    static bayes::Model make_uniform_model() {
        return pack::UniformModelBuilder("hvac-uniform-v1")
            .add_condition("mode", "mode", {"cool", "heat", "dry", "fan", "unknown"})
            .add_condition("room_temp", "room_temp", {"hot", "comfortable", "cold", "unknown"})
            .add_categorical("mode", {"fan", "cool", "heat", "dry"})
            .finish();
    }

    static PackManifest manifest() {
        PackManifest m;
        m.id = "hvac_mode_bayes";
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

} // namespace xpert::examples::hvac_mode
