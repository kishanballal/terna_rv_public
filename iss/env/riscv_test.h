/* Minimal riscv-tests environment for rv32im_iss: no CSRs, no traps.
 * Pass: writes 1 to TOHOST. Fail: writes (test number << 1) | 1 ... but
 * never 1, so the ISS exit code says which test failed. */
#ifndef ISS_RISCV_TEST_H
#define ISS_RISCV_TEST_H

#define RVTEST_RV32U
#define RVTEST_RV64U
#define TESTNUM gp

#define RVTEST_CODE_BEGIN  \
    .section .text.init;   \
    .align 6;              \
    .globl _start;         \
_start:                    \
    li gp, 0;

#define RVTEST_CODE_END  unimp

#define RVTEST_PASS        \
    li a0, 1;              \
    li t0, 0xF0000000;     \
    sw a0, 0(t0);

#define RVTEST_FAIL        \
    slli a0, gp, 1;        \
    ori  a0, a0, 1;        \
    addi a0, a0, 2;        \
    li t0, 0xF0000000;     \
    sw a0, 0(t0);

#define RVTEST_DATA_BEGIN .data; .align 4;
#define RVTEST_DATA_END

#endif
