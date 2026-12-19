#!/bin/bash
# Smash T.V. for the Pinedra GPU core: the hybrid port's program (build-tools/build_stv.sh: smashport's kit and the
# player's translated ROM programs, with our MiSTer front end) with the front end built for Pinedra: its frames go
# out in the machine's own pixels through the library presenter (shared/Hybrid_MiSTer/pinedra/
# mister_pinedra_present.h: a texture the GPU scales over the screen, so the ARM scales nothing), and the library
# runs on its Pinedra bridge (pads, rumble, sound).
# The machine's objects are the profile-guided ones of the hybrid build (run build-tools/pgo_all.sh, or
# STV_PGO=use build-tools/build_stv.sh arm, first): only the front end, the library and the presenter are compiled.
# WindyCityJess, 2026-12-18; written with the assistance of AI.
# usage: build.sh    -> ~/smashtv/out/smashtv_pnd (stripped; smashtv_pnd.sym with symbols)
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../../.." && pwd)
HYB=$REPO/shared/Hybrid_MiSTer
S=${STV_HOME:-$HOME/smashtv}
R=${PINEDRA_RUNTIME:-$HOME/pinedra/runtime/pinedra-runtime-dev-0.5.74/runtime}
FRONT=${STV_FRONT:-$REPO/_local/SmashTV/mister/mister_main.cpp}
OBJ=${STV_OBJ:-$S/obj-arm-pgo}
X=arm-linux-gnueabihf
export PATH=$HOME/ionfury/bin:$PATH
[ -f "$OBJ/kit_src_gsp_machine.cpp.o" ] || { echo "no machine objects in $OBJ: build the hybrid program first"; exit 1; }
[ -f "$FRONT" ] || { echo "no front end $FRONT"; exit 1; }
KIT=$S/kit-patched
GEN=$(ls -d "$S"/gen-lean/*/ | head -1)
W=$S/obj-pinedra; mkdir -p "$W" "$S/out"
ARM="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -funwind-tables"
SDLSO=$(ls "$R"/sdl2/lib/libSDL2-2.0.so.0 "$R"/lib/libSDL2-2.0.so.0 2> /dev/null | head -1)
[ -n "$SDLSO" ] || { echo "no Pinedra runtime SDL2 in $R"; exit 1; }
pids=(); fail=0
job() { local src=$1 o=$2; shift 2
    if [ ! -f "$o" ] || [ "$src" -nt "$o" ] || [ -n "$REBUILD" ]; then "$@" -c "$src" -o "$o" || { rm -f "$o"; echo "FAILED $(basename "$src")"; return 1; }; fi; }
# the front end's own header next to it counts too
[ "$(dirname "$FRONT")/stv_recorded.hpp" -nt "$W/mister_main.o" ] && rm -f "$W/mister_main.o"
job "$FRONT" "$W/mister_main.o" $X-g++ $ARM -std=c++20 -O3 -g -DNDEBUG -DSTV_YM_BATCH=64 -DSTV_LEAN_SCANOUT=1 -w -DMISTER_PINEDRA \
    -I"$KIT/include" -I"$KIT/third_party/ymfm" -I"${GEN}l8" -I"$HYB/hps" -I"$HYB/pinedra" -include mister_pinedra_present.h & pids+=($!)
for f in "$HYB"/hps/*.c; do job "$f" "$W/mh_$(basename "${f%.c}").o" $X-gcc $ARM -O2 -g -w -DMISTER_PINEDRA -I"$HYB/hps" & pids+=($!); done
job "$HYB/pinedra/mister_pinedra_present.c" "$W/present.o" $X-gcc $ARM -O2 -g -DMISTER_PINEDRA -I"$HYB/hps" -I"$HYB/pinedra" -I"$R/sdl2/include/SDL2" & pids+=($!)
for p in "${pids[@]}"; do wait "$p" || fail=1; done
[ $fail = 0 ] || { echo "build failed"; exit 1; }
MACHINE=$(ls "$OBJ"/kit_*.o "$OBJ"/gen_*.o "$OBJ"/fastdiv.o)
$X-g++ $ARM -no-pie -static-libstdc++ -shared-libgcc -Wl,--allow-shlib-undefined -Wl,-rpath-link,"$R/sdl2/lib" -L"$R/lib" \
    $MACHINE "$W"/*.o "$SDLSO" -lpthread -lm -lrt -ldl -o "$S/out/smashtv_pnd.sym"
$X-strip -o "$S/out/smashtv_pnd" "$S/out/smashtv_pnd.sym"
$X-readelf -d "$S/out/smashtv_pnd" | grep NEEDED
ls -la "$S/out/smashtv_pnd"; md5sum "$S/out/smashtv_pnd"
