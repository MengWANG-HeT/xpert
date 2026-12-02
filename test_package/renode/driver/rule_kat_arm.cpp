// 规则引擎 KAT 裸机 driver（Renode，Cortex-M 真实板卡 flash 基址 0x08000000）。
// 比对逻辑在 rule_kat_check.hpp（QEMU/Renode 共享）；本文件只提供 Cortex-M 板卡的
// 退出协议（semihosting，与 QEMU 同一协议）+ 向量表在 flash 基址的启动代码。
// SP 用链接脚本 _estack 符号（=RAM 顶），不硬编码。

#include <cstdint>

#include "rule_kat_check.hpp"

extern char _estack; /* 链接脚本符号，地址 = RAM 顶（变量不 mangle，可直接取址） */

// Semihosting 退出（SYS_EXIT_EXTENDED）：Renode 报 return code N，run_renode.py 提取判定。
extern "C" void arm_exit(uint32_t code) {
    static uint32_t block[2];
    block[0] = 0x20026U;
    block[1] = code;
    register uint32_t r0 __asm__("r0") = 0x20U;
    register uint32_t r1 __asm__("r1") = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(block));
    __asm__ volatile("bkpt 0xAB" : : "r"(r0), "r"(r1) : "memory");
    for (;;) {
    }
}

extern "C" int main(void) {
    for (uint32_t round = 0; round < kLongStabilityRounds; ++round) {
        const uint32_t fail = check_cases();
        if (fail != 0) {
            arm_exit(round == 0 ? fail : 100U + round);
        }
    }
    arm_exit(0U);
    return 0;
}

typedef void (*handler_t)(void);

extern "C" void _start(void) {
    main();
    for (;;) {
    }
}

__attribute__((section(".vectors"), used)) const handler_t vector_table[2] = {
    reinterpret_cast<handler_t>(&_estack), /* SP = RAM 顶 */
    reinterpret_cast<handler_t>(&_start),  /* reset */
};
