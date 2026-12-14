#!/usr/bin/env bash
# Checks that the TernaRV toolchain is installed. Run inside WSL:
#   bash scripts/check_tools.sh
# Exit code is the number of missing required tools.

missing=0

check() { # check <required|optional> <label> <command> [version-args...]
  local level="$1" label="$2" cmd="$3"; shift 3
  if command -v "$cmd" >/dev/null 2>&1; then
    local ver
    ver="$("$cmd" "$@" 2>&1 | head -n 1)"
    printf '  OK       %-24s %s\n' "$label" "$ver"
  elif [ "$level" = required ]; then
    printf '  MISSING  %-24s (%s not on PATH)\n' "$label" "$cmd"
    missing=$((missing + 1))
  else
    printf '  later    %-24s (%s not on PATH, optional for now)\n' "$label" "$cmd"
  fi
}

pymod() { # pymod <required|optional> <module>
  local level="$1" mod="$2"
  if python3 -c "import $mod" >/dev/null 2>&1; then
    printf '  OK       %-24s %s\n' "python: $mod" \
      "$(python3 -c "import $mod; print(getattr($mod, '__version__', ''))" 2>/dev/null)"
  elif [ "$level" = required ]; then
    printf '  MISSING  %-24s (pip install -r model/requirements.txt)\n' "python: $mod"
    missing=$((missing + 1))
  else
    printf '  later    %-24s\n' "python: $mod"
  fi
}

echo "Build basics"
check required "git"        git --version
check required "make"       make --version
check required "gcc (host)" gcc --version
check required "python3"    python3 --version

echo "Simulation and synthesis"
check required "Verilator"      verilator --version
check required "Icarus Verilog" iverilog -V
check required "GTKWave"        gtkwave --version
check required "Yosys"          yosys -V

echo "RISC-V software"
if command -v riscv-none-elf-gcc >/dev/null 2>&1; then
  check required "RISC-V GCC" riscv-none-elf-gcc --version
elif command -v riscv32-unknown-elf-gcc >/dev/null 2>&1; then
  check required "RISC-V GCC" riscv32-unknown-elf-gcc --version
else
  check required "RISC-V GCC" riscv64-unknown-elf-gcc --version
fi
if command -v spike >/dev/null 2>&1; then
  printf '  OK       %-24s %s\n' "Spike" "$(command -v spike)"
else
  printf '  MISSING  %-24s (spike not on PATH)\n' "Spike"
  missing=$((missing + 1))
fi

echo "Python packages"
pymod required numpy
pymod required torch
pymod required torchvision
pymod required cocotb
pymod required pytest

echo "Later phases"
check optional "OpenLane"  openlane --version
check optional "OpenROAD"  openroad -version
check optional "Docker"    docker --version

echo "Path check"
case "$PWD" in
  *" "*) echo "  WARNING  The current path contains a space. Rename the folder; make-based flows break on spaces." ;;
  *)     echo "  OK       No spaces in the current path" ;;
esac

echo
if [ "$missing" -eq 0 ]; then
  echo "All required tools found. Vivado is checked separately on Windows."
else
  echo "$missing required tool(s) missing. See docs/SETUP_WINDOWS.md."
fi
exit "$missing"
