.section .text.start,"ax"
.globl _start
_start:
    la sp, __stack_top
    call bench
    li t0, 0x10000004
    sw a0, 0(t0)
1:  j 1b
