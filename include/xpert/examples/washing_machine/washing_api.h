#pragma once

/**
 * @ingroup group_examples
 * @file washing_api.h
 *
 * @brief [en] The washing domain's C11 ABI: three flat structs and one entry point.
 * @brief [zh] 洗衣机域的 C11 ABI：三个扁平结构体与一个入口。
 * @warning [en] `xpert_washing_evaluate` returns `XPERT_OK`, `XPERT_ERR_NULL` or `XPERT_ERR_RANGE` in the same `int32_t` whose 0-3 range `out->status` spends on `Status`, so 1 is both `Status::SuggestSplit` and `XPERT_ERR_NULL`, and 2 is both `Status::ReloadReweigh` and `XPERT_ERR_RANGE`: read `out->status` for the recommendation, never the return value.
 * @warning [zh] `xpert_washing_evaluate` 返回的 `XPERT_OK` / `XPERT_ERR_NULL` / `XPERT_ERR_RANGE` 与 `out->status` 里的 `Status` 共用一个 0-3 区间：1 既是 `Status::SuggestSplit` 也是 `XPERT_ERR_NULL`，2 既是 `Status::ReloadReweigh` 也是 `XPERT_ERR_RANGE`；推荐结论只读 `out->status`，不要读返回值。
 * @warning [en] `temperature_c` is `-2` when nothing was recommended and `-1` when the answer is ambient water, so a single test for `< 0` cannot tell "no recommendation" from "cold wash"; only `program` and `program_name` separate the two.
 * @warning [zh] `temperature_c` 在未推荐时是 `-2`，推荐常温/冷水时是 `-1`，因此一个 `< 0` 的判断分不开「没推荐」与「冷水洗」；只有 `program` 与 `program_name` 能区分这两种情况。
 * @note [en] Every `const char *` member is borrowed: `program_name` is `std::string_view::data()` of a static literal, so it must not be freed, and no struct here carries a size field for a later revision.
 * @note [zh] 每个 `const char *` 成员都是借用：`program_name` 是静态字面量的 `std::string_view::data()`，不可释放；头文件里也没有任何结构体带 size 字段供后续版本扩展。
 * @since 0.1.0
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** 单件衣物的 C 表示（数值编码与词表索引一致）。 */
typedef struct xpert_washing_item {
    uint32_t materials;      /* 18 材质位集 */
    int32_t category;        /* 0..18 品类 */
    float dry_weight_g;      /* NaN = 缺失 */
    int32_t soil_level;      /* 0..3 */
    int32_t lint_giver;      /* 0..2 */
    int32_t lint_taker;      /* 0..2 */
    uint32_t constructions;  /* 12 构造位集 */
    int32_t bulk_or_fill;    /* 0..6 */
    uint32_t special_finish; /* 4 功能位集 */
    uint32_t stain_type;     /* 2 污渍位集 */
} xpert_washing_item_t;

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage): C ABI 无 constexpr，数组长度宏是 C 惯例
#define XPERT_WASHING_MAX_ITEMS 32

/** 一次装载请求。 */
typedef struct xpert_washing_request {
    uint32_t item_count;
    xpert_washing_item_t items[XPERT_WASHING_MAX_ITEMS];
    int32_t color_strategy; /* 0=分色洗, 1=混色洗 */
    int32_t color_group;    /* 0..3；-1=无 */
} xpert_washing_request_t;

/** 决策结果。 */
typedef struct xpert_washing_result {
    int32_t status;            /* 0=可推荐 1=建议拆分 2=重新装载称重 3=重新输入 */
    int32_t program;           /* 0..8 */
    const char *program_name;  /* 中文名（静态字面量） */
    int32_t temperature_c;     /* -2=未推荐 -1=常温/冷水，否则 20/30/40 */
    int32_t spin_rpm;          /* -1=未推荐 */
    int32_t wash_duration_min; /* -1=未推荐 */
    int32_t rinse_count;       /* -1=未推荐 */
    uint32_t split_reasons;    /* 拆分原因位集 */
    const char *retry_prompt;  /* nullptr=无 */
    const char *reload_prompt; /* nullptr=无 */
} xpert_washing_result_t;

/** 确定性规则评估；返回 XPERT_OK / XPERT_ERR_NULL / XPERT_ERR_RANGE。 */
int32_t xpert_washing_evaluate(const xpert_washing_request_t *req, xpert_washing_result_t *out);

#ifdef __cplusplus
}
#endif
