#!/bin/bash
# Alien Resurrection for the MiSTer hybrid core (WindyCityJess, 2026-12-12, developed with the assistance of AI).
# DiegoDeDios/AlienReRecomp (MIT) with the MiSTer front end mister/mister_main.c and the hybrid library's
# sources, cross-compiled in WSL with the collection's toolchain (~/ionfury/bin, gcc 14, Cortex-A9 + NEON).
#
#   build_mister.sh [recompiled|interpreted] [out dir]
#
# recompiled (default) needs src/gen from the port's tools/regen.sh (run on your own disc; the generated C is
# derived from the game: personal use only, never committed or published). interpreted builds without it and
# reads the game's code from the disc at run time (slower).
# Output: <out>/alienres (stripped), alienres.sym (for addr2line / gdb).
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
PORT="$(dirname "$HERE")"
MODE=${1:-recompiled}
ARR=${ARR:-$HOME/alienres/arr}
OUT=${2:-$HOME/alienres/mister-$MODE}
HYB=${HYB:-$PORT/../../shared/Hybrid_MiSTer}
export PATH=$HOME/ionfury/bin:$PATH
CROSS=${CROSS:-arm-linux-gnueabihf}
CC=${CC_OVERRIDE:-$CROSS-gcc}
ARM=${ARM_FLAGS:--mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard}

python3 -I "$HERE/patch_alienres_mister.py" "$ARR"
rm -rf "$OUT/obj"
mkdir -p "$OUT/obj/rt" "$OUT/obj/gen" "$OUT/obj/hyb"
DEFS="-DMISTER_HYBRID"
[ "$MODE" = interpreted ] && DEFS="$DEFS -DGAME_CODE_INTERPRETED"
python3 -I "$HERE/gen_overrides.py" "$ARR" "$OUT/overrides_table.c" $([ "$MODE" = interpreted ] && echo --interpreted)

CFLAGS="$ARM -std=gnu11 -O2 -g -funwind-tables -fno-strict-aliasing -Wall -Wno-unused-parameter -Wno-unused-function $DEFS"
INC="-I$ARR/src/runtime -I$ARR/src/hw -I$ARR/src/platform -I$HYB/hps -I$HERE"   # build-tools/: mdec_idct_neon.h for hw/mdec.c

RT="runtime/cpu.c runtime/bus.c runtime/bios.c runtime/gte.c runtime/interp.c runtime/verify.c
 runtime/widescreen.c runtime/automap.c runtime/native.c runtime/region.c runtime/pgxp.c runtime/disc.c
 runtime/memcard.c runtime/savestate.c hw/dma.c hw/timers.c hw/gpu.c hw/texrep.c hw/gpu_sw.c hw/cdrom.c
 hw/spu.c hw/sio.c hw/mdec.c platform/discinfo.c"
pids=()
for f in $RT; do
    $CC $CFLAGS $INC -c "$ARR/src/$f" -o "$OUT/obj/rt/$(echo "$f" | tr / _ | sed 's/\.c$/.o/')" & pids+=($!)
done
$CC $CFLAGS $INC -c "$OUT/overrides_table.c" -o "$OUT/obj/rt/overrides_table.o" & pids+=($!)
$CC $CFLAGS $INC -c "$PORT/mister/mister_main.c" -o "$OUT/obj/rt/mister_main.o" & pids+=($!)
$CC $CFLAGS -O3 $INC -c "$PORT/mister/gpu_fast.c" -o "$OUT/obj/rt/gpu_fast.o" & pids+=($!)
$CC $CFLAGS $INC -c "$PORT/mister/gpu_thread.c" -o "$OUT/obj/rt/gpu_thread.o" & pids+=($!)
for f in "$HYB"/hps/*.c; do
    $CC $ARM -O2 -g -w -I"$HYB/hps" -c "$f" -o "$OUT/obj/hyb/$(basename "$f" .c).o" & pids+=($!)
done
GEN=""
if [ "$MODE" = recompiled ]; then
    [ -d "$ARR/src/gen/alien" ] || { echo "src/gen missing: run tools/regen.sh in $ARR first" >&2; exit 1; }
    for f in "$ARR"/src/gen/alien/*.c "$ARR"/src/gen/slus/*.c; do
        o="$OUT/obj/gen/$(basename "$(dirname "$f")")_$(basename "$f" .c).o"
        GEN="$GEN $o"
        $CC $ARM -std=gnu11 -O2 -fno-strict-aliasing -w $DEFS -I"$ARR/src/runtime" -c "$f" -o "$o" & pids+=($!)
        # keep at most 8 compilers at once
        while [ "$(jobs -rp | wc -l)" -ge 8 ]; do wait -n; done
    done
else
    $CC $CFLAGS $INC -c "$ARR/src/runtime/nogen.c" -o "$OUT/obj/gen/nogen.o" & pids+=($!)
    GEN="$OUT/obj/gen/nogen.o"
fi
# every compiler's result: an object that failed is missing, and the link below stops on it
wait

$CC $ARM -o "$OUT/alienres.sym" "$OUT"/obj/rt/*.o $GEN "$OUT"/obj/hyb/*.o -no-pie -rdynamic -lpthread -lm -lrt -ldl
$CROSS-strip -o "$OUT/alienres" "$OUT/alienres.sym" 2>/dev/null || cp "$OUT/alienres.sym" "$OUT/alienres"
ls -la "$OUT/alienres"
md5sum "$OUT/alienres"
