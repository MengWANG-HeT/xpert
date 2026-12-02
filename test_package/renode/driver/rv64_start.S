/* RISC-V 64 裸机启动代码（纯汇编）。
 *
 * C 的 _start 会生成函数 prologue（用未初始化的 sp）并经 GOT 间接加载 _estack，
 * 裸机无动态重定位会跳飞。故启动必须用汇编：la 直接算绝对地址（medany），先设
 * sp、再清 .bss、最后 call main。.text.init 段放在最前，ENTRY(_start) 指向这里。
 */

.section .text.init, "ax"
.globl _start
.type _start, @function
_start:
    lla sp, _estack       /* sp = dram 顶（PC-relative，不经过 GOT） */
    lla a0, _sbss
    lla a1, _ebss
1:
    bgeu a0, a1, 2f       /* a0 >= a1 则清零完成 */
    sd  zero, 0(a0)
    addi a0, a0, 8
    j   1b
2:
    call main
    j   .                 /* main 不应返回；若返回则死循环 */
.size _start, . - _start
