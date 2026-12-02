/* R1 冒烟：证明「工具链 → ELF → Renode finisher 判定」链路通。
 * RISC-V 裸机无向量表：_start 设 sp 后写 finisher 字（(code<<16)|0x5555 @0x100000），
 * run_renode.py 从 monitor 读回精确数值作判定。 */

#define FINISHER_ADDR 0x100000UL
#define FINISHER_MAGIC 0x5555U

extern void _estack(void); /* 链接脚本符号，地址 = dram 顶 */

static void kat_exit(int code) {
    volatile unsigned* finisher = (volatile unsigned*)FINISHER_ADDR;
    *finisher = ((unsigned)code << 16) | FINISHER_MAGIC;
    for (;;) {
        __asm__ volatile("wfi");
    }
}

__attribute__((noreturn)) void _start(void) {
    __asm__ volatile("mv sp, %0" : : "r"(&_estack));
    kat_exit(0);
    __builtin_unreachable();
}
