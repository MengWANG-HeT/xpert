/* xpert Renode SiL 裸机链接脚本（RISC-V 64，dram 基址 0x80000000）。
 *
 * RISC-V 裸机无向量表：入口是 _start（ENTRY），程序把栈指针设到 dram 顶即可。
 * Renode 用 LoadELF 加载，finisher 判定字写在 0x100000（由 .repl 映射一页）。
 */

ENTRY(_start)

MEMORY
{
    DRAM (rwx) : ORIGIN = 0x80000000, LENGTH = 0x10000000
}

_estack = ORIGIN(DRAM) + LENGTH(DRAM);

SECTIONS
{
    .text : {
        *(.text.init)
        *(.text*)
        *(.rodata*)
        . = ALIGN(8);
    } > DRAM

    .data : {
        *(.data*)
        . = ALIGN(8);
    } > DRAM

    .bss : {
        _sbss = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(8);
        _ebss = .;
    } > DRAM

    /* newlib 的 sbrk 用 `end` 作为 heap 起始；本裸机用 bump allocator 的 operator
     * new，不真正 sbrk，但 newlib 链接需该符号存在。heap 留空（= bss 末尾）。 */
    end = _ebss;
    _end = _ebss;

    /DISCARD/ : {
        *(.eh_frame*)
        *(.comment)
        *(.note*)
        *(.riscv.attributes)
    }
}
