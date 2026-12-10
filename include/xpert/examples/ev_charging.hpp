#pragma once

/**
 * @ingroup group_examples
 * @file ev_charging.hpp
 *
 * @brief [en] EV charging: charge level and window choose trickle, standard, fast or defer.
 * @brief [zh] 电动车充电域：电量与时间窗决定慢充、标准、快充或延后。
 * @warning [en] `kDailyCeiling` is declared and never read, and `ChargeOut::target_soc` is set by its initialiser alone, so nothing enforces a daily ceiling and every result reports 80 — including the fallback whose comment advertises that 80.
 * @warning [zh] `kDailyCeiling` 只是声明，从未被读取；`ChargeOut::target_soc` 也只由初始化器决定。于是没有任何东西在执行日常上限，每个结果都报 80，包括注释里写着「慢充 / 80%」的那条回退。
 * @note [en] `Soc::High` defers before the short-window branch is reached, so a battery already inside the daily band is never fast-charged even when the window is short; only the two lower charge levels reach `Plan::Fast`.
 * @note [zh] `Soc::High` 在时间窗分支之前就延后，于是已经落在日常区间内的电池即使窗口很短也不会快充；只有较低的两档电量才会走到 `Plan::Fast`。
 * @since 0.1.0
 */

#include <cstddef>
#include <cstdint>

#include "xpert/core/decision.hpp"
#include "xpert/pack/manifest.hpp"
#include "xpert/pack/uniform_model.hpp"

namespace xpert::examples::ev_charging {

inline constexpr StandardRef kStandards[] = {
    {"iec61851-1:2017", "IEC 61851-1:2017 (electric vehicle conductive charging system)"},
    {"iso15118-1:2019", "ISO 15118-1:2019 (vehicle to grid communication interface)"},
};
inline constexpr ClaimDecl kRuleClaims[] = {
    {"conservative fallback", "test_package/test/unit/f2_batch3_test.cpp", "任一维度 Unknown 时必须慢充"},
    {"no fast charging above the daily band", "test_package/test/unit/f2_batch3_test.cpp",
     "剩余电量处于高位时不得快充"},
};
inline constexpr ClaimDecl kBayesClaims[] = {
    {"uniform prior fallback", "test_package/test/unit/f2_batch3_test.cpp", "均匀先验下 argmax 必须取慢充"},
};
inline constexpr SourceRef kSources[] = {
    {"ev-dot-speeds", "standard_summary", "Charger types and speeds (US Department of Transportation)",
     "https://www.transportation.gov/rural/ev/toolkit/ev-basics/charging-speeds", "2026-12-04",
     "美国政府公开网页；只存链接与 ≤2 句摘要，不存档正文",
     "AC Level 1/2 与 DCFC 的功率与时长；「接近满电时充电变慢以保护电池」；快充到 80% 后继续行程更省时", "high"},
    {"ev-daily-band", "vendor_manual", "EV battery charging best practices (consumer charging guide)",
     "https://www.energysage.com/ev-charging/ev-charging-best-practices/", "2026-12-04",
     "商业网页；只摘录 20–80% 日常区间与「减少频繁直流快充」两句，不复制正文",
     "日常使用宜把电量保持在约 20–80%，并把直流快充留给出行日", "medium"},
    {"ev-assumption", "model_knowledge", "conservative-fallback schema (uncalibrated)", "", "", "",
     "assumption: Unknown → 慢充；80% 上限、三档电量与三种窗口为示例常量，非整车或充电桩标定", "low"},
};

/** 到达时的剩余电量（档，不是精确百分比）。 */
enum class Soc : std::uint8_t { Low, Medium, High, Unknown };

/** 可用充电窗口。Unavailable 是「确实没有时间」，不是 Unknown。 */
enum class Window : std::uint8_t { Overnight, Short, Unavailable, Unknown };

/** 充电方案。 */
enum class Plan : std::uint8_t { Trickle, Standard, Fast, Defer };

/** 规则输出。 */
struct ChargeOut {
    Plan plan = Plan::Trickle;
    std::uint8_t target_soc = 80;
    Certainty certainty = Certainty::Fallback;
};

/** EV 充电规则包（示例，未标定）。 */
struct EvChargingRulePack {
    struct Vocabulary {};
    struct Derivation {};
    struct Policy {};
    struct ThresholdRoles {};
    struct Messages {};

    struct Input {
        Soc soc = Soc::Unknown;
        Window window = Window::Unknown;
    };
    using Output = ChargeOut;

    static constexpr std::size_t kSocCount = 4;
    static constexpr std::size_t kWindowCount = 4;

    /** 日常区间的上沿：来源建议把 100% 留给出行日。 */
    static constexpr std::uint8_t kDailyCeiling = 80;

    static Output evaluate(const Input& in) {
        ChargeOut o;
        if (in.soc == Soc::Unknown || in.window == Window::Unknown) {
            return o; // 慢充 / 80% / Fallback
        }
        o.certainty = Certainty::Deterministic;
        if (in.window == Window::Unavailable) {
            o.plan = Plan::Defer;
            return o;
        }
        if (in.soc == Soc::High) {
            o.plan = Plan::Defer; // 已在日常区间上沿，没有理由再充
            return o;
        }
        if (in.window == Window::Short) {
            o.plan = Plan::Fast; // 时间不够，才用大电流
            return o;
        }
        o.plan = Plan::Standard;
        return o;
    }

    static std::size_t input_case_count() { return kSocCount * kWindowCount; }

    static Input input_case(std::size_t i) {
        Input in;
        in.soc = static_cast<Soc>(i % kSocCount);
        in.window = static_cast<Window>((i / kSocCount) % kWindowCount);
        return in;
    }

    static etl::span<const std::size_t> input_dim_sizes() {
        static const std::size_t dims[] = {kSocCount, kWindowCount};
        return etl::span<const std::size_t>(dims);
    }

    static etl::span<const Name> output_labels() {
        static constexpr Name labels[] = {"trickle", "standard", "fast", "defer"};
        return etl::span<const Name>(labels);
    }

    static Name output_label(const Output& o) {
        switch (o.plan) {
        case Plan::Trickle:
            return "trickle";
        case Plan::Standard:
            return "standard";
        case Plan::Fast:
            return "fast";
        default:
            return "defer";
        }
    }

    static bool input_is_unknown(const Input& in) { return in.soc == Soc::Unknown || in.window == Window::Unknown; }

    /** 保守 = 慢充到日常上沿：不会把人丢在路上，也不会用大电流伤电池。 */
    static bool is_conservative(const Output& o) { return o.plan == Plan::Trickle; }

    static PackManifest manifest() {
        PackManifest m;
        m.id = "ev_charging_rule";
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

/** EV 充电贝叶斯包（示例，未标定）：均匀先验，「慢充」排第 0（保守索引）。 */
struct EvChargingBayesPack {
    struct Attributes {};
    struct ConditionSchema {};
    struct Support {};
    struct Gate {};
    struct Constraints {};
    struct TopologyOrder {};
    struct Shared {};

    static bayes::Model make_uniform_model() {
        return pack::UniformModelBuilder("ev-charging-uniform-v1")
            .add_condition("soc", "soc", {"low", "medium", "high", "unknown"})
            .add_condition("window", "window", {"overnight", "short", "unavailable", "unknown"})
            .add_categorical("plan", {"trickle", "standard", "fast", "defer"})
            .finish();
    }

    static PackManifest manifest() {
        PackManifest m;
        m.id = "ev_charging_bayes";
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

} // namespace xpert::examples::ev_charging
