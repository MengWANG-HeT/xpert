// 规则引擎 KAT 裸机 driver（QEMU，mps2 向量表在 0）。
// 比对逻辑在 rule_kat_check.hpp（QEMU/Renode 共享）；本文件只提供 QEMU mps2 的
// 退出协议（semihosting SYS_EXIT_EXTENDED）+ 向量表在 0 的启动代码。

#include <cstdint>

#include "rule_kat_check.hpp"

// Semihosting 退出（SYS_EXIT_EXTENDED）：QEMU 把应用状态转成自身退出码。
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
    // 长稳：N 次循环全部一致才通过（规则引擎纯函数，无漂移）。
    // 首轮（round 0）向量不符 → 退出码 i+1（KAT 比对失败）；第 r 轮（r≥1）漂移 → 退出码 100+r。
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
    reinterpret_cast<handler_t>(0x20010000),
    reinterpret_cast<handler_t>(&_start),
};
