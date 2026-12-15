#!/bin/bash
# Alien Trilogy for the Pinedra GPU core: the hybrid port's program (build-tools/: the game library of
# Atlantean98's Alien-Trilogy-Remastered with our MiSTer host at_mister.cpp) with its sources as they are, its
# frames shown through the library presenter (shared/Hybrid_MiSTer/pinedra/mister_pinedra_present.h: MH_Present
# to a texture the GPU scales; the presenter takes the frame's size from the library's video mode, which the
# host switches between 640 x 480 for the menus and 320 x 240 for play) and the library on its Pinedra bridge
# (pad, rumble, sound).
# The tree must be prepared first: build-tools/build_mister.sh (it clones the game, copies the host and patches).
# WindyCityJess, 2026-12-14; written with the assistance of AI.
# usage: build.sh    -> ~/at-pinedra/out/alientrilogy (stripped)
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
HYB=$HERE/../../../shared/Hybrid_MiSTer
A=${AT_REPO:-$HOME/alientrilogy/Alien-Trilogy-Remastered}
W=$HOME/at-pinedra
R=${PINEDRA_RUNTIME:-$HOME/pinedra/runtime/pinedra-runtime-dev-0.5.74/runtime}
X=arm-linux-gnueabihf
export PATH=$HOME/ionfury/bin:$PATH
[ -f "$A/mister/at_mister.cpp" ] || { echo "no $A/mister/at_mister.cpp: run build-tools/build_mister.sh first"; exit 1; }
mkdir -p "$W/obj" "$W/out"
ARM="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -funwind-tables"
SDLSO=$(ls "$R"/sdl2/lib/libSDL2-2.0.so.0 "$R"/lib/libSDL2-2.0.so.0 2> /dev/null | head -1)
C=$A/decompilation/cpp
# the game's units as build-tools/build_pc.sh lists them
LIB=$(sed -n 's/^LIB="\(.*\)"$/\1/p' "$A/mister/build_pc.sh")
HOST=$(sed -n 's/^HOST="\(.*\)"$/\1/p' "$A/mister/build_pc.sh")
[ -n "$LIB" ] && [ -n "$HOST" ] || { echo "the unit lists of build_pc.sh were not found"; exit 1; }
CXXFLAGS="$ARM -std=c++20 -O2 -g -fwrapv -w -DMISTER_PINEDRA -I$A/mister/compat -I$C -I$HYB/hps -I$HYB/pinedra -include mister_pinedra_present.h"
pids=(); fail=0
job() { local src=$1 o=$2; shift 2
    if [ ! -f "$o" ] || [ "$src" -nt "$o" ] || [ -n "$REBUILD" ]; then "$@" -c "$src" -o "$o" || { rm -f "$o"; echo "FAILED $(basename "$src")"; return 1; }; fi; }
for f in $LIB $HOST; do job "$C/$f.cpp" "$W/obj/$f.o" $X-g++ $CXXFLAGS & pids+=($!); done
for f in win32gdi at_mister; do job "$A/mister/$f.cpp" "$W/obj/$f.o" $X-g++ $CXXFLAGS & pids+=($!); done
for f in "$HYB"/hps/*.c; do job "$f" "$W/obj/mh_$(basename "${f%.c}").o" $X-gcc $ARM -O2 -g -w -DMISTER_PINEDRA -I"$HYB/hps" & pids+=($!); done
job "$HYB/pinedra/mister_pinedra_present.c" "$W/obj/present.o" $X-gcc $ARM -O2 -g -DMISTER_PINEDRA -I"$HYB/hps" -I"$HYB/pinedra" -I"$R/sdl2/include/SDL2" & pids+=($!)
for p in "${pids[@]}"; do wait "$p" || fail=1; done
[ $fail = 0 ] || { echo "build failed"; exit 1; }
$X-g++ $ARM -no-pie -static-libstdc++ -shared-libgcc -Wl,--allow-shlib-undefined -Wl,-rpath-link,"$R/sdl2/lib" -L"$R/lib" \
    "$W"/obj/*.o "$SDLSO" -lpthread -lm -lrt -ldl -o "$W/out/alientrilogy.sym"
$X-strip -o "$W/out/alientrilogy" "$W/out/alientrilogy.sym"
$X-readelf -d "$W/out/alientrilogy" | grep NEEDED
ls -la "$W/out/alientrilogy"
