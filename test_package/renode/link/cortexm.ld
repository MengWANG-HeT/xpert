/* xpert Renode SiL 裸机链接脚本（Cortex-M，flash 基址 0x08000000）。
 *
 * 与 qemu/mps2.ld 的区别：真实厂商 Cortex-M 的 flash 基址是 0x08000000（不是
 * QEMU mps2 的 0x00000000），复位向量表（word0=SP, word4=reset）也放在 flash 基址。
 * Renode 用 LoadELF 直接加载 ELF，无需 objcopy 成 raw bin。
 *
 * 尺寸取保守预算（flash 256K / RAM 32K）：KAT 镜像约 5KB，所有 Cortex-M 板卡
 * （GD32L233 32K RAM 为最小）都能容纳；真实容量由 .repl 声明，链接脚本只负责
 * 约束本镜像不越界。SP 用 _estack 符号（=RAM 顶），由 driver 引用而非硬编码。
 */

ENTRY(_start)

MEMORY
{
    FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 256K
    RAM (rwx)  : ORIGIN = 0x20000000, LENGTH = 32K
}

_estack = ORIGIN(RAM) + LENGTH(RAM);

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
