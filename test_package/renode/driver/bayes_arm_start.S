.syntax unified
.thumb

.section .vectors, "a"
.word _estack
.word reset_handler

.section .text.reset_handler, "ax"
.thumb_func
.global reset_handler
reset_handler:
    ldr r0, =_sidata
    ldr r1, =_sdata
    ldr r2, =_edata
1:
    cmp r1, r2
    bcs 2f
    ldr r3, [r0]
    str r3, [r1]
    adds r0, #4
    adds r1, #4
    b 1b
2:
    ldr r1, =_sbss
    ldr r2, =_ebss
    movs r3, #0
3:
    cmp r1, r2
    bcs 4f
    str r3, [r1]
    adds r1, #4
    b 3b
4:
    ldr r0, =_heap_limit
    ldr r1, =0x51accafe
    str r1, [r0]
    bl __libc_init_array
    bl main
    bl arm_exit
5:
    b 5b
