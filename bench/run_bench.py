#!/usr/bin/env python3
"""Runs every benchmark binary on the ISS and prints a Markdown table.
Usage: python3 run_bench.py build"""
import os, subprocess, sys

B = sys.argv[1] if len(sys.argv) > 1 else "build"
ISS = os.path.join(B, "rv32im_iss")

CONFIGS = [
    # binary,             label,                                    M ext, MUL cycles
    ("mnist_int8_nomul", "MNIST MLP, INT8, software multiply (RV32I)", False, 0),
    ("mnist_int8_m",     "MNIST MLP, INT8, 1-cycle multiplier (RV32IM)", True, 0),
    ("mnist_int8_m",     "MNIST MLP, INT8, 32-cycle iterative multiplier (RV32IM)", True, 32),
    ("kws_int8_nomul",   "KWS CNN, INT8, software multiply (RV32I)", False, 0),
    ("kws_int8_m",       "KWS CNN, INT8, 1-cycle multiplier (RV32IM)", True, 0),
    ("kws_int8_m",       "KWS CNN, INT8, 32-cycle iterative multiplier (RV32IM)", True, 32),
]

print("| Configuration | Logits match | Instructions | Cycles, single-cycle | Cycles, 5-stage | Cycles, multi-cycle |")
print("|---|---|---|---|---|---|")
fail = 0
for name, label, m_ext, mul in CONFIGS:
    cmd = [ISS, "-q", "-M", str(mul)] + (["-m"] if m_ext else []) + [os.path.join(B, name + ".bin")]
    out = subprocess.run(cmd, capture_output=True, text=True)
    f = out.stdout.strip().split(",")
    ok = f[0] == "1"
    fail |= not ok
    print(f"| {label} | {'yes' if ok else 'NO'} | {int(f[1]):,} | {int(f[2]):,} | {int(f[3]):,} | {int(f[4]):,} |")
sys.exit(1 if fail else 0)
