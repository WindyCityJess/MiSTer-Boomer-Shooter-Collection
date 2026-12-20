#!/bin/bash
# build_arm_pgo.sh gen | use: WSL, the ARM build of the translated program with the compiler guided by a profile
# of a real run (GCC's -fprofile-generate / -fprofile-use), from the C in ~/x360recomp/gen.
#
#   bash build_arm_pgo.sh gen    -> ~/x360recomp/out/rt.arm.pgogen: the counting build. Run it on the MiSTer for a
#                                   minute of the game with GCOV_PREFIX=/tmp/pgo (it writes its counts when it
#                                   ends: /tmp/pgo/home/.../obj-arm-pgo/*.gcda), and copy those *.gcda files into
#                                   ~/x360recomp/obj-arm-pgo/
#   bash build_arm_pgo.sh use    -> ~/x360recomp/out/rt.arm (and .stripped): compiled with those counts
#
# The counts belong to one translation: after any change to the generated C both steps are done again.
# MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
W=~/x360recomp
export PATH=$HOME/ionfury/bin:$PATH
CC=arm-linux-gnueabihf-gcc
MODE=${1:?gen or use}
O=$W/obj-arm-pgo
mkdir -p $O $W/out
case $MODE in
    gen) PGO="-fprofile-generate -fprofile-update=single"; rm -f $O/*.gcda $O/*.o ;;
    use) PGO="-fprofile-use -fprofile-correction -Wno-missing-profile"; rm -f $O/*.o
         [ "$(ls $O/*.gcda 2>/dev/null | wc -l)" -gt 0 ] || { echo "no counts (*.gcda) in $O: run the gen build on the MiSTer first"; exit 1; } ;;
    *) echo "gen or use"; exit 1 ;;
esac
FLAGS="-O2 $PGO -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -fno-strict-aliasing -fwrapv -w -I$W/gen"
compile() { $CC $FLAGS -c $1 -o $O/$(basename ${1%.c}).o || exit 1; }
export -f compile; export O CC FLAGS
ls $W/gen/ppc_*.c | xargs -P 8 -I{} bash -c 'compile {}'
# (the runtime itself is compiled without counting: little of the time is there)
for f in "$HERE"/rt/rt_*.c; do
    $CC -O2 -D_FILE_OFFSET_BITS=64 -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -fno-strict-aliasing -Wall -Wno-unused-function -I"$HERE/rt" -I$W/gen -c "$f" -o $O/$(basename ${f%.c}).o
done
if [ $MODE = gen ]; then
    $CC -static -fprofile-generate -o $W/out/rt.arm.pgogen $O/*.o -lm -lpthread
    ls -la $W/out/rt.arm.pgogen
else
    $CC -static -o $W/out/rt.arm $O/*.o -lm -lpthread
    arm-linux-gnueabihf-strip -o $W/out/rt.arm.stripped $W/out/rt.arm
    ls -la $W/out/rt.arm $W/out/rt.arm.stripped
fi
