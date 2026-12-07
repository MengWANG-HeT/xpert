/* xpert SiL（QEMU）裸机链接脚本：向量表在 0（mps2 机器从 0 取 SP/PC）。
 *
 * mps2-an385（Cortex-M3）/ an386（Cortex-M4）复位从 0x00000000 取初始 SP 与 reset
 * handler，因此 .vectors 必须放在 0。数据 RAM 用 mps2 的 SRAM 窗（0x20000000 起）。
 * 本脚本是 KAT 裸机镜像的通用布局，向量表由各驱动提供（.vectors 段）。 */

ENTRY(_start)

MEMORY
{
    FLASH (rx) : ORIGIN = 0x00000000, LENGTH = 64K
    RAM (rwx)  : ORIGIN = 0x20000000, LENGTH = 32K
}

SECTIONS
{
    .vectors : {
        KEEP(*(.vectors))
    } > FLASH

    .text : {
        *(.text*)
        *(.rodata*)
        . = ALIGN(4);
    } > FLASH

    .data : {
        *(.data*)
        . = ALIGN(4);
    } > RAM AT > FLASH

    .bss : {
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
    } > RAM

    /DISCARD/ : {
        *(.ARM.exidx*)
        *(.ARM.attributes*)
        *(.comment)
        *(.note*)
    }
}
