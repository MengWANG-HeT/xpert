#pragma once

/**
 * @ingroup group_examples
 * @file rule_pack.hpp
 *
 * @brief [en] Washing rule pack: a line-for-line port of the frozen reference, in six stages.
 * @brief [zh] 洗衣机规则包：定稿参考实现的逐行等价移植，六个阶段顺序固定。
 * @warning [en] `WashingRulePack` declares none of the `HasRuleSurface` members, so `xpert_rule_shape` and `xpert_rule_decide` answer `XPERT_ERR_RANGE` for every request; `xpert_washing_evaluate` is its only entry point.
 * @warning [zh] `WashingRulePack` 没有声明任何一个 `HasRuleSurface` 成员，于是 `xpert_rule_shape` 与 `xpert_rule_decide` 对任何请求都返回 `XPERT_ERR_RANGE`；它唯一的入口是 `xpert_washing_evaluate`。
 * @note [en] The only `RulePackList` entry with no `BayesPackList` counterpart, and the only manifest id without the _rule suffix.
 * @note [zh] `RulePackList` 里唯一没有 `BayesPackList` 对应项的条目，也是唯一不带 _rule 后缀的 manifest id。
 * @since 0.1.0
 */

#include <cstdint>

#include <etl/expected.h>

#include "xpert/core/decision.hpp"
#include "xpert/core/error.hpp"
#include "xpert/core/names.hpp"
#include "xpert/core/observation.hpp"
#include "xpert/engine/rule/rule.hpp"
#include "xpert/examples/washing_machine/types.hpp"
#include "xpert/pack/manifest.hpp"

namespace xpert::examples::washing_machine {

// ---------------------------------------------------------------------------
// Thresholds and numeric constants (S-5: every threshold is named)
// ---------------------------------------------------------------------------

namespace limits {
inline constexpr float kDryWeightLimitG = 9000.0f; // the total dry-weight gate
inline constexpr float kLoadTierLowG = 3000.0f;    // a load-tier boundary
inline constexpr float kLoadTierHighG = 6000.0f;   // a load-tier boundary

inline constexpr std::int16_t kTemp20 = 20;
inline constexpr std::int16_t kTemp30 = 30;
inline constexpr std::int16_t kTemp40 = 40;

inline constexpr std::int16_t kSpin400 = 400;
inline constexpr std::int16_t kSpin600 = 600;
inline constexpr std::int16_t kSpin800 = 800;
inline constexpr std::int16_t kSpin1000 = 1000;
inline constexpr std::int16_t kSpin1200 = 1200;

inline constexpr std::int16_t kRinseCount = 2;

// Stage durations, in minutes
inline constexpr std::int16_t kMin5 = 5;
inline constexpr std::int16_t kMin6 = 6;
inline constexpr std::int16_t kMin7 = 7;
inline constexpr std::int16_t kMin8 = 8;
inline constexpr std::int16_t kMin9 = 9;
inline constexpr std::int16_t kMin10 = 10;
inline constexpr std::int16_t kMin11 = 11;
inline constexpr std::int16_t kMin12 = 12;
inline constexpr std::int16_t kMin24 = 24;
inline constexpr std::int16_t kMin25 = 25;
inline constexpr std::int16_t kMin29 = 29;
inline constexpr std::int16_t kMin30 = 30;
inline constexpr std::int16_t kMin31 = 31;
inline constexpr std::int16_t kMin32 = 32;
inline constexpr std::int16_t kMin34 = 34;
inline constexpr std::int16_t kMin37 = 37;

// Total programme durations, in minutes
inline constexpr std::int16_t kMin50 = 50;
inline constexpr std::int16_t kMin52 = 52;
inline constexpr std::int16_t kMin53 = 53;
inline constexpr std::int16_t kMin58 = 58;
inline constexpr std::int16_t kMin75 = 75;
inline constexpr std::int16_t kMin85 = 85;
inline constexpr std::int16_t kMin97 = 97;

// FLT_MAX, safe in a freestanding build because it avoids the hosted <cfloat> and <limits>
// headers. It is used only to decide finiteness.
inline constexpr float kFloatMax = 3.402823466e38F;
} // namespace limits

/**
 * @brief [en] Decide finiteness, safe in a freestanding build and equivalent to `std::isfinite`: NaN and ±Inf are refused.
 * @brief [zh] 有限性判断，freestanding 安全，等价 std::isfinite：拒绝 NaN 与 ±Inf。
 */
inline bool is_finite(float x) noexcept {
    // NaN compares false against everything, ±Inf falls outside the closed interval and is refused,
    // and ±FLT_MAX sits inside it and is accepted.
    return x >= -limits::kFloatMax && x <= limits::kFloatMax;
}

// ---------------------------------------------------------------------------
// Messages, one of the five parts, as static literals. Their Chinese text is the vocabulary the
// domain answers in, so it is data rather than prose.
// ---------------------------------------------------------------------------

namespace messages {
inline constexpr Name kRetryEmpty = "请至少添加一件衣物后再提交。";
inline constexpr Name kRetryWeight = "衣物重量读取失败，请重新放置衣物后再提交。";
inline constexpr Name kRetryFields = "请重新选择对应衣物信息后再提交。";
inline constexpr Name kReloadPrompt =
    "总干重超过9kg上限，请取出部分衣物后重新放入；系统将重新读取每件衣物重量并重新判断总干重";
inline constexpr Name kSplitSoil = "轻污与重污衣物不能共同评估，请物理拆分后重新提交。";
inline constexpr Name kSplitLint = "掉绒衣物与吸绒衣物不能共同洗涤，请物理拆分后重新提交。";
inline constexpr Name kSplitContamination = "可见呕吐物或排泄物污染需单独装载后重新提交。";
inline constexpr Name kSplitTemperature = "系统派生的最高水洗温度不兼容，请物理拆分后重新提交。";
inline constexpr Name kProgramDaily = "日常洗";
inline constexpr Name kProgramHeavy = "重污洗";
inline constexpr Name kProgramWool = "羊毛洗";
inline constexpr Name kProgramDenim = "深色牛仔洗";
inline constexpr Name kProgramGentle = "轻柔洗";
inline constexpr Name kProgramProtect = "保护洗";
inline constexpr Name kUnrecommended = "未推荐";
inline constexpr Name kAmbientWater = "常温/冷水";
} // namespace messages

// ---------------------------------------------------------------------------
// The programme catalogue: eight programmes, frozen
// ---------------------------------------------------------------------------

namespace {

constexpr ProgramStages make_stages(bool soak, std::int16_t s, std::int16_t m, std::int16_t r1, std::int16_t r2,
                                    std::int16_t f) {
    ProgramStages out;
    out.has_steam_soak = soak;
    out.steam_soak_min = s;
    out.main_wash_min = m;
    out.first_rinse_min = r1;
    out.softener_rinse_min = r2;
    out.final_spin_min = f;
    return out;
}

constexpr Program make_program(Name n, std::int16_t t, bool ambient, std::int16_t spin, std::int16_t dur,
                               std::int16_t rinse, ProgramStages st) {
    Program out;
    out.name = n;
    out.temperature_c = t;
    out.ambient_water = ambient;
    out.spin_rpm = spin;
    out.wash_duration_min = dur;
    out.rinse_count = rinse;
    out.stages = st;
    return out;
}

} // namespace

constexpr Program program_entry(ProgramId id) {
    using namespace limits;
    switch (id) {
    case ProgramId::Daily:
        return make_program(messages::kProgramDaily, kTemp30, false, kSpin800, kMin58, kRinseCount,
                            make_stages(false, 0, kMin32, kMin10, kMin5, kMin11));
    case ProgramId::Heavy:
        return make_program(messages::kProgramHeavy, kTemp40, false, kSpin800, kMin97, kRinseCount,
                            make_stages(true, kMin30, kMin37, kMin12, kMin7, kMin11));
    case ProgramId::Wool:
        return make_program(messages::kProgramWool, kTemp30, false, kSpin600, kMin52, kRinseCount,
                            make_stages(false, 0, kMin32, kMin9, kMin5, kMin6));
    case ProgramId::Denim:
        return make_program(messages::kProgramDenim, 0, true, kSpin800, kMin50, kRinseCount,
                            make_stages(false, 0, kMin29, kMin9, kMin5, kMin7));
    case ProgramId::Gentle:
        return make_program(messages::kProgramGentle, kTemp30, false, kSpin800, kMin75, kRinseCount,
                            make_stages(true, kMin30, kMin24, kMin9, kMin5, kMin7));
    case ProgramId::ProtectLow:
        return make_program(messages::kProgramProtect, kTemp20, false, kSpin400, kMin53, kRinseCount,
                            make_stages(false, 0, kMin31, kMin9, kMin5, kMin8));
    case ProgramId::ProtectMedium:
        return make_program(messages::kProgramProtect, kTemp30, false, kSpin600, kMin75, kRinseCount,
                            make_stages(true, kMin30, kMin24, kMin9, kMin5, kMin7));
    case ProgramId::ProtectHigh:
        return make_program(messages::kProgramProtect, kTemp40, false, kSpin600, kMin85, kRinseCount,
                            make_stages(true, kMin30, kMin34, kMin9, kMin5, kMin7));
    default:
        return Program{};
    }
}

// ---------------------------------------------------------------------------
// The rule pack: the five parts plus `evaluate`
// ---------------------------------------------------------------------------

struct WashingRulePack {
    // The five parts, as compile-time marker types; the data itself lives in the limits and
    // messages namespaces
    struct Vocabulary {};
    struct Derivation {};
    struct Policy {};
    struct ThresholdRoles {};
    struct Messages {};

    using Request = WashRequest;
    using Result = WashResult;

    // --- derivation ---

    static DerivedGarment derive(const Garment& item) {
        DerivedGarment d;
        d.visible_contamination = is_visible_contamination(item.stain_type);
        d.gentle_action = true;

        if ((item.materials & kLeatherOrFur) != 0) {
            d.risk_detected = true;
            d.has_max_c = true;
            d.care_wash_max_c = limits::kTemp20;
        } else if (((item.materials & kIndeterminateMaterials) != 0) ||
                   ((item.constructions & kIndeterminateConstructions) != 0)) {
            d.indeterminate = true;
            d.has_max_c = false;
        } else if (is_restrictive_fill(item.bulk_or_fill) || is_special_category(item.category)) {
            d.has_max_c = true;
            d.care_wash_max_c = limits::kTemp20;
        } else if ((item.materials & kProtect20Materials) != 0) {
            d.risk_detected = true;
            d.has_max_c = true;
            d.care_wash_max_c = limits::kTemp20;
        } else if (((item.materials & kProtect30Materials) != 0) ||
                   ((item.special_finish & kConstrainedFinishes) != 0)) {
            d.has_max_c = true;
            d.care_wash_max_c = limits::kTemp30;
        } else if ((item.constructions & kGentleConstructions) != 0) {
            d.has_max_c = true;
            d.care_wash_max_c = limits::kTemp30;
        } else if (item.materials == kWool) {
            d.has_max_c = true;
            d.care_wash_max_c = limits::kTemp30;
        } else if (is_denim(item)) {
            d.has_max_c = true;
            d.care_wash_max_c = limits::kTemp30;
        } else if (is_ordinary_candidate(item)) {
            d.gentle_action = false;
            d.has_max_c = true;
            d.care_wash_max_c = (item.soil_level == SoilLevel::Heavy) ? limits::kTemp40 : limits::kTemp30;
        } else {
            d.indeterminate = true;
            d.has_max_c = false;
        }
        return d;
    }

    static bool is_ordinary_candidate(const Garment& item) {
        const bool materials_ordinary = (item.materials & ~kOrdinaryMaterials) == 0;
        const bool no_restrictive_fill =
            (item.bulk_or_fill == BulkOrFill::None) || (item.bulk_or_fill == BulkOrFill::Normal);
        const bool no_special_finish = item.special_finish == 0;
        const bool ordinary_construction = item.constructions == kOrdinary;
        const bool towel_construction = (item.category == GarmentCategory::Towel) &&
                                        ((item.materials & ~kCottonOrLinen) == 0) && (item.constructions == kTerry);
        return materials_ordinary && no_restrictive_fill && no_special_finish &&
               (ordinary_construction || towel_construction);
    }

    static bool is_denim(const Garment& item) {
        return item.category == GarmentCategory::Denim || (item.constructions & kDenimConstruction) != 0;
    }

    // --- splitting ---

    static SplitReasonMask find_split(const WashRequest& req, const DerivedGarment* derived) {
        SplitReasonMask reasons = 0;

        bool has_light = false;
        bool has_heavy = false;
        for (std::uint8_t i = 0; i < req.item_count; ++i) {
            has_light = has_light || (req.items[i].soil_level == SoilLevel::Light);
            has_heavy = has_heavy || (req.items[i].soil_level == SoilLevel::Heavy);
        }
        if (has_light && has_heavy) {
            reasons |= kSoilConflict;
        }

        bool has_giver = false;
        bool has_taker = false;
        for (std::uint8_t i = 0; i < req.item_count; ++i) {
            has_giver = has_giver || (req.items[i].lint_giver == TriState::Yes);
            has_taker = has_taker || (req.items[i].lint_taker == TriState::Yes);
        }
        if (has_giver && has_taker) {
            // the Python semantics: the shedding item and the absorbing one must be different items
            // (giver_item is not taker_item)
            bool distinct = false;
            for (std::uint8_t i = 0; i < req.item_count && !distinct; ++i) {
                if (req.items[i].lint_giver != TriState::Yes) {
                    continue;
                }
                for (std::uint8_t j = 0; j < req.item_count; ++j) {
                    if (i != j && req.items[j].lint_taker == TriState::Yes) {
                        distinct = true;
                        break;
                    }
                }
            }
            if (distinct) {
                reasons |= kLintConflict;
            }
        }

        bool has_visible = false;
        for (std::uint8_t i = 0; i < req.item_count; ++i) {
            has_visible = has_visible || derived[i].visible_contamination;
        }
        if (has_visible && req.item_count > 1) {
            reasons |= kVisibleContamination;
        }

        bool has_temperature = false;
        std::int16_t first_temp = 0;
        for (std::uint8_t i = 0; i < req.item_count; ++i) {
            if (derived[i].has_max_c) {
                if (!has_temperature) {
                    has_temperature = true;
                    first_temp = derived[i].care_wash_max_c;
                } else if (derived[i].care_wash_max_c != first_temp) {
                    reasons |= kTemperatureConflict;
                    break;
                }
            }
        }
        return reasons;
    }

    static int count_split_reasons(SplitReasonMask m) {
        int n = 0;
        if ((m & kSoilConflict) != 0) {
            ++n;
        }
        if ((m & kLintConflict) != 0) {
            ++n;
        }
        if ((m & kVisibleContamination) != 0) {
            ++n;
        }
        if ((m & kTemperatureConflict) != 0) {
            ++n;
        }
        return n;
    }

    // --- load tiers ---

    enum class LoadTier : std::uint8_t { Low, Medium, High };

    static LoadTier load_tier(float total_g) {
        if (total_g <= limits::kLoadTierLowG) {
            return LoadTier::Low;
        }
        if (total_g <= limits::kLoadTierHighG) {
            return LoadTier::Medium;
        }
        return LoadTier::High;
    }

    // --- routing ---

    static bool has_critical_unknown(const WashRequest& req) {
        if (req.item_count < 2) {
            return false;
        }
        for (std::uint8_t i = 0; i < req.item_count; ++i) {
            if (req.items[i].lint_giver == TriState::Unknown || req.items[i].lint_taker == TriState::Unknown) {
                return true;
            }
        }
        return false;
    }

    static bool has_restrictive_load(const WashRequest& req) {
        for (std::uint8_t i = 0; i < req.item_count; ++i) {
            if (is_restrictive_fill(req.items[i].bulk_or_fill) || is_special_category(req.items[i].category)) {
                return true;
            }
        }
        return false;
    }

    static bool any_risk_or_indeterminate(const DerivedGarment* d, std::uint8_t n) {
        for (std::uint8_t i = 0; i < n; ++i) {
            if (d[i].risk_detected || d[i].indeterminate) {
                return true;
            }
        }
        return false;
    }

    static bool is_wool_load(const WashRequest& req, const DerivedGarment* d) {
        for (std::uint8_t i = 0; i < req.item_count; ++i) {
            const bool pure_wool = req.items[i].materials == kWool;
            const bool gentle_ok = d[i].gentle_action && d[i].has_max_c && d[i].care_wash_max_c == limits::kTemp30;
            const bool no_finish = req.items[i].special_finish == 0;
            const bool plain_fill =
                (req.items[i].bulk_or_fill == BulkOrFill::None) || (req.items[i].bulk_or_fill == BulkOrFill::Normal);
            const bool clean = !d[i].visible_contamination;
            if (!(pure_wool && gentle_ok && no_finish && plain_fill && clean)) {
                return false;
            }
        }
        return true;
    }

    static bool is_denim_load(const WashRequest& req, const DerivedGarment* d) {
        if (req.color_strategy != ColorStrategy::Separate) {
            return false;
        }
        if (req.color_group != ColorGroup::Dark && req.color_group != ColorGroup::Vivid) {
            return false;
        }
        for (std::uint8_t i = 0; i < req.item_count; ++i) {
            const bool denim = is_denim(req.items[i]);
            const bool gentle_ok = d[i].gentle_action && d[i].has_max_c && d[i].care_wash_max_c == limits::kTemp30;
            const bool no_finish = req.items[i].special_finish == 0;
            const bool plain_fill =
                (req.items[i].bulk_or_fill == BulkOrFill::None) || (req.items[i].bulk_or_fill == BulkOrFill::Normal);
            const bool clean = !d[i].visible_contamination;
            if (!(denim && gentle_ok && no_finish && plain_fill && clean)) {
                return false;
            }
        }
        return true;
    }

    static constexpr MaterialMask kGentleExcludedMaterials =
        kWool | kCashmere | kSilk | kStretch | kViscose | kModal | kLyocell;

    static bool is_gentle_load(const WashRequest& req, const DerivedGarment* d) {
        for (std::uint8_t i = 0; i < req.item_count; ++i) {
            const bool gentle_ok = d[i].gentle_action && d[i].has_max_c && d[i].care_wash_max_c == limits::kTemp30;
            const bool not_excluded = (req.items[i].materials & kGentleExcludedMaterials) == 0;
            const bool not_denim = !is_denim(req.items[i]);
            const bool no_finish = req.items[i].special_finish == 0;
            const bool plain_fill =
                (req.items[i].bulk_or_fill == BulkOrFill::None) || (req.items[i].bulk_or_fill == BulkOrFill::Normal);
            const bool clean = !d[i].visible_contamination;
            if (!(gentle_ok && not_excluded && not_denim && no_finish && plain_fill && clean)) {
                return false;
            }
        }
        return true;
    }

    static bool is_general_load(const WashRequest& req, const DerivedGarment* d) {
        for (std::uint8_t i = 0; i < req.item_count; ++i) {
            const bool ordinary = is_ordinary_candidate(req.items[i]);
            const bool regular_action = !d[i].gentle_action;
            const bool safe = !d[i].risk_detected && !d[i].indeterminate;
            const bool clean = !d[i].visible_contamination;
            if (!(ordinary && regular_action && safe && clean)) {
                return false;
            }
        }
        return true;
    }

    static bool is_heavy_load(const WashRequest& req, const DerivedGarment* d) {
        for (std::uint8_t i = 0; i < req.item_count; ++i) {
            const bool cotton_or_linen = (req.items[i].materials & ~kCottonOrLinen) == 0;
            const bool ordinary_construction = req.items[i].constructions == kOrdinary;
            const bool heavy_soil = req.items[i].soil_level == SoilLevel::Heavy;
            const bool hot_ok = d[i].has_max_c && d[i].care_wash_max_c >= limits::kTemp40;
            if (!(cotton_or_linen && ordinary_construction && heavy_soil && hot_ok)) {
                return false;
            }
        }
        return true;
    }

    static bool is_daily_load(const WashRequest& req, const DerivedGarment* d) {
        for (std::uint8_t i = 0; i < req.item_count; ++i) {
            const bool light_or_medium =
                (req.items[i].soil_level == SoilLevel::Light) || (req.items[i].soil_level == SoilLevel::Medium);
            const bool warm_ok = d[i].has_max_c && d[i].care_wash_max_c >= limits::kTemp30;
            if (!(light_or_medium && warm_ok)) {
                return false;
            }
        }
        return true;
    }

    static bool is_protect_30_load(const WashRequest& req, const DerivedGarment* d) {
        for (std::uint8_t i = 0; i < req.item_count; ++i) {
            const bool max30 = d[i].has_max_c && d[i].care_wash_max_c == limits::kTemp30;
            const bool safe = !d[i].risk_detected && !d[i].indeterminate;
            if (!(max30 && safe)) {
                return false;
            }
        }
        return true;
    }

    static bool is_protect_40_load(const WashRequest& req, const DerivedGarment* d) {
        for (std::uint8_t i = 0; i < req.item_count; ++i) {
            const bool heavy_soil = req.items[i].soil_level == SoilLevel::Heavy;
            const bool not_cotton_or_linen = (req.items[i].materials & ~kCottonOrLinen) != 0;
            const bool hot_ok = d[i].has_max_c && d[i].care_wash_max_c >= limits::kTemp40;
            if (!(heavy_soil && not_cotton_or_linen && hot_ok)) {
                return false;
            }
        }
        return true;
    }

    static ProgramId select_program(const WashRequest& req, const DerivedGarment* d) {
        if (any_risk_or_indeterminate(d, req.item_count)) {
            return ProgramId::ProtectLow;
        }
        if (has_critical_unknown(req)) {
            return ProgramId::ProtectLow;
        }
        if (has_restrictive_load(req)) {
            return ProgramId::ProtectLow;
        }
        if (is_wool_load(req, d)) {
            return ProgramId::Wool;
        }
        if (is_denim_load(req, d)) {
            return ProgramId::Denim;
        }
        if (is_gentle_load(req, d)) {
            return ProgramId::Gentle;
        }
        if (is_general_load(req, d)) {
            if (is_heavy_load(req, d)) {
                return ProgramId::Heavy;
            }
            if (is_daily_load(req, d)) {
                return ProgramId::Daily;
            }
        }
        if (is_protect_30_load(req, d)) {
            return ProgramId::ProtectMedium;
        }
        if (is_protect_40_load(req, d)) {
            return ProgramId::ProtectHigh;
        }
        return ProgramId::ProtectLow;
    }

    // --- parsing the spin speed and the main-wash duration ---

    static std::int16_t spin_for_general_load(const WashRequest& req) {
        if (is_spin_1200_eligible(req)) {
            return limits::kSpin1200;
        }
        if (is_spin_1000_eligible(req)) {
            return limits::kSpin1000;
        }
        return limits::kSpin800;
    }

    static bool is_spin_1200_eligible(const WashRequest& req) {
        for (std::uint8_t i = 0; i < req.item_count; ++i) {
            const bool cotton_or_linen = (req.items[i].materials & ~kCottonOrLinen) == 0;
            const bool towel_or_sheet =
                (req.items[i].category == GarmentCategory::Towel) || (req.items[i].category == GarmentCategory::Sheet);
            const bool allowed_construction = (req.items[i].constructions & ~(kOrdinary | kTerry)) == 0;
            if (!(cotton_or_linen && towel_or_sheet && allowed_construction)) {
                return false;
            }
        }
        return true;
    }

    static bool is_spin_1000_eligible(const WashRequest& req) {
        for (std::uint8_t i = 0; i < req.item_count; ++i) {
            const bool cotton_or_linen = (req.items[i].materials & ~kCottonOrLinen) == 0;
            const bool ordinary_construction = req.items[i].constructions == kOrdinary;
            if (!(cotton_or_linen && ordinary_construction)) {
                return false;
            }
        }
        return true;
    }

    static Program resolve_program(ProgramId key, const WashRequest& req, LoadTier tier) {
        Program p = program_entry(key);
        if (key == ProgramId::Daily || key == ProgramId::Heavy) {
            std::int16_t main_min = 0;
            if (key == ProgramId::Daily) {
                main_min = (tier == LoadTier::Low)      ? limits::kMin25
                           : (tier == LoadTier::Medium) ? limits::kMin29
                                                        : limits::kMin32;
            } else {
                main_min = (tier == LoadTier::Low)      ? limits::kMin30
                           : (tier == LoadTier::Medium) ? limits::kMin34
                                                        : limits::kMin37;
            }
            p.stages.main_wash_min = main_min;
            p.spin_rpm = spin_for_general_load(req);
            p.wash_duration_min = p.stages.total_min();
        }
        return p;
    }

    // --- validation ---

    static bool weight_valid(float g) { return is_finite(g) && g > 0.0f; }

    static bool valid_category(GarmentCategory c) {
        return c >= GarmentCategory::Top && c <= GarmentCategory::OtherConfirm;
    }

    static bool valid_bulk_or_fill(BulkOrFill b) { return b >= BulkOrFill::None && b <= BulkOrFill::OtherFill; }

    static bool valid_soil_level(SoilLevel s) { return s >= SoilLevel::Light && s <= SoilLevel::Unknown; }

    static bool valid_tri_state(TriState t) { return t >= TriState::Yes && t <= TriState::Unknown; }

    static bool valid_color_group(ColorGroup g) { return g >= ColorGroup::White && g <= ColorGroup::Vivid; }

    static constexpr SpecialFinishMask kAllFinishes = kRainproof | kEasyCare | kFlameRetardant | kOtherFinish;

    static constexpr StainTypeMask kAllStains = kNoVisibleStain | kBioContamination;

    // --- the entry point ---

    static WashResult evaluate(const WashRequest& req) {
        WashResult out;

        // item_count is a writable field, so both the C ABI and a hand-built request can get past
        // parse. It is clamped once here to the array's real capacity: an out-of-range request gets
        // the conservative fallback and never reads past the end.
        if (req.item_count > kMaxLoadItems) {
            out.status = Status::RetryInput;
            out.retry_prompt = messages::kRetryFields;
            return out;
        }

        // validation runs before the 9 kg gate
        bool invalid = false;
        bool invalid_weight = false;
        if (req.item_count == 0) {
            out.status = Status::RetryInput;
            out.retry_prompt = messages::kRetryEmpty;
            return out;
        }
        if (req.color_strategy != ColorStrategy::Separate && req.color_strategy != ColorStrategy::Mixed) {
            invalid = true;
        } else if (req.color_strategy == ColorStrategy::Separate &&
                   (!req.has_color_group || !valid_color_group(req.color_group))) {
            invalid = true;
        } else if (req.color_strategy == ColorStrategy::Mixed && req.has_color_group) {
            invalid = true;
        }

        for (std::uint8_t i = 0; i < req.item_count; ++i) {
            const Garment& it = req.items[i];
            if (it.materials == 0 || (it.materials & ~kMaterialAll) != 0) {
                invalid = true;
            }
            if (!valid_category(it.category)) {
                invalid = true;
            }
            if (it.constructions == 0 || (it.constructions & ~kConstructionAll) != 0) {
                invalid = true;
            }
            if (!valid_bulk_or_fill(it.bulk_or_fill)) {
                invalid = true;
            }
            if ((it.special_finish & ~kAllFinishes) != 0) {
                invalid = true;
            }
            if (it.stain_type == 0 || (it.stain_type & ~kAllStains) != 0) {
                invalid = true;
            }
            if (!valid_soil_level(it.soil_level)) {
                invalid = true;
            }
            if (!valid_tri_state(it.lint_giver)) {
                invalid = true;
            }
            if (!valid_tri_state(it.lint_taker)) {
                invalid = true;
            }
            if (!weight_valid(it.dry_weight_g)) {
                invalid = true;
                invalid_weight = true;
            }
        }

        if (invalid) {
            out.status = Status::RetryInput;
            out.retry_prompt = invalid_weight ? messages::kRetryWeight : messages::kRetryFields;
            return out;
        }

        float total = 0.0f;
        for (std::uint8_t i = 0; i < req.item_count; ++i) {
            if (is_finite(req.items[i].dry_weight_g)) {
                total += req.items[i].dry_weight_g;
            }
        }
        if (total > limits::kDryWeightLimitG) {
            out.status = Status::ReloadReweigh;
            out.reload_prompt = messages::kReloadPrompt;
            return out;
        }

        DerivedGarment derived[kMaxLoadItems]{};
        for (std::uint8_t i = 0; i < req.item_count; ++i) {
            derived[i] = derive(req.items[i]);
        }

        SplitReasonMask reasons = find_split(req, derived);
        if (reasons != 0) {
            out.status = Status::SuggestSplit;
            out.split_reasons = reasons;
            out.split_reason_count = static_cast<std::uint8_t>(count_split_reasons(reasons));
            return out;
        }

        LoadTier tier = load_tier(total);
        ProgramId key = select_program(req, derived);
        Program final_program = resolve_program(key, req, tier);

        out.status = Status::Recommendable;
        out.program = key;
        out.program_name = final_program.name;
        out.temperature_c = final_program.temperature_c;
        out.ambient_water = final_program.ambient_water;
        out.has_temperature = true;
        out.spin_rpm = final_program.spin_rpm;
        out.has_spin = true;
        out.wash_duration_min = final_program.wash_duration_min;
        out.has_duration = true;
        out.rinse_count = final_program.rinse_count;
        out.has_rinse = true;
        out.has_stages = true;
        out.stages = final_program.stages;
        return out;
    }

    // --- the ExpertSystem adapter, which is what RuleEngine<WashingRulePack> uses ---

    static Expected<WashRequest> parse(const Observation& obs) {
        WashRequest req;
        const Modal<Value>* m = obs.get("item_count");
        if (m != nullptr && m->is_observed() && m->value().kind == Value::Kind::Int) {
            const std::int64_t raw = m->value().as_int;
            // items[] has only kMaxLoadItems slots while item_count is a uint8_t, so truncating
            // would let 40 pass the check and then read past the end. Out of range is a refusal,
            // not a truncation.
            if (raw < 0 || raw > static_cast<std::int64_t>(kMaxLoadItems)) {
                return fail(XPERT_ERR_RANGE);
            }
            req.item_count = static_cast<std::uint8_t>(raw);
        }
        return req;
    }

    /**
     * @brief [en] Write the domain's result into the output vocabulary fields; return `XPERT_ERR_RANGE` when they do not fit.
     * @brief [zh] 把域结果写成输出词表字段；装不下时返回 `XPERT_ERR_RANGE`。
     *
     * @note [en] Check before writing: the `out.size() + 1`-th field is a failure rather than "drop it and return as usual". A write that happens before the check makes the check an after-the-fact account of what already went wrong.
     * @note [zh] 先查后写：第 `out.size() + 1` 个字段是失败，而不是「丢弃后照常返回」。越界写在检查之前发生的话，检查就只是事后记账。
     */
    static Expected<std::size_t> write_decision(const WashResult& r, const etl::span<FieldValue>& out) {
        const std::size_t needed = 1; // the status field
        if (out.size() < needed) {
            return fail(XPERT_ERR_RANGE);
        }
        out[0] = make_status_field(r);
        return needed;
    }

    // Standards, thresholds, claims and provenance, the single source of truth; all static literals.
    static constexpr StandardRef kStandards[] = {
        {"iec60730-1:2022", "IEC 60730-1:2022 Annex H (software classification)"},
        {"iec60335-1", "IEC 60335-1 (household appliance safety)"},
    };
    static constexpr ThresholdDecl kThresholds[] = {
        {"total_dry_weight_limit_g", "Safety", false},  // 9000 g
        {"load_tier_boundary_g", "Engineering", false}, // 3000 / 6000
        {"soil_index_boundary", "Preference", true},    // 30 and 70, learnable
    };
    static constexpr ClaimDecl kClaims[] = {
        {"rule parity 5000 committed cases, 0 mismatches", "test_package/resources/parity_cases.sample.csv",
         "a reversed rule mutation must be caught by parity"},
        {"bayes golden KAT", "test_package/resources/kat/bayes_kat/", "every value matches the golden sample"},
    };
    static constexpr SourceRef kSources[] = {
        {"washing_machine_expert", "model_knowledge", "washing rule reference (Python)", "", "", "", "", "high"},
    };

    static PackManifest manifest() {
        PackManifest m;
        m.id = "washing_machine";
        m.version = "0.1.0";
        m.safety_class = SafetyClass::ClassA;
        m.fidelity = Fidelity::Frozen;
        m.validity = ModelValidity::Reference;
        m.thresholds = etl::span<const ThresholdDecl>(kThresholds);
        m.claims = etl::span<const ClaimDecl>(kClaims);
        m.standards = etl::span<const StandardRef>(kStandards);
        m.sources = etl::span<const SourceRef>(kSources);
        return m;
    }

  private:
    static FieldValue make_status_field(const WashResult& r) {
        FieldValue fv;
        fv.field = "recommendation_status";
        fv.origin = Origin::Supported;
        fv.certainty = Certainty::Deterministic;
        switch (r.status) {
        case Status::Recommendable:
            fv.value = Value::text("可推荐");
            break;
        case Status::SuggestSplit:
            fv.value = Value::text("建议拆分");
            break;
        case Status::ReloadReweigh:
            fv.value = Value::text("需要重新装载称重");
            break;
        case Status::RetryInput:
            fv.value = Value::text("需要重新输入");
            break;
        }
        return fv;
    }
};

} // namespace xpert::examples::washing_machine
