    .section .text.init
    .globl _start
_start:
    la   sp, _stack_top
    la   t0, __bss_start
    la   t1, __bss_end
1:  bgeu t0, t1, 2f
    sw   zero, 0(t0)
    addi t0, t0, 4
    j    1b
2:  call main
    addi a0, a0, 1          /* main 0 -> TOHOST 1 (pass), else >= 2 */
    li   t0, 0xF0000000
    sw   a0, 0(t0)
3:  j    3b
