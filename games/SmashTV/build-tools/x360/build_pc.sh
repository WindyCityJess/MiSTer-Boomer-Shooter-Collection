#!/bin/bash
# build_pc.sh: WSL, the translated Xbox 360 program with its first host, for the PC.
#   bash build_pc.sh          translate (ppc2c.py), compile what changed, link ~/x360recomp/out/rt
# The generated C is copied to ~/x360recomp/gen (compiling from /mnt/c is slow); objects in ~/x360recomp/obj.
# MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
GAME=$(cd "$HERE/../.." && pwd)
W=~/x360recomp
mkdir -p $W/gen $W/obj $W/out
python3 "$HERE/ppc2c.py" "$GAME/data/x360/xex/image.bin" $W/gen.new --files ${FILES:-48} | head -4
# only changed files are replaced, so only they compile again
for f in $W/gen.new/*; do
    b=$(basename $f)
    cmp -s $f $W/gen/$b || cp -f $f $W/gen/$b
done
# files of an earlier translation that this one no longer has
for f in $W/gen/ppc_*.c; do
    [ -f $W/gen.new/$(basename $f) ] || rm -f $f $W/obj/$(basename ${f%.c}).o
done
cp -f "$HERE/rt/ppc.h" $W/gen/ppc.h.new; cmp -s $W/gen/ppc.h.new $W/gen/ppc.h || cp -f $W/gen/ppc.h.new $W/gen/ppc.h
CC=${CC:-gcc}
FLAGS="-O1 -fno-strict-aliasing -fwrapv -w -I$W/gen"
compile() {
    src=$1; obj=$W/obj/$(basename ${src%.c}).o
    if [ ! -f $obj ] || [ $src -nt $obj ] || [ $W/gen/ppc.h -nt $obj ]; then
        $CC $FLAGS -c $src -o $obj || exit 1
    fi
}
export -f compile; export W CC FLAGS
ls $W/gen/ppc_*.c | xargs -P 8 -I{} bash -c 'compile {}'
for f in "$HERE"/rt/rt_*.c "$HERE"/rt/ppc_vmx.c; do   # (rt_*.c: main, kernel, video, xam, texture)
    $CC -O1 -g -fno-strict-aliasing -Wall -Wno-unused-function -I"$HERE/rt" -c "$f" -o $W/obj/$(basename ${f%.c}).o
done
$CC -o $W/out/rt $W/obj/*.o -lm -lpthread
ls -la $W/out/rt
