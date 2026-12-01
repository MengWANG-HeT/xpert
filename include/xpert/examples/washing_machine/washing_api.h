#pragma once

/**
 * @brief xpert 洗衣机域规则引擎的 C11 ABI（域专用扁平结构）。
 *
 * 面向非 C++ 主控 / 脚本 / 第三方固件；返回的中文字符串为静态字面量（零拷贝）。
 *
 * @since 0.1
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
