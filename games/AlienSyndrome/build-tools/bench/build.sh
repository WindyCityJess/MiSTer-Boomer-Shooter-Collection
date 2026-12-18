#!/bin/bash
# Builds the software rendering speed test: a PC binary (to check the picture) and a MiSTer ARM binary.
# WSL, cross toolchain in ~/ionfury/bin (as the other ports).
#   build.sh [outdir]   -> <outdir>/swr_bench.pc and <outdir>/swr_bench.arm   (default outdir: ~/aliensyndrome)
set -e
T=$(cd "$(dirname "$0")" && pwd)
OUT=${1:-$HOME/aliensyndrome}
mkdir -p "$OUT"
gcc -O2 -Wall -Wextra -o "$OUT/swr_bench.pc" "$T/swr_bench.c" -lm
export PATH=$HOME/ionfury/bin:$PATH
arm-linux-gnueabihf-gcc -O2 -Wall -Wextra -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -static \
    -o "$OUT/swr_bench.arm" "$T/swr_bench.c" -lm
arm-linux-gnueabihf-strip "$OUT/swr_bench.arm"
ls -l "$OUT"/swr_bench.*
