#!/bin/bash
# test_present.sh [out]: builds test_present for the MiSTer's ARM (present_rows.h's NEON row conversions against the
# loops as they were: the same pixels for every width and position, and the time of each). The program needs NEON:
# copy <out> to the MiSTer and run it there (a few seconds), or run it here when qemu-arm is installed.
# WindyCityJess, 2026-12-23.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
OUT=${1:-/tmp/test_present}
export PATH=$HOME/ionfury/bin:$PATH
arm-linux-gnueabihf-gcc -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -std=gnu11 -O2 -Wall -static -o "$OUT" "$HERE/test_present.c"
echo "built $OUT"
if command -v qemu-arm > /dev/null; then qemu-arm "$OUT"; elif command -v qemu-arm-static > /dev/null; then qemu-arm-static "$OUT"; else echo "no qemu-arm here: run it on the MiSTer"; fi
