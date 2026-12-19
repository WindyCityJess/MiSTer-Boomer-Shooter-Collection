#!/bin/bash
# run_arm_qemu.sh [seconds] [pad script] [dump frames]: WSL, the ARM build of the translated Xbox 360 program under
# qemu's user-mode emulation: a check that the 32-bit build behaves as the PC's (it is many times slower there).
# MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
HERE=$(cd "$(dirname "$0")" && pwd)
GAME=$(cd "$HERE/../.." && pwd)
W=~/x360recomp
export PATH=$HOME/ionfury/bin:$PATH
mkdir -p $W/save-arm
rm -f $W/save-arm/tex_*.ppm
RT_SECONDS=${1:-60} RT_PAD="$2" RT_DUMP="$3" qemu-arm-static -L "$(arm-linux-gnueabihf-gcc -print-sysroot)" $W/out/rt.arm \
    "$GAME/data/x360/xex/image.bin" "$GAME/data/x360" $W/save-arm > $W/run-arm.log 2>&1
echo "exit $?"
grep -v "file opened\|thread . created\|^rt: thread\|not written\|a draw uses" $W/run-arm.log | tail -${LINES_SHOWN:-12} | cut -c1-180
grep -c "file opened" $W/run-arm.log
