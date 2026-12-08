#pragma once

/**
 * @ingroup group_examples
 * @file types.hpp
 *
 * @brief [en] Washing vocabulary: four bitmask axes, thirteen enums and six structs.
 * @brief [zh] 洗衣机域词表：四条位集轴、十三个枚举与六个结构体。
 * @warning [en] `Garment::dry_weight_g` documents NaN as "missing", but `weight_valid` is `is_finite(g) && g > 0.0f`, so NaN, `0.0f` and every negative all read as missing: a default-constructed `Garment` can never supply a weight, and any request built from one falls to a retry.
 * @warning [zh] `Garment::dry_weight_g` 把 NaN 记作「缺失」，而 `weight_valid` 是 `is_finite(g) && g > 0.0f`，于是 NaN、`0.0f` 与所有负值都算缺失：默认构造的 `Garment` 永远给不出重量，任何由它拼出的请求都会落到重填。
 * @note [en] Only two axes have a whole-set mask, `kMaterialAll` and `kConstructionAll`; both are `uint32_t` although `ConstructionBit` is `uint16_t` and the finish and stain enums are `uint8_t`.
 * @note [zh] 只有两条轴有全集掩码：`kMaterialAll` 与 `kConstructionAll`；二者都是 `uint32_t`，而 `ConstructionBit` 是 `uint16_t`，后处理与污渍枚举是 `uint8_t`。
 * @since 0.1
 */

#include <cstddef>
#include <cstdint>

#include "xpert/core/decision.hpp"
#include "xpert/core/names.hpp"
#include "xpert/examples/washing_machine/washing_api.h"
#include "xpert/pack/manifest.hpp"

namespace xpert::examples::washing_machine {

/**
 * @brief 单次装载上限。
 *
 * 唯一来源是 C ABI 的 `XPERT_WASHING_MAX_ITEMS`：C 侧用它声明 `items[]` 与做入参范围检查，
 * C++ 侧必须用同一个值声明 `WashRequest::items[]`，否则「检查守宏、写入填字面量」会让
 * 一次看似良性的上限调整直接把越界写进冻结 ABI（I19）。
 */
inline constexpr std::size_t kMaxLoadItems = XPERT_WASHING_MAX_ITEMS;

// ---------------------------------------------------------------------------
// 词表：位集 / 枚举（与 Python frozenset 一一对应）
// ---------------------------------------------------------------------------

/** 18 种材质（位 0..17）。 */
enum MaterialBit : std::uint32_t {
    kCotton = 1u << 0,             // 棉
    kLinen = 1u << 1,              // 麻
    kWool = 1u << 2,               // 羊毛
    kCashmere = 1u << 3,           // 羊绒
    kSilk = 1u << 4,               // 丝绸
    kViscose = 1u << 5,            // 粘胶或人造丝
    kModal = 1u << 6,              // 莫代尔
    kLyocell = 1u << 7,            // 莱赛尔或天丝
    kPolyester = 1u << 8,          // 聚酯纤维
    kNylon = 1u << 9,              // 尼龙或聚酰胺
    kAcrylic = 1u << 10,           // 腈纶
    kStretch = 1u << 11,           // 弹力面料
    kNaturalLeather = 1u << 12,    // 天然皮革
    kArtificialLeather = 1u << 13, // 人工皮革
    kNaturalFur = 1u << 14,        // 天然毛皮
    kArtificialFur = 1u << 15,     // 人造毛皮
    kOtherSpecial = 1u << 16,      // 其他特殊材料
    kUnknownMaterial = 1u << 17    // 成分未知
};

using MaterialMask = std::uint32_t;

inline constexpr MaterialMask kMaterialAll = (1u << 18) - 1;

/** 12 种构造（位 0..11）。 */
enum ConstructionBit : std::uint16_t {
    kOrdinary = 1u << 0,              // 普通无特殊外观
    kKnit = 1u << 1,                  // 针织
    kDenimConstruction = 1u << 2,     // 牛仔布
    kTerry = 1u << 3,                 // 毛圈布或毛巾布
    kFlannel = 1u << 4,               // 法兰绒
    kLace = 1u << 5,                  // 蕾丝或易勾丝
    kCorduroy = 1u << 6,              // 灯芯绒
    kVelvet = 1u << 7,                // 天鹅绒
    kDecorated = 1u << 8,             // 明显装饰
    kCompressed = 1u << 9,            // 压缩或紧身结构
    kOtherConstruction = 1u << 10,    // 其他特殊构造
    kUncertainConstruction = 1u << 11 // 不确定
};

using ConstructionMask = std::uint32_t;

inline constexpr ConstructionMask kConstructionAll = (1u << 12) - 1;

/** 4 种特殊功能（位 0..3）。 */
enum SpecialFinishBit : std::uint8_t {
    kRainproof = 1u << 0,      // 防雨功能外套/冲锋衣
    kEasyCare = 1u << 1,       // 免烫或易护理
    kFlameRetardant = 1u << 2, // 阻燃
    kOtherFinish = 1u << 3     // 其它
};

using SpecialFinishMask = std::uint32_t;

/** 2 种污渍类别（位 0..1）。 */
enum StainTypeBit : std::uint8_t {
    kNoVisibleStain = 1u << 0,  // 无可见特殊污渍
    kBioContamination = 1u << 1 // 呕吐物或排泄物污染
};

using StainTypeMask = std::uint32_t;

inline constexpr StainTypeMask kStainDefault = kNoVisibleStain;

/** 4 种污渍程度。 */
enum class SoilLevel : std::uint8_t {
    Light,  // 轻污
    Medium, // 中污
    Heavy,  // 重污
    Unknown // 未知
};

/** 三态：是 / 否 / 未知。 */
enum class TriState : std::uint8_t { Yes, No, Unknown };

/** 颜色策略：分色洗 / 混色洗。 */
enum class ColorStrategy : std::uint8_t {
    Separate, // 分色洗
    Mixed     // 混色洗
};

/** 颜色组：白 / 浅 / 深 / 鲜艳。 */
enum class ColorGroup : std::uint8_t { White, Light, Dark, Vivid };

/** 19 种衣物品类。 */
enum class GarmentCategory : std::uint8_t {
    Top,         // 日常上衣
    Pants,       // 裤装
    Shirt,       // 衬衫
    Knitwear,    // 针织衫
    Underwear,   // 贴身衣物
    Socks,       // 袜类
    Pajamas,     // 睡衣
    Children,    // 儿童衣物
    Sportswear,  // 运动服
    Coat,        // 外套
    Denim,       // 牛仔衣物
    WoolGarment, // 羊毛衣物
    DownJacket,  // 羽绒服
    Sheet,       // 床单枕套
    DuvetCover,  // 被套
    Quilt,       // 被子
    Towel,       // 毛巾
    LargeOther,  // 大件其他
    OtherConfirm // 其他待确认
};

/** 7 种填充/厚重。 */
enum class BulkOrFill : std::uint8_t {
    None,          // 无填充
    Normal,        // 普通
    Heavy,         // 厚重大件
    DownFill,      // 羽绒填充
    FeatherFill,   // 羽毛填充
    PolyesterFill, // 聚酯纤维填充
    OtherFill      // 其他填充
};

/** 8 种程序。 */
enum class ProgramId : std::uint8_t { None, Daily, Heavy, Wool, Denim, Gentle, ProtectLow, ProtectMedium, ProtectHigh };

/** 4 种输出状态。 */
enum class Status : std::uint8_t {
    Recommendable, // 可推荐
    SuggestSplit,  // 建议拆分
    ReloadReweigh, // 需要重新装载称重
    RetryInput     // 需要重新输入
};

/** 拆分原因位（顺序固定：轻/重污 → 掉绒/吸绒 → 可见污染 → 温度不兼容）。 */
enum SplitReasonBit : std::uint8_t {
    kSoilConflict = 1u << 0,
    kLintConflict = 1u << 1,
    kVisibleContamination = 1u << 2,
    kTemperatureConflict = 1u << 3
};

using SplitReasonMask = std::uint8_t;

// ---------------------------------------------------------------------------
// 派生 frozenset（位集常量）
// ---------------------------------------------------------------------------

inline constexpr MaterialMask kOrdinaryMaterials = kCotton | kLinen | kPolyester | kNylon | kAcrylic;
inline constexpr MaterialMask kCottonOrLinen = kCotton | kLinen;
inline constexpr MaterialMask kLeatherOrFur = kNaturalLeather | kArtificialLeather | kNaturalFur | kArtificialFur;
inline constexpr MaterialMask kIndeterminateMaterials = kCashmere | kSilk | kOtherSpecial | kUnknownMaterial;
inline constexpr MaterialMask kProtect20Materials = kViscose;
inline constexpr MaterialMask kProtect30Materials = kStretch | kModal | kLyocell;

inline constexpr ConstructionMask kGentleConstructions = kLace | kVelvet | kDecorated | kCompressed;
inline constexpr ConstructionMask kIndeterminateConstructions = kOtherConstruction | kUncertainConstruction;

inline constexpr bool is_restrictive_fill(BulkOrFill f) {
    return f == BulkOrFill::Heavy || f == BulkOrFill::DownFill || f == BulkOrFill::FeatherFill ||
           f == BulkOrFill::PolyesterFill || f == BulkOrFill::OtherFill;
}

inline constexpr SpecialFinishMask kConstrainedFinishes = kRainproof | kEasyCare | kFlameRetardant;

inline constexpr bool is_special_category(GarmentCategory c) {
    return c == GarmentCategory::Quilt || c == GarmentCategory::LargeOther;
}

inline constexpr bool is_visible_contamination(StainTypeMask stains) { return (stains & kBioContamination) != 0; }

// ---------------------------------------------------------------------------
// 五阶段 / 程序目录
// ---------------------------------------------------------------------------

/** 程序五阶段时长（total_min == wash_duration_min）。 */
struct ProgramStages {
    bool has_steam_soak = false;
    std::int16_t steam_soak_min = 0;
    std::int16_t main_wash_min = 0;
    std::int16_t first_rinse_min = 0;
    std::int16_t softener_rinse_min = 0;
    std::int16_t final_spin_min = 0;

    [[nodiscard]] std::int16_t total_min() const {
        return static_cast<std::int16_t>(steam_soak_min + main_wash_min + first_rinse_min + softener_rinse_min +
                                         final_spin_min);
    }
};

/** 程序目录项（8 程序冻结）。 */
struct Program {
    Name name{}; // 中文名
    std::int16_t temperature_c = 0;
    bool ambient_water = false; // true = 常温/冷水（牛仔）
    std::int16_t spin_rpm = 0;
    std::int16_t wash_duration_min = 0;
    std::int16_t rinse_count = 0;
    ProgramStages stages{};
};

// ---------------------------------------------------------------------------
// 结构体
// ---------------------------------------------------------------------------

/** 一件衣物。 */
struct Garment {
    MaterialMask materials = 0;
    GarmentCategory category = GarmentCategory::OtherConfirm;
    float dry_weight_g = 0.0f; // NaN = 缺失（None）
    SoilLevel soil_level = SoilLevel::Unknown;
    TriState lint_giver = TriState::Unknown;
    TriState lint_taker = TriState::Unknown;
    ConstructionMask constructions = 0;
    BulkOrFill bulk_or_fill = BulkOrFill::None;
    SpecialFinishMask special_finish = 0;
    StainTypeMask stain_type = kStainDefault;
};

/** 一次装载请求。 */
struct WashRequest {
    std::uint8_t item_count = 0;
    Garment items[kMaxLoadItems]{};
    ColorStrategy color_strategy = ColorStrategy::Mixed;
    bool has_color_group = false;
    ColorGroup color_group = ColorGroup::White;
};

/** 派生衣物（每件护理字段）。 */
struct DerivedGarment {
    bool risk_detected = false; // water_wash_risk != 未发现已知风险
    bool indeterminate = false; // water_wash_risk == 无法判定
    bool has_max_c = false;
    std::int16_t care_wash_max_c = 0;
    bool gentle_action = true; // care_mechanical_action == 轻柔
    bool visible_contamination = false;
};

/** 决策结果（域级输出偏赋值）。 */
struct WashResult {
    Status status = Status::RetryInput;
    ProgramId program = ProgramId::None;
    Name program_name{}; // 中文名
    std::int16_t temperature_c = 0;
    bool ambient_water = false;
    bool has_temperature = false;
    std::int16_t spin_rpm = 0;
    bool has_spin = false;
    std::int16_t wash_duration_min = 0;
    bool has_duration = false;
    std::int16_t rinse_count = 0;
    bool has_rinse = false;
    SplitReasonMask split_reasons = 0;
    std::uint8_t split_reason_count = 0;
    Name retry_prompt{};
    Name reload_prompt{};
    bool has_stages = false;
    ProgramStages stages{};
};

} // namespace xpert::examples::washing_machine
