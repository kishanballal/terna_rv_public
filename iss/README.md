# rv32im_iss

A small RV32IM instruction-set simulator in C (about 280 lines). It runs a
bare-metal binary, counts instruction classes and pipeline events, and turns
them into cycle estimates for three generic core styles:

| Style | Model |
|---|---|
| single | every instruction 1 cycle |
| pipe5 | 5-stage in-order, full forwarding, branches resolved in EX: +1 per load-use hazard, +2 per taken branch or jump |
| multi | non-pipelined FSM core: ALU 4, load 5, store 4, branch 3, jump 4 |

MUL costs `-M n` extra cycles (default 0, a single-cycle multiplier) and
DIV/REM 32 extra. It is a cycle *estimator*, not a model of a specific core.

```bash
gcc -O2 -o rv32im_iss rv32im_iss.c
./rv32im_iss [-m] [-q] [-M mul_cycles] program.bin
```

- `-m` allows M-extension instructions. Without it they stop the run, which
  proves an RV32I build really has no multiply.
- `-q` prints one CSV line: exit code, instructions, single, pipe5, multi, multiplies.

Program interface (stores to these addresses): `0xF0000000` ends the run with
the stored value as exit code (1 = pass), `0xF0000004` = 1/2 starts/stops a
measurement window, `0xF0000008` prints a character.

## riscv-tests

All rv32ui and rv32um tests pass (49 in the upstream suite as of December 2026), using the minimal environment in `env/`
(no CSRs, pass/fail through a store to 0xF0000000):

```bash
git clone --depth 1 https://github.com/riscv-software-src/riscv-tests.git /tmp/rt
gcc -O2 -o /tmp/rv32im_iss rv32im_iss.c
for t in /tmp/rt/isa/rv32ui/*.S /tmp/rt/isa/rv32um/*.S; do
  n=$(basename $t .S); case $n in fence_i|ma_data) continue;; esac
  clang --target=riscv32 -march=rv32im -mabi=ilp32 -nostdlib -static -fuse-ld=lld \
    -Ienv -I/tmp/rt/isa/macros/scalar -Tenv/link.ld $t -o /tmp/$n.elf
  llvm-objcopy -O binary /tmp/$n.elf /tmp/$n.bin
  /tmp/rv32im_iss -m -q /tmp/$n.bin > /dev/null && echo "PASS $n" || echo "FAIL $n"
done
```

`fence_i` (self-modifying code) and `ma_data` (misaligned access, which this
simulator traps on purpose) are skipped.
