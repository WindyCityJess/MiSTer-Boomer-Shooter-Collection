#!/bin/bash
# The rasterizer benchmark (mister/softbench.cpp) for the PC and for the MiSTer's ARM, from the same sources
# the game is built from (WindyCityJess, written with AI assistance, 2026-12-04). As tools/build_mister.sh:
# the WSL cross toolchain in ~/ionfury/bin; the rasterizer is taken from this folder's mister/ copy.
# usage: tools/build_softbench.sh <turok-port tree> [out dir]   -> <out>/softbench (PC), <out>/softbench_arm (MiSTer)
#   then: scp softbench_arm root@<mister>:/tmp/ && ssh root@<mister> /tmp/softbench_arm 20
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC=${1:?usage: build_softbench.sh <turok-port tree> [out dir]}
OUT=${2:-$HOME/ionfury/third/turok-build}
CROSS=${CROSS:-arm-linux-gnueabihf}
OPT=${OPT:--O2}
export PATH=$HOME/ionfury/bin:$PATH
mkdir -p "$OUT"
cd "$SRC"
# this folder's rasterizer into the tree (the game build does the same through patch_turok_mister.py)
cp -p "$HERE/../mister/gfx_soft.cpp" port/fast3d/gfx_soft.cpp
cp -p "$HERE/../mister/gfx_soft.h" port/fast3d/gfx_soft.h
D="-DGFX_USE_MISTER -DPLATFORM_PORT=1 -D_LANGUAGE_C=1 -DF3DEX_GBI -DN_MICRO -DNDEBUG"
I="-Ilib/ultralib/include -Iport/fast3d -Iport/fast3d/shaders -Iport/include"
SRCS="$HERE/../mister/softbench.cpp port/fast3d/gfx_soft.cpp port/fast3d/gfx_cc.cpp"
g++ -std=gnu++20 $OPT -g $D $I -w $SRCS -lm -lpthread -o "$OUT/softbench" && echo "built $OUT/softbench (PC)"
if command -v $CROSS-g++ >/dev/null; then
    $CROSS-g++ -std=gnu++20 $OPT -g -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -no-pie -static-libstdc++ -static-libgcc \
        $D $I -w $SRCS -lm -lpthread -o "$OUT/softbench_arm" && echo "built $OUT/softbench_arm (MiSTer)"
else
    echo "no $CROSS-g++: the ARM benchmark was not built"
fi
