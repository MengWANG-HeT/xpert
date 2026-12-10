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
    {"conservative fallback", "test_package/test/unit/f2_batch3_test.cpp",
     "any dimension that is Unknown must trickle charge"},
    {"no fast charging above the daily band", "test_package/test/unit/f2_batch3_test.cpp",
     "a high state of charge must not fast charge"},
};
inline constexpr ClaimDecl kBayesClaims[] = {
    {"uniform prior fallback", "test_package/test/unit/f2_batch3_test.cpp",
     "under a uniform prior the argmax must land on trickle charging"},
};
inline constexpr SourceRef kSources[] = {
    {"ev-dot-speeds", "standard_summary", "Charger types and speeds (US Department of Transportation)",
     "https://www.transportation.gov/rural/ev/toolkit/ev-basics/charging-speeds", "2026-12-04",
     "a US government public web page; only the link and a summary of at most two sentences are kept, "
     "no body text archived",
     "the power and duration of AC Level 1/2 and DCFC; that charging slows near full to protect the "
     "battery; that fast charging to 80% then continuing the trip saves time",
     "high"},
    {"ev-daily-band", "vendor_manual", "EV battery charging best practices (consumer charging guide)",
     "https://www.energysage.com/ev-charging/ev-charging-best-practices/", "2026-12-04",
     "a vendor web page; only the 20-80% daily band and the advice to cut frequent DC fast charging are "
     "excerpted, no body text copied",
     "keep the charge between about 20% and 80% day to day and save DC fast charging for travel days", "medium"},
    {"ev-assumption", "model_knowledge", "conservative-fallback schema (uncalibrated)", "", "", "",
     "assumption: Unknown means trickle charging; the 80% ceiling, the charge steps and the three windows "
     "are example constants, calibrated against neither a vehicle nor a charger",
     "low"},
};

/**
 * @brief [en] The state of charge on arrival, as a step rather than an exact percentage.
 * @brief [zh] 到达时的剩余电量，档，不是精确百分比。
 */
enum class Soc : std::uint8_t { Low, Medium, High, Unknown };

/**
 * @brief [en] The charging window available. Unavailable means there genuinely is no time, which is not the same as Unknown.
 * @brief [zh] 可用充电窗口。Unavailable 是「确实没有时间」，不是 Unknown。
 */
enum class Window : std::uint8_t { Overnight, Short, Unavailable, Unknown };

/**
 * @brief [en] The charging plan.
 * @brief [zh] 充电方案。
 */
enum class Plan : std::uint8_t { Trickle, Standard, Fast, Defer };

/**
 * @brief [en] The rule's output.
 * @brief [zh] 规则输出。
 */
struct ChargeOut {
    Plan plan = Plan::Trickle;
    std::uint8_t target_soc = 80;
    Certainty certainty = Certainty::Fallback;
};

/**
 * @brief [en] The EV charging rule pack, an uncalibrated example.
 * @brief [zh] EV 充电规则包，示例，未标定。
 */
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

    /**
     * @brief [en] The top of the daily band; the sources keep a full charge for travel days.
     * @brief [zh] 日常区间的上沿；来源建议把满电留给出行日。
     */
    static constexpr std::uint8_t kDailyCeiling = 80;

    static Output evaluate(const Input& in) {
        ChargeOut o;
        if (in.soc == Soc::Unknown || in.window == Window::Unknown) {
            return o; // trickle charging, 80%, a fallback answer
        }
        o.certainty = Certainty::Deterministic;
        if (in.window == Window::Unavailable) {
            o.plan = Plan::Defer;
            return o;
        }
        if (in.soc == Soc::High) {
            o.plan = Plan::Defer; // already at the top of the daily band, so there is nothing to charge for
            return o;
        }
        if (in.window == Window::Short) {
            o.plan = Plan::Fast; // a high current is used only because the time is not there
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

    /**
     * @brief [en] Conservative means trickling to the daily ceiling: it does not strand anyone, and it does not wear the battery with a high current.
     * @brief [zh] 保守 = 慢充到日常上沿：既不会把人丢在路上，也不会用大电流伤电池。
     */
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

/**
 * @brief [en] The EV charging Bayesian pack, an uncalibrated example: a uniform prior with trickle charging at index 0, which is what makes it the conservative answer.
 * @brief [zh] EV 充电贝叶斯包，示例，未标定；均匀先验，「慢充」排第 0，这就是它保守的原因。
 */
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
