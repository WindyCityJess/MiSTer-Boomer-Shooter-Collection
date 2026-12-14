#!/bin/bash
# Terminator: SkyNET / Future Shock (xnengine) for the Pinedra GPU core: the engine and its MiSTer main as they are
# (games/Terminator/engine), the hybrid library on its Pinedra bridge, and the frames through the Pinedra runtime's
# SDL2 (shared/Hybrid_MiSTer/pinedra/mister_pinedra_present.h, given to main_mister.c with -include).
# WindyCityJess, 2026-12-14; written with the assistance of AI.
# usage: build.sh [out dir]    -> <out>/xnengine (stripped), default ~/xn-pinedra
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
E=$HERE/../engine
HYB=$HERE/../../../shared/Hybrid_MiSTer
OUT=${1:-$HOME/xn-pinedra}
R=${PINEDRA_RUNTIME:-$HOME/pinedra/runtime/pinedra-runtime-dev-0.5.74/runtime}
X=arm-linux-gnueabihf
export PATH=$HOME/ionfury/bin:$PATH
mkdir -p "$OUT/obj"
ARM="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard"
SDLSO=$(ls "$R"/sdl2/lib/libSDL2-2.0.so.0 "$R"/lib/libSDL2-2.0.so.0 2> /dev/null | head -1)
for f in "$HYB"/hps/*.c; do
    $X-gcc $ARM -O2 -g -DMISTER_PINEDRA -I"$HYB/hps" -c "$f" -o "$OUT/obj/mh_$(basename "${f%.c}").o"
done
$X-gcc $ARM -O2 -g -DMISTER_PINEDRA -I"$HYB/hps" -I"$HYB/pinedra" -I"$R/sdl2/include/SDL2" -c "$HYB/pinedra/mister_pinedra_present.c" -o "$OUT/obj/present.o"
for f in data render world game hud weapons actors sound tables enemies_tab rules vehicles front; do
    $X-gcc $ARM -O2 -g -ffast-math -Wall -Wno-misleading-indentation -I"$HYB/hps" -I"$E" -c "$E/$f.c" -o "$OUT/obj/$f.o"
done
$X-gcc $ARM -O2 -g -ffast-math -Wall -Wno-misleading-indentation -DMISTER_PINEDRA -I"$HYB/hps" -I"$HYB/pinedra" -I"$E" \
    -include mister_pinedra_present.h -c "$E/main_mister.c" -o "$OUT/obj/main.o"
$X-gcc $ARM -no-pie -shared-libgcc -Wl,--allow-shlib-undefined -Wl,-rpath-link,"$R/sdl2/lib" -L"$R/lib" "$OUT"/obj/*.o "$SDLSO" \
    -lpthread -lm -lrt -ldl -o "$OUT/xnengine.sym"
$X-strip -o "$OUT/xnengine" "$OUT/xnengine.sym"
$X-readelf -d "$OUT/xnengine" | grep NEEDED
ls -la "$OUT/xnengine"
