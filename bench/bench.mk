# Cycles per inference for the INT8 baselines on the RV32IM ISS.
#   make -f bench.mk        build the ISS and all programs, run them, print a table
# Needs clang with the riscv32 target, ld.lld and llvm-objcopy, plus a host gcc.
RVCC    ?= clang
OBJCOPY ?= llvm-objcopy
HOSTCC  ?= gcc
CFLAGS  := --target=riscv32 -mabi=ilp32 -O2 -ffreestanding -fno-builtin -nostdlib -static \
           -fuse-ld=lld -I. -I../baseline/mnist -I../baseline/kws -T link.ld
B       := build
ISS     := $(B)/rv32im_iss

CONFIGS := mnist_int8_m mnist_int8_nomul kws_int8_m kws_int8_nomul

src_mnist := crt0.S bench_main.c rt.c ../baseline/mnist/int8_infer.c
src_kws   := crt0.S bench_main.c rt.c ../baseline/kws/kws_int8_infer.c

.PHONY: all run clean
all: run

$(ISS): ../iss/rv32im_iss.c
	@mkdir -p $(B)
	$(HOSTCC) -O2 -Wall -o $@ $<

$(B)/mnist_int8_m.elf:     $(src_mnist) ; @mkdir -p $(B); $(RVCC) $(CFLAGS) -march=rv32im $^ -o $@
$(B)/mnist_int8_nomul.elf: $(src_mnist) ; @mkdir -p $(B); $(RVCC) $(CFLAGS) -march=rv32i  $^ -o $@
$(B)/kws_int8_m.elf:       $(src_kws)   ; @mkdir -p $(B); $(RVCC) $(CFLAGS) -march=rv32im -DBENCH_KWS $^ -o $@
$(B)/kws_int8_nomul.elf:   $(src_kws)   ; @mkdir -p $(B); $(RVCC) $(CFLAGS) -march=rv32i  -DBENCH_KWS $^ -o $@

$(B)/%.bin: $(B)/%.elf ; $(OBJCOPY) -O binary $< $@

run: $(ISS) $(addprefix $(B)/,$(addsuffix .bin,$(CONFIGS)))
	@python3 run_bench.py $(B)

clean: ; rm -rf $(B)
