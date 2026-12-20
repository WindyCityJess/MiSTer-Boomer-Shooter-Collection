#!/bin/bash
# build_pc.sh: WSL, the translated Xbox 360 program with its first host, for the PC.
#   bash build_pc.sh          translate (ppc2c.py), compile what changed, link ~/x360recomp/out/rt
# The generated C is copied to ~/x360recomp/gen (compiling from /mnt/c is slow); objects in ~/x360recomp/obj.
# MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
GAME=$(cd "$HERE/../.." && pwd)
W=${X360_W:-~/x360recomp}       # X360_W: another work folder (a study build beside the main one)
mkdir -p $W/gen $W/obj $W/out
# The list of the program's jump tables, when there is one beside the image: the TOML written by XenonAnalyse (of the
# XenonRecomp project) for the player's own executable:  XenonAnalyse default.xex data/x360/xex/switch_tables.toml
TABLES=
[ -f "$GAME/data/x360/xex/switch_tables.toml" ] && TABLES="--tables $GAME/data/x360/xex/switch_tables.toml"
python3 "$HERE/ppc2c.py" "$GAME/data/x360/xex/image.bin" $W/gen.new --files ${FILES:-96} $TABLES $PPC2C_ARGS | head -4
# the vector helpers as inline functions for the translated code, from the tested rt/ppc_vmx.c
python3 "$HERE/make_vmx_inline.py" "$HERE/rt/ppc_vmx.c" $W/gen.new/ppc_vmx_inline.h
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
    if [ ! -f $obj ] || [ $src -nt $obj ] || [ $W/gen/ppc.h -nt $obj ] || [ $W/gen/ppc_vmx_inline.h -nt $obj ]; then
        $CC $FLAGS -c $src -o $obj || exit 1
    fi
}
export -f compile; export W CC FLAGS
ls $W/gen/ppc_*.c | xargs -P 8 -I{} bash -c 'compile {}'
for f in "$HERE"/rt/rt_*.c; do   # (main, kernel, video, xam, texture, audio)
    $CC -O1 -g -fno-strict-aliasing -Wall -Wno-unused-function -I"$HERE/rt" -c "$f" -o $W/obj/$(basename ${f%.c}).o
done
# X360_FRONT=1: with the MiSTer front end's logic (games/SmashTV/x360core/mister_x360.c built without the library
# and the core): its start script, pause, cheats and saved games can then be tested on the PC (X360_TEST)
rm -f $W/obj/mister_x360.o
[ -n "$X360_FRONT" ] && $CC -O1 -g -DX360_PC -fno-strict-aliasing -Wall -Wno-unused-function -I"$HERE/rt" -I$W/gen     -I"$GAME/../../shared/Hybrid_MiSTer/hps" -c "$GAME/x360core/mister_x360.c" -o $W/obj/mister_x360.o
$CC -o $W/out/rt $W/obj/*.o -lm -lpthread
ls -la $W/out/rt
