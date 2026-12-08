#!/bin/bash
# The Pinedra backend's benchmark and fingerprint (mister/pndbench.cpp, PINEDRA.md "Speed"): builds it for the PC and
# for the MiSTer's ARM (static, so qemu-arm runs it too) against a stub libGL, with the backend's flags of
# tools/build_pinedra.sh. Pinedra port, 2026-12-08.
# usage: tools/pndbench.sh [out dir] [backend .cpp]      (WSL; default out ~/ionfury/third/turok-pndbench)
#   <out>/pndbench time 200     the PC's figures          <out>/pndbench hash      the fingerprint of one frame
#   qemu-arm-static <out>/pndbench_arm hash              the ARM build's fingerprint (must equal the PC's)
#   scp <out>/pndbench_arm root@<mister>:/tmp/ && ssh root@<mister> /tmp/pndbench_arm time 50   the ARM's figures
# env: TREE (the turok-port tree, for gfx_cc and the API header; default ~/ionfury/third/turok-port), GLINC, CROSS, OPT
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
OUT=${1:-$HOME/ionfury/third/turok-pndbench}
BACKEND=${2:-$HERE/../mister/gfx_pinedra.cpp}
TREE=${TREE:-$HOME/ionfury/third/turok-port}
GLINC=${GLINC:-$HOME/pinedra/glinc}
CROSS=${CROSS:-arm-linux-gnueabihf}
OPT=${OPT:--O2}
export PATH=$HOME/ionfury/bin:$PATH
mkdir -p "$OUT/src"
# the backend and its header side by side (the header from this folder), Fast3D's combiner features from the tree
cp "$BACKEND" "$OUT/src/gfx_pinedra.cpp"
cp "$HERE/../mister/gfx_pinedra.h" "$HERE/../mister/pndbench.cpp" "$OUT/src/"
I="-I$OUT/src -I$TREE/port/fast3d -I$TREE/lib/ultralib/include -idirafter $GLINC"
SRCS="$OUT/src/pndbench.cpp $OUT/src/gfx_pinedra.cpp $TREE/port/fast3d/gfx_cc.cpp"
g++ -std=gnu++20 $OPT -g $I -w $SRCS -lm -o "$OUT/pndbench"
echo "built $OUT/pndbench (PC)"
$CROSS-g++ -std=gnu++20 -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard $OPT -g -static $I -w $SRCS -lm -o "$OUT/pndbench_arm"
echo "built $OUT/pndbench_arm (ARM, static)"
