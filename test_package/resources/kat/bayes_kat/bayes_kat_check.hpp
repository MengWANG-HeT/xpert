// 贝叶斯引擎 KAT 比对逻辑（宿主单测 + QEMU + Renode 三处共享）。
//
// 三处编译的是同一份 bayes_kat_cases.h 与同一个 bayes_kat_run()，所以「板级 == 宿主」
// 不是逐条跑两遍再比对日志，而是**它们本来就跑的是同一段判定代码**。
// 期望值由 washing_inference oracle 烘焙（见 workspace/sim/emit_bayes_kat.py）。
//
// 判定含两遍：遍历 → export(serialize) → import(load_model_bytes) → 再遍历一遍。
// 第二遍钉住掉电恢复：状态往返后逐值必须仍然一致。
//
// 三端（宿主单测 / QEMU aarch64 / Renode RISC-V）都跑全表 78 条：不做覆盖裁剪，
// 否则「板级 == 宿主」就只剩一句口号。Renode 侧的成本用仿真时间预算消化。
//
// 返回码（全部 <= 255，QEMU 进程退出码可直接承载）：
//   0            通过
//   1..198       第一遍第 (n-1) 条失败（n 即返回码），失败细节见 bayes_kat_fail_*
//   100..298     掉电恢复后第 (n-100-1) 条失败（n 按遍历序号，不是表下标）
//   200          model.bin 装载失败
//   201          状态 export/import 往返失败
//   203          期望拒绝却成功返回推荐
//   204          拒绝码不符

#pragma once

#include <cstdint>
#include <string>

#include "xpert/engine/bayes/infer.hpp"
#include "xpert/engine/bayes/model.hpp"

#include "bayes_kat_cases.h"

using namespace xpert::bayes;

#define BAYES_KAT_PASS 0
#define BAYES_KAT_ERR_LOAD 200
#define BAYES_KAT_ERR_RECOVERY 201
#define BAYES_KAT_ERR_UNEXPECTED_SUCCESS 203
#define BAYES_KAT_ERR_WRONG_CODE 204
#define BAYES_KAT_RECOVERY_BASE 100

// 最近一次失败的诊断信息（板级只回传退出码，宿主单测可直接打印这段文字）。
static const char* bayes_kat_fail_label = nullptr;
static int bayes_kat_fail_attr = -1;
static std::string bayes_kat_fail_detail;

static Json bayes_kat_json_str(const char* s) {
    Json j;
    j.kind = Json::Kind::Str;
    j.as_str = s;
    return j;
}

static Json bayes_kat_json_observed(const char* value) {
    Json j;
    j.kind = Json::Kind::Object;
    if (value == nullptr) {
        j.obj["value"] = Json{}; // Null
        Json avail;
        avail.kind = Json::Kind::Int;
        avail.as_int = 0;
        j.obj["available"] = avail;
        return j;
    }
    j.obj["value"] = bayes_kat_json_str(value);
    Json avail;
    avail.kind = Json::Kind::Int;
    avail.as_int = 1;
    j.obj["available"] = avail;
    return j;
}

// 下标 → 观测值：-1 缺失、-2 词表外、否则取词表。
static const char* bayes_kat_lookup(std::int8_t idx, const char* const* table) {
    if (idx == -1) {
        return nullptr;
    }
    if (idx == -2) {
        return kBayesKatOutOfVocab;
    }
    return table[static_cast<std::size_t>(idx)];
}

static InferenceRequest bayes_kat_request(const BayesKatCase& c) {
    InferenceRequest req;
    req.kind = Json::Kind::Object;
    Json weight;
    weight.kind = Json::Kind::Float;
    weight.as_float = c.weight_kg;
    req.obj["weight_kg"] = weight;
    req.obj["material"] = bayes_kat_json_observed(bayes_kat_lookup(c.material, kBayesKatMaterials));
    req.obj["garment_type"] = bayes_kat_json_observed(bayes_kat_lookup(c.garment, kBayesKatGarments));
    req.obj["stain"] = bayes_kat_json_observed(bayes_kat_lookup(c.stain, kBayesKatStains));
    return req;
}

static bool bayes_kat_equal(const Json& got, const BayesKatExpect& want, int attr) {
    switch (want.kind) {
    case BAYES_KAT_INT:
        if (got.kind == Json::Kind::Int && got.as_int == want.i) {
            return true;
        }
        break;
    case BAYES_KAT_FLOAT:
        // 闭式确定性计算，两侧同为 float64；不设容差，差一位也算红。
        if (got.kind == Json::Kind::Float && got.as_float == want.f) {
            return true;
        }
        break;
    case BAYES_KAT_STR:
        if (got.kind == Json::Kind::Str && got.as_str == want.s) {
            return true;
        }
        break;
    case BAYES_KAT_NULL:
        if (got.is_null()) {
            return true;
        }
        break;
    default:
        break;
    }
    bayes_kat_fail_attr = attr;
    return false;
}

// 单条用例：0 通过；否则返回上面约定的非零码。
static int bayes_kat_case(const Model& model, const BayesKatCase& c) {
    const auto rec = infer(model, bayes_kat_request(c));
    if (c.expect_err != 0) {
        if (rec.has_value()) {
            return BAYES_KAT_ERR_UNEXPECTED_SUCCESS;
        }
        if (static_cast<std::int64_t>(rec.error()) != c.expect_err) {
            bayes_kat_fail_detail = "实际错误码 " + std::to_string(static_cast<int>(rec.error()));
            return BAYES_KAT_ERR_WRONG_CODE;
        }
        return BAYES_KAT_PASS;
    }
    if (!rec.has_value()) {
        bayes_kat_fail_detail = "不应拒绝，实际错误码 " + std::to_string(static_cast<int>(rec.error()));
        return BAYES_KAT_ERR_WRONG_CODE;
    }
    for (int i = 0; i < BAYES_KAT_ATTR_COUNT; ++i) {
        if (!bayes_kat_equal(rec.value().values.at(kBayesKatAttrNames[i]), c.e[i], i)) {
            bayes_kat_fail_detail = std::string("属性 ") + kBayesKatAttrNames[i] + " 不符";
            return i + 1; // 属性级失败：返回码 i+1，调用方用 fail_label 定位用例
        }
    }
    return BAYES_KAT_PASS;
}

// 遍历一遍全表：返回 0 或「用例序号 + 1」。
static int bayes_kat_sweep(const Model& model, int count) {
    for (int n = 0; n < count; ++n) {
        const int i = n;
        bayes_kat_fail_label = kBayesKatCases[i].label;
        bayes_kat_fail_attr = -1;
        bayes_kat_fail_detail.clear();
        if (bayes_kat_case(model, kBayesKatCases[i]) != BAYES_KAT_PASS) {
            return n + 1;
        }
    }
    bayes_kat_fail_label = nullptr;
    return BAYES_KAT_PASS;
}

// 入口：给定 model.bin 字节，跑「全表一遍 + 掉电恢复后再全表一遍」。
static int bayes_kat_run(const std::string& bytes) {
    const int total = BAYES_KAT_CASE_COUNT;
    auto model = load_model_bytes(bytes);
    if (!model.has_value()) {
        return BAYES_KAT_ERR_LOAD;
    }
    const int first = bayes_kat_sweep(model.value(), total);
    if (first != BAYES_KAT_PASS) {
        return first;
    }

    const std::string blob = serialize_model(model.value());
    auto restored = load_model_bytes(blob);
    if (!restored.has_value()) {
        return BAYES_KAT_ERR_RECOVERY;
    }
    const int second = bayes_kat_sweep(restored.value(), total);
    if (second != BAYES_KAT_PASS) {
        return BAYES_KAT_RECOVERY_BASE + second;
    }
    return BAYES_KAT_PASS;
}
