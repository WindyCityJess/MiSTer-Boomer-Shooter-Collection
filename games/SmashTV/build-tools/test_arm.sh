#!/bin/bash
# The ARM program against the PC one, under qemu: the same frame after N frames (the picture as the core gets it,
# so the NEON scaler is compared with the plain one too). test_arm.sh [frames] [--classic|--widescreen]
S=${STV_HOME:-$HOME/smashtv}
N=${1:-400}
MODE=${2:---classic}
export PATH=$HOME/ionfury/bin:$PATH
SR=$(arm-linux-gnueabihf-gcc -print-sysroot)
rm -rf "$S/cmp-arm" "$S/cmp-pc"
qemu-arm-static -L "$SR" "$S/out/smashtv.arm.stripped" --rom="$S/rom/smashtv.zip" --data="$S/cmp-arm" $MODE --frames=$N \
    --shot="$S/cmp-arm/f.ppm" > /dev/null 2>&1 || { echo "the ARM program failed"; exit 1; }
"$S/out/smashtv.pc" --rom="$S/rom/smashtv.zip" --data="$S/cmp-pc" $MODE --frames=$N --shot="$S/cmp-pc/f.ppm" > /dev/null 2>&1
cmp "$S/cmp-arm/f.ppm" "$S/cmp-pc/f.ppm" && echo "ARM = PC after $N frames ($MODE)"
