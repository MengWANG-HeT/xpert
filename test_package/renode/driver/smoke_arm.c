/* R1 冒烟：证明「工具链 → ELF → Renode semihosting 退出」链路通。
 * 与 rule_kat 相同的 SYS_EXIT_EXTENDED（0x20）协议：Renode 报
 * "reason ADP_Stopped_ApplicationExit(0x20026) and return code N"，run_renode.py
 * 提取 N 作判定。SP 用链接脚本 _estack 符号（=RAM 顶），不硬编码。 */

extern void _estack(void); /* 链接脚本符号，地址 = RAM 顶 */

static void kat_exit(int code) {
    static unsigned block[2];
    block[0] = 0x20026u; /* ADP_Stopped_ApplicationExit */
    block[1] = (unsigned)code;
    register unsigned r0 __asm__("r0") = 0x20u; /* SYS_EXIT_EXTENDED */
    register unsigned r1 __asm__("r1") = (unsigned)(unsigned long)block;
    __asm__ volatile("bkpt 0xAB" : : "r"(r0), "r"(r1) : "memory");
    for (;;) {
    }
}

int main(void) {
    kat_exit(0);
    return 0;
}

void _start(void) {
    main();
    for (;;) {
    }
}

typedef void (*handler_t)(void);

__attribute__((section(".vectors"), used)) const handler_t vector_table[2] = {
    (handler_t)&_estack, /* SP = RAM 顶 */
    _start,              /* reset */
};
