// 贝叶斯引擎 KAT 裸机 driver（Renode，RISC-V 64 virt）。
//
// 判定逻辑在 bayes_kat_check.hpp（与宿主单测、QEMU 共用同一个 bayes_kat_run()）；
// 本文件只提供 RISC-V 的 model.bin 来源（objcopy 内嵌字节，裸机无文件系统）
// 与 finisher 退出协议。

#include <cstdint>
#include <string>

#include "bayes_kat_check.hpp"

#define FINISHER_ADDR 0x100000UL
#define FINISHER_MAGIC 0x5555U

// objcopy -I binary 内嵌 model.bin 生成的符号（见 build_renode.sh）。
extern char _binary_model_bin_start;
extern char _binary_model_bin_end;

// Finisher 退出：写 (code<<16)|0x5555，run_renode.py 从 monitor 读回精确判定。
extern "C" void riscv_exit(std::uint32_t code) {
    volatile std::uint32_t* finisher = reinterpret_cast<volatile std::uint32_t*>(FINISHER_ADDR);
    *finisher = (code << 16U) | FINISHER_MAGIC;
    for (;;) {
        __asm__ volatile("wfi");
    }
}

extern "C" int main(void) {
    const char* begin = &_binary_model_bin_start;
    const char* end = &_binary_model_bin_end;
    const std::string bytes(begin, static_cast<std::size_t>(end - begin));
    riscv_exit(static_cast<std::uint32_t>(bayes_kat_run(bytes)));
    return 0;
}
