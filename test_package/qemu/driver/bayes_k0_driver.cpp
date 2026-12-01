// 贝叶斯引擎 KAT 裸机 driver（轨道 B：SoC 用户态，qemu-aarch64）。
//
// 加载真实 model.bin（argv[1]）→ 冻结观测 → infer → 12 属性逐值比对 →
// export/import 掉电恢复往返再 infer 一致 → 退出码判定。
// 进程退出码即判定（0=PASS），与 host 一致；无需半主机。

#include <cstdint>
#include <cstring>
#include <string>

#include "xpert/engine/bayes/infer.hpp"
#include "xpert/engine/bayes/model.hpp"
#include "bayes_k0_cases.h"

using namespace xpert::bayes;

namespace {

Json json_str(const std::string& s) {
    Json j;
    j.kind = Json::Kind::Str;
    j.as_str = s;
    return j;
}

Json json_num(double v) {
    Json j;
    j.kind = Json::Kind::Float;
    j.as_float = v;
    return j;
}

Json wrap(const std::string& value) {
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
InferenceRequest make_obs() {
    InferenceRequest req;
    req.kind = Json::Kind::Object;
    req.obj["weight_kg"] = json_num(kBayesK0WeightKg);
    req.obj["material"] = wrap(kBayesK0Material);
    req.obj["garment_type"] = wrap(kBayesK0GarmentType);
    req.obj["stain"] = wrap(kBayesK0Stain);
    return req;
}

// 12 属性逐值比对（期望来自 bayes_k0_cases.h）。
bool check_values(const Recommendation& rec) {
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

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        return 1; // 缺 model.bin 路径
    }

    auto model = load_model(argv[1]);
    if (!model.has_value()) {
        return 2; // load 失败
    }

    auto rec = infer(model.value(), make_obs());
    if (!rec.has_value()) {
        return 3; // infer 失败
    }
    if (!check_values(rec.value())) {
        return 4; // 12 属性比对失败
    }

    // 掉电恢复：export → 新 model import → infer 结果一致。
    const std::string blob = serialize_model(model.value());
    auto restored = load_model_bytes(blob);
    if (!restored.has_value()) {
        return 5; // import 失败
    }
    auto rec2 = infer(restored.value(), make_obs());
    if (!rec2.has_value()) {
        return 6; // 恢复后 infer 失败
    }
    if (!check_values(rec2.value())) {
        return 7; // 恢复后 12 属性不一致
    }
    return 0; // PASS
}
