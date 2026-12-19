#!/bin/bash
# Headless PC test of the MiSTer front end: N frames of attract mode in both playfields, the time per frame and
# the last frame as a PNG (as the core would get it, 640x240; the PNG doubles the lines). test_pc.sh [frames] [outdir]
S=${STV_HOME:-$HOME/smashtv}
T=$(cd "$(dirname "$0")" && pwd)
N=${1:-3000}
OUT=${2:-$S/shots}; mkdir -p "$OUT"
for mode in classic widescreen; do
    rm -rf "$S/testdata-$mode"
    "$S/out/smashtv.pc" --rom="$S/rom/smashtv.zip" --data="$S/testdata-$mode" --$mode --frames=$N --benchmark \
        --shot="$OUT/$mode.ppm" 2>&1 | tail -3
    python3 "$T/ppm2png.py" "$OUT/$mode.ppm" "$OUT/$mode.png" 1 2
done
ls -la "$OUT"
