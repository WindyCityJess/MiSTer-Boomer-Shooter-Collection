#!/bin/bash
# build_arm.sh: WSL, the translated Xbox 360 program with the headless runtime for the MiSTer's 32-bit ARM
# (Cortex-A9), from the C that build_pc.sh has translated (~/x360recomp/gen). Output ~/x360recomp/out/rt.arm.
# Cross toolchain ~/ionfury/bin as the other ports. MiSTer_Tools, WindyCityJess 2026-12-19.
# Developed with the assistance of AI.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
W=~/x360recomp
export PATH=$HOME/ionfury/bin:$PATH
CC=arm-linux-gnueabihf-gcc
mkdir -p $W/obj-arm $W/out
FLAGS="${OPT:--O2} -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -fno-strict-aliasing -fwrapv -w -I$W/gen"
compile() {
    src=$1; obj=$W/obj-arm/$(basename ${src%.c}).o
    if [ ! -f $obj ] || [ $src -nt $obj ] || [ $W/gen/ppc.h -nt $obj ] || [ $W/gen/ppc_vmx_inline.h -nt $obj ]; then
        $CC $FLAGS -c $src -o $obj || exit 1
    fi
}
export -f compile; export W CC FLAGS
for f in $W/obj-arm/ppc_*.o; do [ -f $W/gen/$(basename ${f%.o}).c ] || rm -f $f; done
ls $W/gen/ppc_*.c | xargs -P 8 -I{} bash -c 'compile {}'
for f in "$HERE"/rt/rt_*.c; do
    $CC -O2 -D_FILE_OFFSET_BITS=64 -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -fno-strict-aliasing -Wall -Wno-unused-function -I"$HERE/rt" -I$W/gen -c "$f" -o $W/obj-arm/$(basename ${f%.c}).o
done
# static: the profile then names the C library's functions too
$CC -static -o $W/out/rt.arm $W/obj-arm/*.o -lm -lpthread
arm-linux-gnueabihf-strip -o $W/out/rt.arm.stripped $W/out/rt.arm
ls -la $W/out/rt.arm $W/out/rt.arm.stripped
