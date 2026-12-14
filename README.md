# TernaRV

Custom RISC-V instructions for multiplier-free ternary neural-network
inference on a small in-order core, aimed at low-area, low-power edge AI.

Ternary networks restrict weights to -1, 0 and +1, so each multiply in a
multiply-accumulate becomes an add, a subtract or nothing. TernaRV adds a
small execution unit and a few custom instructions to an RV32I core so it can
run such networks without a hardware multiplier.

> This repository is the public part of a larger personal project. The
> extension's instruction set, RTL and the ternary training flow are not
> published yet and will be added here later. What is here is complete and
> runs on its own.

## What is in this repository

| Path | Contents |
|---|---|
| `iss/` | `rv32im_iss.c`, an RV32IM instruction-set simulator in C that passes the rv32ui and rv32um riscv-tests and reports cycle estimates for single-cycle, 5-stage and multi-cycle core styles |
| `bench/` | Bare-metal benchmark harness (crt0, linker script, runtime helpers) that runs a model on the simulator and checks every output logit |
| `baseline/mnist/` | INT8 MNIST MLP (784-128-64-10), integer-only C inference |
| `baseline/kws/` | INT8 keyword-spotting CNN (Speech Commands v0.02, 12 classes), integer-only C inference |
| `scripts/check_tools.sh` | Checks the open-source hardware and RISC-V toolchain is installed |

Quick start (Linux or WSL2, needs gcc, clang, ld.lld, llvm-objcopy):

```bash
cd bench && make -f bench.mk
```

## INT8 baseline: cycles per inference

The reference point every TernaRV result is compared against. Estimated on
`rv32im_iss`, clang 18 `-O2`, all logits match the Python integer reference.

| Model | Core | Instructions | Cycles, 5-stage pipeline estimate |
|---|---|---|---|
| MNIST MLP | RV32IM, 1-cycle multiplier | 772,277 | 1,102,204 |
| MNIST MLP | RV32I, software multiply | 14,777,966 | 19,103,837 |
| KWS CNN | RV32IM, 1-cycle multiplier | 26,098,638 | 32,349,666 |
| KWS CNN | RV32I, software multiply | 444,137,227 | 572,729,043 |

These are simulator estimates, not measurements on hardware.

## Project status

| Part | Status |
|---|---|
| RV32IM instruction-set simulator, riscv-tests | Done, in this repository |
| INT8 baselines and benchmark harness | Done, in this repository |
| Ternary models (PyTorch, quantization-aware training) | Done: 97.7% on MNIST, about 0.4 points below FP32 (5 seeds); not published yet |
| Extension execution unit (SystemVerilog) and self-checking testbench | Done, verified on Icarus Verilog and Verilator; not published yet |
| Integration into my RV32IM core | In progress |
| FPGA prototype (Artix-7) | Planned |
| SKY130 area estimate with OpenLane | Planned |

## Tools

SystemVerilog, Icarus Verilog, Verilator, Yosys, RISC-V GCC and clang,
C, Python, PyTorch.

## Author

Kishan Ballal, B.E. Electronics and Communication Engineering,
JSS Science and Technology University, Mysuru.
