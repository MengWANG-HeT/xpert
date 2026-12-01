// 规则引擎 KAT 冻结向量（rule_k1：12 组，覆盖全部 8 种程序选择 + 4 种 status）。
// 每组校验 status/program/temperature/spin/duration/rinse 六元组。
// 由 emit_rule_kat.py 从 Python oracle 烘焙，与目标编译同一份常量，勿手改。

#pragma once

#include <cstdint>

struct RuleKatItem {
    uint32_t materials;
    uint8_t category;
    float dry_weight_g; /* 0.0f/0.0f = NaN（缺失） */
    uint8_t soil_level;
    uint8_t lint_giver;
    uint8_t lint_taker;
    uint32_t constructions;
    uint8_t bulk_or_fill;
    uint32_t special_finish;
    uint32_t stain_type;
};

struct RuleKatCase {
    uint8_t item_count; /* 0/1/2 */
    RuleKatItem items[2];
    uint8_t color_strategy; /* 0=分色洗, 1=混色洗 */
    int8_t color_group;     /* -1=无 */
    // 期望输出
    uint8_t status;
    uint8_t program;
    int16_t temperature_c; /* -2=未推荐, -1=常温 */
    int16_t spin_rpm;
    int16_t wash_duration_min;
    int16_t rinse_count;
};

static const RuleKatCase kRuleKatCases[] = {

    {1, {{1u, 0, 1000.0f, 0, 1, 1, 1u, 0, 0u, 1u}, {0u, 0, 0.0f, 0, 1, 1, 0u, 0, 0u, 0u}}, 1, -1, 0, 1, 30, 1000, 51, 2},
    {1, {{1u, 0, 1000.0f, 0, 1, 1, 1u, 0, 0u, 1u}, {0u, 0, 0.0f, 0, 1, 1, 0u, 0, 0u, 0u}}, 1, -1, 0, 1, 30, 1000, 51, 2},
    {1, {{1u, 10, 1000.0f, 0, 1, 1, 1u, 0, 0u, 1u}, {0u, 0, 0.0f, 0, 1, 1, 0u, 0, 0u, 0u}}, 1, -1, 0, 7, 30, 600, 75, 2},
    {1, {{1u, 15, 1000.0f, 0, 1, 1, 1u, 0, 0u, 1u}, {0u, 0, 0.0f, 0, 1, 1, 0u, 0, 0u, 0u}}, 1, -1, 0, 6, 20, 400, 53, 2},
    {1, {{1u, 0, 1000.0f, 2, 1, 1, 1u, 0, 0u, 1u}, {0u, 0, 0.0f, 0, 1, 1, 0u, 0, 0u, 0u}}, 1, -1, 0, 2, 40, 1000, 90, 2},
    {1, {{4u, 0, 1000.0f, 0, 1, 1, 1u, 0, 0u, 1u}, {0u, 0, 0.0f, 0, 1, 1, 0u, 0, 0u, 0u}}, 1, -1, 0, 3, 30, 600, 52, 2},
    {1, {{256u, 0, 1000.0f, 2, 1, 1, 1u, 0, 0u, 1u}, {0u, 0, 0.0f, 0, 1, 1, 0u, 0, 0u, 0u}}, 1, -1, 0, 8, 40, 600, 85, 2},
    {1, {{1u, 10, 1000.0f, 0, 1, 1, 1u, 0, 0u, 1u}, {0u, 0, 0.0f, 0, 1, 1, 0u, 0, 0u, 0u}}, 0, 2, 0, 4, -1, 800, 50, 2},
    {1, {{1u, 0, 1000.0f, 0, 1, 1, 32u, 0, 0u, 1u}, {0u, 0, 0.0f, 0, 1, 1, 0u, 0, 0u, 0u}}, 1, -1, 0, 5, 30, 800, 75, 2},
    {2, {{1u, 0, 1000.0f, 0, 1, 1, 1u, 0, 0u, 1u}, {1u, 0, 1000.0f, 2, 1, 1, 1u, 0, 0u, 1u}}, 1, -1, 1, 0, -2, -1, -1, -1},
    {1, {{1u, 0, 9001.0f, 0, 1, 1, 1u, 0, 0u, 1u}, {0u, 0, 0.0f, 0, 1, 1, 0u, 0, 0u, 0u}}, 1, -1, 2, 0, -2, -1, -1, -1},
    {0, {{0u, 0, 0.0f, 0, 1, 1, 0u, 0, 0u, 0u}, {0u, 0, 0.0f, 0, 1, 1, 0u, 0, 0u, 0u}}, 1, -1, 3, 0, -2, -1, -1, -1},
};

static const uint32_t kRuleKatCount = sizeof(kRuleKatCases) / sizeof(kRuleKatCases[0]);
