#!/bin/bash
# The Fast3D interpreter's A/B check and timing (mister/f3dtest.cpp, PINEDRA.md "Round 5"): builds f3dtest for the ARM
# (static, so qemu-arm runs it) twice, with the Pinedra renderer against pndbench.cpp's stub GL and with the software
# rasterizer (the hybrid build's), from one patched turok-port tree's gfx_pc.cpp. Pinedra port, 2026-12-09.
# usage: tools/f3dtest.sh <patched turok-port tree> <out dir>
#   -> <out>/f3dtest_pnd, <out>/f3dtest_soft;  qemu-arm-static <out>/f3dtest_pnd 3   (and _soft)
# Compare the printed fingerprints of two trees (an interpreter change before and after): they must be equal.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
T=${1:?usage: f3dtest.sh <patched turok-port tree> <out dir>}
OUT=${2:?usage: f3dtest.sh <patched turok-port tree> <out dir>}
GLINC=${GLINC:-$HOME/pinedra/glinc}
CROSS=${CROSS:-arm-linux-gnueabihf}
OPT=${OPT:--O2}
export PATH=$HOME/ionfury/bin:$PATH
mkdir -p "$OUT/obj"
ARM="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard"
D="-DPLATFORM_PORT=1 -D_LANGUAGE_C=1 -DF3DEX_GBI -DN_MICRO -DNDEBUG"
I="-I$HERE/../mister -I$T/port/fast3d -I$T/port/fast3d/shaders -I$T/lib/ultralib/include -I$T/port/include"
CXX="$CROSS-g++ -std=gnu++20 $ARM $OPT -g $D $I -w"
CC="$CROSS-gcc $ARM $OPT -g $D -I$T/lib/ultralib/include -I$T/lib/ultralib/include/PRinternal -I$T/port/include -I$T/lib/ultralib/include/PR -w"
# the parts both share: the interpreter, the combiner features, the matrix helpers
$CXX -c "$T/port/fast3d/gfx_pc.cpp" -o "$OUT/obj/gfx_pc.o"
$CXX -c "$T/port/fast3d/gfx_cc.cpp" -o "$OUT/obj/gfx_cc.o"
for f in mtxutil perspective; do $CC -c "$T/lib/ultralib/src/gu/$f.c" -o "$OUT/obj/gu_$f.o"; done
COMMON="$OUT/obj/gfx_pc.o $OUT/obj/gfx_cc.o $OUT/obj/gu_mtxutil.o $OUT/obj/gu_perspective.o"
# the Pinedra renderer with the stub GL
$CXX -DF3DTEST_PINEDRA -idirafter "$GLINC" "$HERE/../mister/f3dtest.cpp" "$HERE/../mister/gfx_pinedra.cpp" $COMMON \
    -static -lm -lpthread -o "$OUT/f3dtest_pnd"
# the software rasterizer (the tree's copy, as the hybrid build compiles it; SOFT_O: an object of it built before)
SOFT_O=${SOFT_O:-$OUT/obj/gfx_soft.o}
[ -f "$SOFT_O" ] || $CXX -c "$T/port/fast3d/gfx_soft.cpp" -o "$SOFT_O"
$CXX "$HERE/../mister/f3dtest.cpp" "$SOFT_O" $COMMON -static -lm -lpthread -o "$OUT/f3dtest_soft"
echo "built $OUT/f3dtest_pnd $OUT/f3dtest_soft"
