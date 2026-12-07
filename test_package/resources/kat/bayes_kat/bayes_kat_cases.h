// 贝叶斯引擎 KAT 冻结向量（bayes_kat）：**期望值由 washing_inference oracle 烘焙**，
// 对 test_package/resources/kat/bayes_kat/model.bin（sha256 见 PROVENANCE.md）。
//
// 宿主单测与两个板级 driver 编译同一份本文件、引用同一份 bayes_kat_check.hpp、
// 跑同一个 bayes_kat_run() —— 「板级 == 宿主」由构造保证。勿手改——
// 重新运行 workspace/sim/emit_bayes_kat.py 生成。

#pragma once

#include <cstdint>
#include <limits>

#include "xpert/api/xpert_types.h"

#define BAYES_KAT_ATTR_COUNT 12
#define BAYES_KAT_CASE_COUNT 78

// 输入词表：model.bin shared.vocabularies 的原样副本，下标即模型内下标。
#define BAYES_KAT_MATERIAL_COUNT 9
#define BAYES_KAT_GARMENT_COUNT 9
#define BAYES_KAT_STAIN_COUNT 7

static const char* const kBayesKatMaterials[BAYES_KAT_MATERIAL_COUNT] = {
    "棉",
    "化纤",
    "羊毛",
    "麻",
    "丝",
    "牛仔布",
    "羽绒填充",
    "混纺",
    "其它",
};

static const char* const kBayesKatGarments[BAYES_KAT_GARMENT_COUNT] = {
    "上装",
    "下装",
    "贴身衣物",
    "家居服",
    "运动服",
    "外套",
    "毛巾织物",
    "床品",
    "其它衣物",
};

static const char* const kBayesKatStains[BAYES_KAT_STAIN_COUNT] = {
    "无污渍",
    "颗粒污渍",
    "油脂污渍",
    "蛋白质污渍",
    "显色污渍",
    "混合污渍",
    "其它污渍",
};

static const char* const kBayesKatAttrNames[BAYES_KAT_ATTR_COUNT] = {
    "execution_plan.prewash",
    "execution_plan.soak_minutes",
    "execution_plan.water_temperature_c",
    "execution_plan.spin_rpm",
    "execution_plan.dry_enabled",
    "execution_plan.dry_temperature_c",
    "execution_plan.spin_minutes",
    "execution_plan.wash_minutes",
    "execution_plan.detergent_ml",
    "execution_plan.softener_ml",
    "execution_plan.dry_minutes",
    "cleaning.cleaning_event",
};

// 逐值期望：按 kind 取用对应字段（NULL 表示该属性无推荐值，如软维缺失的下游字段）。
enum BayesKatKind { BAYES_KAT_INT = 0, BAYES_KAT_FLOAT = 1, BAYES_KAT_STR = 2, BAYES_KAT_NULL = 3 };

struct BayesKatExpect {
    std::uint8_t kind;
    std::int64_t i;
    double f;
    const char* s;
};

// 词汇表外标记：用于拒绝用例，代表一个不在 model.bin 词表里的值。
static const char kBayesKatOutOfVocab[] = "不锈钢";

struct BayesKatCase {
    const char* label;    // 失败诊断用（不进判定）
    std::int8_t material; // -1 = 观测缺失 / -2 = 词表外 / 否则下标
    std::int8_t garment;  // 同上
    std::int8_t stain;    // 同上
    double weight_kg;
    std::int64_t expect_err; // 0 = 期望成功；否则期望此错误码
    BayesKatExpect e[BAYES_KAT_ATTR_COUNT];
};

static const BayesKatCase kBayesKatCases[BAYES_KAT_CASE_COUNT] = {
    {
        "anchor_cotton_top_clean_3.5", 0, 0, 0, 3.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 800, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 8.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 50.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 35.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 7.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "anchor_wool_care_cap", 2, 0, 0, 3.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 600, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 8.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 50.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 35.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 7.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "anchor_silk_care_cap", 4, 0, 0, 3.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 400, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 10.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 50.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 35.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 7.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "anchor_down_care_cap", 6, 5, 0, 4.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 400, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 12.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 50.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 45.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 10.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "anchor_bedding_must_dry", 0, 7, 0, 6.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 1000, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_INT, 60, 0.0, nullptr}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 14.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 60.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 55.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 13.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_FLOAT, 0, 97.0, nullptr}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "fallback_garment_absent", 0, -1, 0, 3.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 600, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 6.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 50.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 35.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "fallback_stain_absent", 0, 0, -1, 3.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 800, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 8.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 40.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 25.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 7.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "fallback_garment_and_stain_absent", 0, -1, -1, 3.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 600, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 6.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 40.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 25.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "bound_weight_min", 0, 0, 0, 0.1, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 800, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 4.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 40.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 15.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 4.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "bound_weight_max", 0, 0, 0, 8.0, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 800, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 14.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 60.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 55.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 13.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_00", 0, 0, 0, 0.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 800, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 4.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 40.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 15.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 4.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_01", 1, 4, 1, 1.5, 0,
        {
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 10, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 600, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 6.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 40.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 25.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_02", 2, 8, 2, 2.5, 0,
        {
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 600, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 8.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 40.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 35.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 7.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_03", 3, 3, 3, 3.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 600, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_INT, 70, 0.0, nullptr}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 8.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 50.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 35.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 7.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_FLOAT, 0, 53.0, nullptr}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_04", 4, 7, 4, 4.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 400, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 14.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 50.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 45.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 10.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_05", 5, 2, 5, 5.5, 0,
        {
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 40, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 600, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 12.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 60.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 55.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 13.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_06", 6, 6, 6, 6.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 400, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 6.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 60.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 55.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_07", 7, 1, 0, 7.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 800, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 14.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 60.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 55.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 13.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_08", 8, 5, 1, 0.5, 0,
        {
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 10, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 800, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 4.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 40.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 15.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 4.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_09", 0, 0, 2, 1.5, 0,
        {
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 40, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 800, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 6.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 40.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 25.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 4.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_10", 1, 4, 3, 2.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 600, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 8.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 40.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 25.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_11", 2, 8, 4, 3.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 600, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 8.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 50.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 35.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 7.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_12", 3, 3, 5, 4.5, 0,
        {
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 40, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 600, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_INT, 70, 0.0, nullptr}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 10.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 50.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 55.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 10.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_FLOAT, 0, 75.0, nullptr}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_13", 4, 7, 6, 5.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 400, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 14.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 60.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 55.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 13.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_14", 5, 2, 0, 6.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 600, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 12.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 60.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 55.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 13.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_15", 6, 6, 1, 7.5, 0,
        {
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 10, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 400, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 14.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 60.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 55.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_16", 7, 1, 2, 0.5, 0,
        {
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 40, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 800, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 4.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 30.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 15.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 4.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_17", 8, 5, 3, 1.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 800, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 6.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 40.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 25.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 4.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_18", 0, 0, 4, 2.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 800, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 6.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 40.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 25.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 7.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_19", 1, 4, 5, 3.5, 0,
        {
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 40, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 600, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 8.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 50.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 45.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_20", 2, 8, 6, 4.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 600, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 10.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 50.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 45.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 10.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_21", 3, 3, 0, 5.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 600, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_INT, 70, 0.0, nullptr}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 12.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 60.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 55.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 13.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_FLOAT, 0, 53.0, nullptr}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_22", 4, 7, 1, 6.5, 0,
        {
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 10, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 400, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 6.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 60.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 55.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 13.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_23", 5, 2, 2, 7.5, 0,
        {
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 40, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 600, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 14.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 60.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 55.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 13.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_24", 6, 6, 3, 0.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 400, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 8.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 40.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 15.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_25", 7, 1, 4, 1.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 800, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 6.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 40.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 25.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 4.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_26", 8, 5, 5, 2.5, 0,
        {
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 40, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 800, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 6.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 40.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 35.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 7.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_27", 0, 0, 6, 3.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 800, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 8.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 50.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 35.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 7.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_28", 1, 4, 0, 4.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 600, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 10.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 50.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 45.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_29", 2, 8, 1, 5.5, 0,
        {
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 10, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 600, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 12.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 50.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 55.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 13.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_30", 3, 3, 2, 6.5, 0,
        {
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 40, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 600, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_INT, 70, 0.0, nullptr}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 12.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 60.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 55.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 13.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_FLOAT, 0, 53.0, nullptr}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_31", 4, 7, 3, 7.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 400, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 14.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 40.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 25.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 13.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_32", 5, 2, 4, 0.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 600, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 6.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 40.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 15.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 4.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_33", 6, 6, 5, 1.5, 0,
        {
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 400, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 10.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 40.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 25.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_34", 7, 1, 6, 2.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 800, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 6.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 40.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 25.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 7.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_35", 8, 5, 0, 3.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 800, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 8.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 50.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 35.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 7.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_36", 0, 0, 1, 4.5, 0,
        {
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 10, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 800, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 10.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 50.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 45.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 10.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_37", 1, 4, 2, 5.5, 0,
        {
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 40, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 600, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 12.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 50.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 55.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_38", 2, 8, 3, 6.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 600, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 12.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 60.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 55.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 13.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_39", 3, 3, 4, 7.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 600, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_INT, 70, 0.0, nullptr}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 14.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 60.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 55.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 13.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_FLOAT, 0, 53.0, nullptr}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_40", 4, 7, 5, 0.5, 0,
        {
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 400, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 8.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 40.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 25.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 4.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_41", 5, 2, 6, 1.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 600, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 6.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 40.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 25.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 4.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_42", 6, 6, 0, 2.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 400, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 10.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 40.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 25.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_43", 7, 1, 1, 3.5, 0,
        {
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 10, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 800, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 8.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 50.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 35.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 7.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_44", 8, 5, 2, 4.5, 0,
        {
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 40, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 800, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 10.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 50.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 45.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 10.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_45", 0, 0, 3, 5.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 800, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 12.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 60.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 55.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 13.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_46", 1, 4, 4, 6.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 600, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 12.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 60.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 55.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_47", 2, 8, 5, 7.5, 0,
        {
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 600, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 14.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 40.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 25.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 13.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_48", 3, 3, 6, 0.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 600, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_INT, 70, 0.0, nullptr}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 6.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 40.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 15.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 4.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_FLOAT, 0, 31.0, nullptr}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_49", 4, 7, 0, 1.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 400, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 10.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 40.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 15.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 4.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_50", 5, 2, 1, 2.5, 0,
        {
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 10, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 600, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 8.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 40.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 25.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 7.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_51", 6, 6, 2, 3.5, 0,
        {
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 400, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 12.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 50.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 45.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_52", 7, 1, 3, 4.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 800, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 10.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 50.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 45.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 10.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_53", 8, 5, 4, 5.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 800, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 12.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 60.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 55.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 13.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_54", 0, 0, 5, 6.5, 0,
        {
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 40, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 800, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 12.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 60.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 55.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 13.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_55", 1, 4, 6, 7.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 600, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 14.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 40.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 25.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_56", 2, 8, 0, 0.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 600, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 6.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 40.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 15.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 4.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_57", 3, 3, 1, 1.5, 0,
        {
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 10, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 600, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_INT, 70, 0.0, nullptr}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 6.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 40.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 25.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 4.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_FLOAT, 0, 31.0, nullptr}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_58", 4, 7, 2, 2.5, 0,
        {
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 400, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 10.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 40.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 35.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 7.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_59", 5, 2, 3, 3.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 600, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 8.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 50.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 35.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 7.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_60", 6, 6, 4, 4.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 400, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 14.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 50.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 45.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_61", 7, 1, 5, 5.5, 0,
        {
            {BAYES_KAT_INT, 1, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 20, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 40, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 800, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 12.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 60.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 55.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 13.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "grid_62", 8, 5, 6, 6.5, 0,
        {
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_INT, 30, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_INT, 800, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_temperature_c
            {BAYES_KAT_FLOAT, 0, 12.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_FLOAT, 0, 60.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_FLOAT, 0, 55.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_FLOAT, 0, 13.5, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_STR, 0, 0.0, "not_applicable"}, // execution_plan.dry_minutes
            {BAYES_KAT_INT, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "reject_material_absent", -1, 0, 0, 3.5, XPERT_ERR_FEEDBACK_RANGE,
        {
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.dry_temperature_c
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.dry_minutes
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "reject_material_out_of_vocab", -2, 0, 0, 3.5, XPERT_ERR_FEEDBACK_RANGE,
        {
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.dry_temperature_c
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.dry_minutes
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "reject_weight_zero", 0, 0, 0, 0.0, XPERT_ERR_FEEDBACK_RANGE,
        {
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.dry_temperature_c
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.dry_minutes
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "reject_weight_over_limit", 0, 0, 0, 9.0, XPERT_ERR_FEEDBACK_RANGE,
        {
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.dry_temperature_c
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.dry_minutes
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
    {
        "reject_weight_nan", 0, 0, 0, std::numeric_limits<double>::quiet_NaN(), XPERT_ERR_FEEDBACK_RANGE,
        {
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.prewash
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.soak_minutes
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.water_temperature_c
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.spin_rpm
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.dry_enabled
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.dry_temperature_c
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.spin_minutes
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.wash_minutes
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.detergent_ml
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.softener_ml
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // execution_plan.dry_minutes
            {BAYES_KAT_NULL, 0, 0.0, nullptr}, // cleaning.cleaning_event
        },
    },
};
