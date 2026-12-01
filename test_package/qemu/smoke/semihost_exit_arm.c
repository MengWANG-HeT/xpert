/* QEMU semihosting smoke: a freestanding program that exits QEMU with status 0.
 * Purpose: prove toolchain -> bare ELF -> QEMU before any KAT work depends on it.
 * 目的：在任何 KAT 依赖它之前，先证明「工具链 → 裸 ELF → QEMU」这条链路通。
 *
 * mps2 机器从 0 取向量表（word 0 = SP，word 4 = reset handler），所以本文件自带
 * .vectors 段（链接脚本 mps2.ld 把它放在 0）；退出协议走 semihosting SYS_EXIT_EXTENDED。
 * 编译产物转 raw bin（objcopy -O binary），`-kernel <bin>` 加载。 */

static void qemu_exit(void) {
    register unsigned r0 __asm__("r0") = 0x18u;    /* SYS_EXIT */
    register unsigned r1 __asm__("r1") = 0x20026u; /* ADP_Stopped_ApplicationExit */
    __asm__ volatile("bkpt 0xAB" : : "r"(r0), "r"(r1) : "memory");
    for (;;) {
    }
}

int main(void) {
    qemu_exit();
    return 0;
}

/* reset handler：进入 main，退出后空转（qemu_exit 不会返回）。 */
void _start(void) {
    main();
    for (;;) {
    }
}

typedef void (*handler_t)(void);

/* 向量表：word 0 = 初始 SP（mps2 SRAM 顶端），word 4 = reset handler（thumb 位由函数指针携带）。 */
__attribute__((section(".vectors"), used)) const handler_t vector_table[2] = {
    (handler_t)0x20010000, /* SP */
    _start,                /* reset */
};
