// 规则引擎 KAT 裸机 driver（Renode，RISC-V 64 virt）。
// 比对逻辑在 rule_kat_check.hpp；本文件提供 RISC-V 的退出协议（finisher 字
// @0x100000）+ 启动代码（设 sp、清零 .bss、调 main）。

#include <cstdint>

#include "rule_kat_check.hpp"

#define FINISHER_ADDR 0x100000UL
#define FINISHER_MAGIC 0x5555U

// Finisher 退出：写 (code<<16)|0x5555，run_renode.py 从 monitor 读回精确判定。
// 写完后 wfi 让 hart 进入 idle（而非忙等），Renode 的 RunFor 得以提前结束。
extern "C" void riscv_exit(uint32_t code) {
    volatile uint32_t* finisher = reinterpret_cast<volatile uint32_t*>(FINISHER_ADDR);
    *finisher = (code << 16U) | FINISHER_MAGIC;
    for (;;) {
        __asm__ volatile("wfi");
    }
}

extern "C" int main(void) {
    for (uint32_t round = 0; round < kLongStabilityRounds; ++round) {
        const uint32_t fail = check_cases();
        if (fail != 0) {
            riscv_exit(round == 0 ? fail : 100U + round);
        }
    }
    riscv_exit(0U);
    return 0;
}

// _start 由 rv64_start.S（纯汇编）提供：C 函数 _start 会生成用未初始化 sp 的
// prologue 并经 GOT 间接加载 _estack，裸机无动态重定位会跳飞。
