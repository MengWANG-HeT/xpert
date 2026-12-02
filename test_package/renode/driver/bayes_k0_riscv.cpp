// 贝叶斯引擎 KAT 裸机 driver（Renode，RISC-V 64 virt）。
// 比对逻辑在 bayes_k0_check.hpp；本文件提供 RISC-V 的 model.bin 来源（objcopy 内嵌
// 字节，裸机无 argv/文件系统）+ finisher 退出协议。

#include <string>

#include "bayes_k0_check.hpp"

#define FINISHER_ADDR 0x100000UL
#define FINISHER_MAGIC 0x5555U

using namespace xpert::bayes;

// objcopy -I binary 内嵌 model.bin 生成的符号（见 build_renode.sh）。
extern char _binary_model_bin_start;
extern char _binary_model_bin_end;

// Finisher 退出：写 (code<<16)|0x5555，run_renode.py 从 monitor 读回精确判定。
extern "C" void riscv_exit(uint32_t code) {
    volatile uint32_t* finisher = reinterpret_cast<volatile uint32_t*>(FINISHER_ADDR);
    *finisher = (code << 16U) | FINISHER_MAGIC;
    for (;;) {
        __asm__ volatile("wfi");
    }
}

extern "C" int main(void) {
    const char* begin = &_binary_model_bin_start;
    const char* end = &_binary_model_bin_end;
    const std::string bytes(begin, static_cast<std::size_t>(end - begin));

    auto model = load_model_bytes(bytes);
    if (!model.has_value()) {
        riscv_exit(2); // load 失败
    }

    auto rec = infer(model.value(), make_obs());
    if (!rec.has_value()) {
        riscv_exit(3); // infer 失败
    }
    if (!check_values(rec.value())) {
        riscv_exit(4); // 12 属性比对失败
    }

    // 掉电恢复：export → 新 model import → infer 结果一致。
    const std::string blob = serialize_model(model.value());
    auto restored = load_model_bytes(blob);
    if (!restored.has_value()) {
        riscv_exit(5); // import 失败
    }
    auto rec2 = infer(restored.value(), make_obs());
    if (!rec2.has_value()) {
        riscv_exit(6); // 恢复后 infer 失败
    }
    if (!check_values(rec2.value())) {
        riscv_exit(7); // 恢复后 12 属性不一致
    }
    riscv_exit(0); // PASS
    return 0;
}

// _start 由 rv64_start.S（纯汇编）提供。
