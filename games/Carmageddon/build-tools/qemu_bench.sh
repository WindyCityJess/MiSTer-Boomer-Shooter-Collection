#!/bin/bash
# The benchmark race of an ARM build on the PC, under qemu-arm (WSL): the same frames as on the
# MiSTer, to compare the pictures of two ARM builds (the timing means nothing here).
# usage: qemu_bench.sh <ARM binary (unstripped or stripped)> <outdir> [VAR=value ...]
#   DATA as in host_bench.sh (~/dethrace-data, or ~/dethrace-data/SPLATPAK)
# Prints the number of frames and the MD5 of their checksums (framecrc.txt).
SRC=${SRC:-$HOME/dethrace-mister}
BIN=$1; OUT=$2; shift 2
DATA=${DATA:-$HOME/dethrace-data}
SYSROOT=$("$HOME/ionfury/bin/arm-linux-gnueabihf-gcc" -print-sysroot)
mkdir -p "$OUT"
cd "$DATA" || exit 1
env DETHRACE_MISTER_HEADLESS=1 DETHRACE_MISTER_OUT="$OUT" DETHRACE_MISTER_SCRIPT="$SRC/bench/bench.txt" \
    DETHRACE_OPTIONS_FILE="$SRC/bench/options_full.txt" DETHRACE_MISTER_FIXED_STEP=33 DETHRACE_MISTER_FRAMECRC=1 "$@" \
    qemu-arm-static -L "$SYSROOT" "$BIN" --dir "$DATA" > "$OUT/log.txt" 2>&1
echo "$OUT: frames $(grep -c . "$OUT/framecrc.txt"), checksum $(md5sum < "$OUT/framecrc.txt" | cut -c1-32)"
grep -h "drawing on" "$OUT/log.txt"
exit 0
