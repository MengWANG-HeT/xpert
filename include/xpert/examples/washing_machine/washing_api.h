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
 * @note [en] `status` is an index into four Chinese labels -- `可推荐`, `建议拆分`, `需要重新装载称重`, `需要重新输入` -- which `rule_pack.hpp` writes into `recommendation_status` with `Value::text`. They are the domain's answer vocabulary, so they stay Chinese; this note is where the mapping is written down.
 * @note [zh] `status` 是四个中文标签的下标：`可推荐`、`建议拆分`、`需要重新装载称重`、`需要重新输入`；`rule_pack.hpp` 用 `Value::text` 把它们写进 `recommendation_status`。它们属于该域的应答词表，因此保持中文，映射关系记在这里。
 * @note [en] Every `const char *` member is borrowed: `program_name` is `std::string_view::data()` of a static literal, so it must not be freed, and no struct here carries a size field for a later revision.
 * @note [zh] 每个 `const char *` 成员都是借用：`program_name` 是静态字面量的 `std::string_view::data()`，不可释放；头文件里也没有任何结构体带 size 字段供后续版本扩展。
 * @since 0.1.0
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief [en] One garment as C sees it, with numeric codes that are the vocabulary's own indices.
 * @brief [zh] 单件衣物的 C 表示，数值编码与词表索引一致。
 */
typedef struct xpert_washing_item {
    uint32_t materials;      /* the eighteen material bits */
    int32_t category;        /* 0..18, the garment category */
    float dry_weight_g;      /* NaN means missing */
    int32_t soil_level;      /* 0..3 */
    int32_t lint_giver;      /* 0..2 */
    int32_t lint_taker;      /* 0..2 */
    uint32_t constructions;  /* the twelve construction bits */
    int32_t bulk_or_fill;    /* 0..6 */
    uint32_t special_finish; /* the four finish bits */
    uint32_t stain_type;     /* the two stain bits */
} xpert_washing_item_t;

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage): C has no constexpr and this is an array bound
#define XPERT_WASHING_MAX_ITEMS 32

/**
 * @brief [en] One load request.
 * @brief [zh] 一次装载请求。
 */
typedef struct xpert_washing_request {
    uint32_t item_count;
    xpert_washing_item_t items[XPERT_WASHING_MAX_ITEMS];
    int32_t color_strategy; /* 0 = wash colours separately, 1 = wash them together */
    int32_t color_group;    /* 0..3, or -1 for none */
} xpert_washing_request_t;

/**
 * @brief [en] The decision.
 * @brief [zh] 决策结果。
 */
typedef struct xpert_washing_result {
    int32_t status;            /* 0..3; the answer labels are Chinese, see the note below */
    int32_t program;           /* 0..8 */
    const char *program_name;  /* the Chinese name, a static literal */
    int32_t temperature_c;     /* -2 = nothing recommended, -1 = ambient or cold, else 20/30/40 */
    int32_t spin_rpm;          /* -1 = nothing recommended */
    int32_t wash_duration_min; /* -1 = nothing recommended */
    int32_t rinse_count;       /* -1 = nothing recommended */
    uint32_t split_reasons;    /* the split-reason bits */
    const char *retry_prompt;  /* nullptr means there is none */
    const char *reload_prompt; /* nullptr means there is none */
} xpert_washing_result_t;

/**
 * @brief [en] The deterministic rule evaluation. It returns `XPERT_OK`, `XPERT_ERR_NULL` or `XPERT_ERR_RANGE`.
 * @brief [zh] 确定性规则评估。返回 XPERT_OK / XPERT_ERR_NULL / XPERT_ERR_RANGE。
 */
int32_t xpert_washing_evaluate(const xpert_washing_request_t *req, xpert_washing_result_t *out);

#ifdef __cplusplus
}
#endif
