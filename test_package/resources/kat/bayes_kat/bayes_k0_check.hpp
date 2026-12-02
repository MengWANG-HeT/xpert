// 贝叶斯引擎 KAT 比对逻辑（QEMU 与 Renode 共享）。
//
// 冻结观测（棉上装 3.5kg 干净）→ infer → 12 属性逐值比对 + export/import 掉电恢复。
// 本头只做「装载→infer→比对→往返」，退出协议与 model.bin 来源由各模拟器 driver 提供
// （QEMU aarch64 读 argv 文件、Renode RISC-V 用内嵌字节），复用同一份冻结期望。

#pragma once

#include <cstdint>
#include <string>

#include "xpert/engine/bayes/infer.hpp"
#include "xpert/engine/bayes/model.hpp"
#include "bayes_k0_cases.h"

using namespace xpert::bayes;

static Json json_str(const std::string& s) {
    Json j;
    j.kind = Json::Kind::Str;
    j.as_str = s;
    return j;
}

static Json json_num(double v) {
    Json j;
    j.kind = Json::Kind::Float;
    j.as_float = v;
    return j;
}

static Json wrap(const std::string& value) {
    Json j;
    j.kind = Json::Kind::Object;
    j.obj["value"] = json_str(value);
    Json avail;
    avail.kind = Json::Kind::Int;
    avail.as_int = 1;
    j.obj["available"] = avail;
    return j;
}

// 冻结观测（来自 bayes_k0_cases.h）。
static InferenceRequest make_obs() {
    InferenceRequest req;
    req.kind = Json::Kind::Object;
    req.obj["weight_kg"] = json_num(kBayesK0WeightKg);
    req.obj["material"] = wrap(kBayesK0Material);
    req.obj["garment_type"] = wrap(kBayesK0GarmentType);
    req.obj["stain"] = wrap(kBayesK0Stain);
    return req;
}

// 12 属性逐值比对（期望来自 bayes_k0_cases.h）。
static bool check_values(const Recommendation& rec) {
    const Json& v = rec.values;
    auto int_eq = [&v](const char* k, std::int64_t expect) { return v.at(k).get_int() == expect; };
    auto float_eq = [&v](const char* k, double expect) { return v.at(k).get_float() == expect; };
    auto str_eq = [&v](const char* k, const char* expect) { return v.at(k).get_string() == expect; };

    if (!int_eq("execution_plan.prewash", kBayesK0Expect.prewash)) {
        return false;
    }
    if (!int_eq("execution_plan.soak_minutes", kBayesK0Expect.soak_minutes)) {
        return false;
    }
    if (!int_eq("execution_plan.water_temperature_c", kBayesK0Expect.water_temperature_c)) {
        return false;
    }
    if (!int_eq("execution_plan.spin_rpm", kBayesK0Expect.spin_rpm)) {
        return false;
    }
    if (!int_eq("execution_plan.dry_enabled", kBayesK0Expect.dry_enabled)) {
        return false;
    }
    if (kBayesK0Expect.dry_temperature_na) {
        if (!str_eq("execution_plan.dry_temperature_c", "not_applicable")) {
            return false;
        }
    }
    if (!float_eq("execution_plan.spin_minutes", kBayesK0Expect.spin_minutes)) {
        return false;
    }
    if (!float_eq("execution_plan.wash_minutes", kBayesK0Expect.wash_minutes)) {
        return false;
    }
    if (!float_eq("execution_plan.detergent_ml", kBayesK0Expect.detergent_ml)) {
        return false;
    }
    if (!float_eq("execution_plan.softener_ml", kBayesK0Expect.softener_ml)) {
        return false;
    }
    if (kBayesK0Expect.dry_minutes_na) {
        if (!str_eq("execution_plan.dry_minutes", "not_applicable")) {
            return false;
        }
    }
    if (!int_eq("cleaning.cleaning_event", kBayesK0Expect.cleaning_event)) {
        return false;
    }
    return true;
}
