// 贝叶斯引擎 KAT 冻结向量（bayes_k0：棉上装 3.5kg 干净 → 12 属性逐值期望）。
// 由 washing_inference oracle + 真实 model.bin 烘焙，与目标编译同一份常量。

#pragma once

#include <cstdint>

// 冻结观测
static const char kBayesK0Material[] = "棉";
static const char kBayesK0GarmentType[] = "上装";
static const char kBayesK0Stain[] = "无污渍";
static const double kBayesK0WeightKg = 3.5;

// 12 属性 argmax 期望（离散 int / 连续箱中点 float / 门控哨兵 str）
struct BayesK0Expect {
    int64_t prewash;
    int64_t soak_minutes;
    int64_t water_temperature_c;
    int64_t spin_rpm;
    int64_t dry_enabled;
    int64_t dry_temperature_na; // 1 = "not_applicable"
    double spin_minutes;
    double wash_minutes;
    double detergent_ml;
    double softener_ml;
    int64_t dry_minutes_na; // 1 = "not_applicable"
    int64_t cleaning_event;
};

static const BayesK0Expect kBayesK0Expect = {
    0,  // prewash
    0,  // soak_minutes
    20, // water_temperature_c
    800, // spin_rpm
    0,  // dry_enabled
    1,  // dry_temperature_c = not_applicable
    8.0, // spin_minutes
    50.0, // wash_minutes
    35.0, // detergent_ml
    7.5, // softener_ml
    1,  // dry_minutes = not_applicable
    0,  // cleaning_event
};
