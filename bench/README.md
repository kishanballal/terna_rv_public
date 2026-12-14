# INT8 baseline benchmark

Runs the INT8 baseline models on `../iss/rv32im_iss` and prints cycles per
inference. Every logit is checked against the Python integer reference.

```bash
cd bench
make -f bench.mk
```

Needs clang 15 or newer with the riscv32 target, ld.lld and llvm-objcopy
(Ubuntu: `sudo apt install clang lld llvm`), plus gcc for the simulator.

| File | What it is |
|---|---|
| `bench_main.c` | Runs the built-in test inputs, marks the start and end of each inference, checks every logit |
| `mnist_test_vectors.h`, `kws_test_vectors.h` | Test inputs and expected INT8 logits (32 MNIST images, 12 keyword clips) |
| `crt0.S`, `link.ld`, `rt.c` | Bare-metal start-up, 4 MB memory map at address 0, software multiply and memset/memcpy |
| `run_bench.py` | Runs all binaries on the simulator and prints the table |

The same `.bin` files can run on an RTL core that treats a store to
0xF0000004 as a no-op (or a cycle-counter trigger) and a store to 0xF0000000
as the end of the test.
