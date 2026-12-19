#!/bin/bash
# The MiSTer rasterizer against the port's reference, on the PC (WSL): build-tools/test_gpu_fast.c.
#   test_gpu_fast.sh [count] [seed]
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
ARR=${ARR:-$HOME/alienres/arr}
OUT=${OUT:-$HOME/alienres/test}
mkdir -p "$OUT"
gcc -O2 -g -std=gnu11 -fno-strict-aliasing -w -I"$ARR/src/runtime" -I"$ARR/src/hw" \
    "$HERE/test_gpu_fast.c" "$HERE/../mister/gpu_fast.c" "$ARR/src/hw/gpu_sw.c" -o "$OUT/test_gpu_fast"
"$OUT/test_gpu_fast" "$@"
