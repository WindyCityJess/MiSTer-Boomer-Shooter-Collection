#!/bin/bash
# test_idct.sh [out]: builds test_idct for the MiSTer's ARM (the NEON inverse DCT against the original: the same
# numbers for 2,000,000 blocks, and the time of each). The program needs NEON: copy <out> to the MiSTer and run it
# there (a few seconds), or run it here when qemu-arm is installed. WindyCityJess, 2026-12-22.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
OUT=${1:-/tmp/test_idct}
export PATH=$HOME/ionfury/bin:$PATH
arm-linux-gnueabihf-gcc -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -std=gnu11 -O2 -Wall -static -o "$OUT" "$HERE/test_idct.c"
echo "built $OUT"
if command -v qemu-arm > /dev/null; then qemu-arm "$OUT"; elif command -v qemu-arm-static > /dev/null; then qemu-arm-static "$OUT"; else echo "no qemu-arm here: run it on the MiSTer"; fi
