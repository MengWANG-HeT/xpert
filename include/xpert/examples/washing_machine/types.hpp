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
 * @since 0.1.0
 */

#include <cstddef>
#include <cstdint>

#include "xpert/core/decision.hpp"
#include "xpert/core/names.hpp"
#include "xpert/examples/washing_machine/washing_api.h"
#include "xpert/pack/manifest.hpp"

namespace xpert::examples::washing_machine {

/**
 * @brief [en] The ceiling on one load.
 * @brief [zh] 单次装载上限。
 *
 * @warning [en] Its only source is `XPERT_WASHING_MAX_ITEMS` in the C ABI: the C side declares `items[]` with it and range-checks the input against it, so the C++ side must declare `WashRequest::items[]` with the same value. A literal here would let a limit change that looks harmless at the check write past the end of a frozen ABI.
 * @warning [zh] 唯一来源是 C ABI 的 `XPERT_WASHING_MAX_ITEMS`：C 侧用它声明 `items[]` 与做入参范围检查，C++ 侧必须用同一个值声明 `WashRequest::items[]`，否则「检查守宏、写入填字面量」会让一次看似良性的上限调整就能把越界写进冻结的 ABI。
 */
inline constexpr std::size_t kMaxLoadItems = XPERT_WASHING_MAX_ITEMS;

// ---------------------------------------------------------------------------
// The vocabulary: bitsets and enums, one to one with the Python frozensets
// ---------------------------------------------------------------------------

/**
 * @brief [en] The eighteen materials, bits 0 to 17.
 * @brief [zh] 十八种材质，位 0..17。
 */
enum MaterialBit : std::uint32_t {
    kCotton = 1u << 0,             // cotton
    kLinen = 1u << 1,              // linen
    kWool = 1u << 2,               // wool
    kCashmere = 1u << 3,           // cashmere
    kSilk = 1u << 4,               // silk
    kViscose = 1u << 5,            // viscose or rayon
    kModal = 1u << 6,              // modal
    kLyocell = 1u << 7,            // lyocell or Tencel
    kPolyester = 1u << 8,          // polyester
    kNylon = 1u << 9,              // nylon or polyamide
    kAcrylic = 1u << 10,           // acrylic
    kStretch = 1u << 11,           // stretch fabric
    kNaturalLeather = 1u << 12,    // natural leather
    kArtificialLeather = 1u << 13, // artificial leather
    kNaturalFur = 1u << 14,        // natural fur
    kArtificialFur = 1u << 15,     // artificial fur
    kOtherSpecial = 1u << 16,      // another special material
    kUnknownMaterial = 1u << 17    // the composition is unknown
};

using MaterialMask = std::uint32_t;

inline constexpr MaterialMask kMaterialAll = (1u << 18) - 1;

/**
 * @brief [en] The twelve constructions, bits 0 to 11.
 * @brief [zh] 十二种构造，位 0..11。
 */
enum ConstructionBit : std::uint16_t {
    kOrdinary = 1u << 0,              // ordinary, nothing special about how it looks
    kKnit = 1u << 1,                  // knit
    kDenimConstruction = 1u << 2,     // denim
    kTerry = 1u << 3,                 // terry or towelling
    kFlannel = 1u << 4,               // flannel
    kLace = 1u << 5,                  // lace, or anything that snags easily
    kCorduroy = 1u << 6,              // corduroy
    kVelvet = 1u << 7,                // velvet
    kDecorated = 1u << 8,             // visibly decorated
    kCompressed = 1u << 9,            // compressed or tightly fitted
    kOtherConstruction = 1u << 10,    // another special construction
    kUncertainConstruction = 1u << 11 // not certain
};

using ConstructionMask = std::uint32_t;

inline constexpr ConstructionMask kConstructionAll = (1u << 12) - 1;

/**
 * @brief [en] The four special finishes, bits 0 to 3.
 * @brief [zh] 四种特殊功能，位 0..3。
 */
enum SpecialFinishBit : std::uint8_t {
    kRainproof = 1u << 0,      // a rain shell or a technical outer jacket
    kEasyCare = 1u << 1,       // non-iron or easy care
    kFlameRetardant = 1u << 2, // flame retardant
    kOtherFinish = 1u << 3     // another finish
};

using SpecialFinishMask = std::uint32_t;

/**
 * @brief [en] The two stain categories, bits 0 to 1.
 * @brief [zh] 两种污渍类别，位 0..1。
 */
enum StainTypeBit : std::uint8_t {
    kNoVisibleStain = 1u << 0,  // no visible special stain
    kBioContamination = 1u << 1 // vomit or excrement
};

using StainTypeMask = std::uint32_t;

inline constexpr StainTypeMask kStainDefault = kNoVisibleStain;

/**
 * @brief [en] The four soil levels.
 * @brief [zh] 四种污渍程度。
 */
enum class SoilLevel : std::uint8_t {
    Light,  // light soil
    Medium, // medium soil
    Heavy,  // heavy soil
    Unknown // unknown
};

/**
 * @brief [en] Three states: yes, no, unknown.
 * @brief [zh] 三态：是 / 否 / 未知。
 */
enum class TriState : std::uint8_t { Yes, No, Unknown };

/**
 * @brief [en] The colour strategy: wash colours separately, or wash them together.
 * @brief [zh] 颜色策略：分色洗 / 混色洗。
 */
enum class ColorStrategy : std::uint8_t {
    Separate, // wash the colours separately
    Mixed     // wash them together
};

/**
 * @brief [en] The colour group: white, light, dark, vivid.
 * @brief [zh] 颜色组：白 / 浅 / 深 / 鲜艳。
 */
enum class ColorGroup : std::uint8_t { White, Light, Dark, Vivid };

/**
 * @brief [en] The nineteen garment categories.
 * @brief [zh] 十九种衣物品类。
 */
enum class GarmentCategory : std::uint8_t {
    Top,         // an everyday top
    Pants,       // trousers
    Shirt,       // a shirt
    Knitwear,    // knitwear
    Underwear,   // next to the skin
    Socks,       // socks
    Pajamas,     // pyjamas
    Children,    // childrenswear
    Sportswear,  // sportswear
    Coat,        // a coat
    Denim,       // denim
    WoolGarment, // a wool garment
    DownJacket,  // a down jacket
    Sheet,       // sheets and pillowcases
    DuvetCover,  // a duvet cover
    Quilt,       // a quilt
    Towel,       // a towel
    LargeOther,  // something else, and large
    OtherConfirm // something else, to be confirmed
};

/**
 * @brief [en] The seven kinds of bulk and filling.
 * @brief [zh] 七种填充与厚重程度。
 */
enum class BulkOrFill : std::uint8_t {
    None,          // no filling
    Normal,        // ordinary
    Heavy,         // heavy and large
    DownFill,      // filled with down
    FeatherFill,   // filled with feathers
    PolyesterFill, // filled with polyester
    OtherFill      // another filling
};

/**
 * @brief [en] The eight programmes.
 * @brief [zh] 八种程序。
 */
enum class ProgramId : std::uint8_t { None, Daily, Heavy, Wool, Denim, Gentle, ProtectLow, ProtectMedium, ProtectHigh };

/**
 * @brief [en] The four answer states.
 * @brief [zh] 四种输出状态。
 *
 * @note [en] The label each one answers is the domain's output vocabulary and stays Chinese: `可推荐`, `建议拆分`, `需要重新装载称重` and `需要重新输入`, in this order. `rule_pack.hpp` writes them with `Value::text` and the tests assert on them, so they are data rather than prose.
 * @note [zh] 每一档应答的标签属于该域的输出词表，保持中文：依次为 `可推荐`、`建议拆分`、`需要重新装载称重`、`需要重新输入`。它们由 `rule_pack.hpp` 用 `Value::text` 写出，测试按字面量断言，因此是数据而不是散文。
 */
enum class Status : std::uint8_t {
    Recommendable, // answers the first label above
    SuggestSplit,  // answers the second
    ReloadReweigh, // answers the third
    RetryInput     // answers the fourth
};

/**
 * @brief [en] The split-reason bits. The order is fixed: soil conflict, then lint conflict, then visible contamination, then temperature conflict.
 * @brief [zh] 拆分原因位。顺序固定：轻/重污 → 掉绒/吸绒 → 可见污染 → 温度不兼容。
 */
enum SplitReasonBit : std::uint8_t {
    kSoilConflict = 1u << 0,
    kLintConflict = 1u << 1,
    kVisibleContamination = 1u << 2,
    kTemperatureConflict = 1u << 3
};

using SplitReasonMask = std::uint8_t;

// ---------------------------------------------------------------------------
// Derived frozensets, as bitset constants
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
// The five stages and the programme catalogue
// ---------------------------------------------------------------------------

/**
 * @brief [en] The five stage durations of a programme, whose sum is `total_min`, which equals the programme's `wash_duration_min`.
 * @brief [zh] 程序五阶段的时长；各项之和即 total_min，等于该程序的 wash_duration_min。
 */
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

/**
 * @brief [en] One entry in the programme catalogue, which holds eight programmes and is frozen.
 * @brief [zh] 程序目录项；目录共八项，已冻结。
 */
struct Program {
    Name name{}; // the Chinese name
    std::int16_t temperature_c = 0;
    bool ambient_water = false; // true means ambient or cold water, which is the denim case
    std::int16_t spin_rpm = 0;
    std::int16_t wash_duration_min = 0;
    std::int16_t rinse_count = 0;
    ProgramStages stages{};
};

// ---------------------------------------------------------------------------
// The structs
// ---------------------------------------------------------------------------

/**
 * @brief [en] One garment.
 * @brief [zh] 一件衣物。
 */
struct Garment {
    MaterialMask materials = 0;
    GarmentCategory category = GarmentCategory::OtherConfirm;
    float dry_weight_g = 0.0f; // NaN means missing, the reference's None
    SoilLevel soil_level = SoilLevel::Unknown;
    TriState lint_giver = TriState::Unknown;
    TriState lint_taker = TriState::Unknown;
    ConstructionMask constructions = 0;
    BulkOrFill bulk_or_fill = BulkOrFill::None;
    SpecialFinishMask special_finish = 0;
    StainTypeMask stain_type = kStainDefault;
};

/**
 * @brief [en] One load request.
 * @brief [zh] 一次装载请求。
 */
struct WashRequest {
    std::uint8_t item_count = 0;
    Garment items[kMaxLoadItems]{};
    ColorStrategy color_strategy = ColorStrategy::Mixed;
    bool has_color_group = false;
    ColorGroup color_group = ColorGroup::White;
};

/**
 * @brief [en] The derived per-garment care fields.
 * @brief [zh] 派生的每件衣物护理字段。
 *
 * @note [en] Three of them read a value the Python parity reference spells in Chinese: `water_wash_risk` is `未发现已知风险` when nothing was found, `无法判定` when the answer cannot be determined, and `care_mechanical_action` is `轻柔` for a gentle action. Those strings are that reference's vocabulary, so they are recorded here rather than translated.
 * @note [zh] 其中三个字段读的是 Python parity 参考实现里的中文取值：`water_wash_risk` 在未发现风险时为 `未发现已知风险`，无法判定时为 `无法判定`；`care_mechanical_action` 在轻柔处理时为 `轻柔`。那些字符串是参考实现的词表，因此在此记录而不翻译。
 */
struct DerivedGarment {
    bool risk_detected = false; // water_wash_risk reports something; the clean value is above
    bool indeterminate = false; // water_wash_risk reached the undecidable value above
    bool has_max_c = false;
    std::int16_t care_wash_max_c = 0;
    bool gentle_action = true; // care_mechanical_action is the gentle value above
    bool visible_contamination = false;
};

/**
 * @brief [en] The decision, which is the domain's output and may leave a field unassigned.
 * @brief [zh] 决策结果，即域级输出，允许某些字段偏赋值。
 */
struct WashResult {
    Status status = Status::RetryInput;
    ProgramId program = ProgramId::None;
    Name program_name{}; // the Chinese name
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
