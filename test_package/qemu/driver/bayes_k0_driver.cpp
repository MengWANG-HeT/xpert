// 贝叶斯引擎 KAT 裸机 driver（轨道 B：SoC 用户态，qemu-aarch64）。
// 比对逻辑在 bayes_k0_check.hpp（QEMU/Renode 共享）；本文件提供 QEMU 用户态的
// model.bin 来源（argv[1] 读文件）+ 进程退出码判定（0=PASS）。

#include <string>

#include "bayes_k0_check.hpp"

using namespace xpert::bayes;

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
