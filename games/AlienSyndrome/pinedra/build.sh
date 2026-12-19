#!/bin/bash
# Builds the Alien Syndrome Pinedra port (pinedra/as_view.c with as_enemy.h and as_boss.h). In WSL:
#   bash games/AlienSyndrome/pinedra/build.sh arm|host [out dir]
# arm:  for the MiSTer with the Pinedra GPU core. Needs the cross compiler (~/ionfury/bin) and the Pinedra
#       runtime's dev bundle (PND_RUNTIME, ~/pinedra/runtime/pinedra-runtime-dev-0.5.74) with GL headers
#       (PND_GLINC, ~/pinedra/glinc). Runs with LD_LIBRARY_PATH=/media/fat/pinedra/lib.
# host: for the PC, with the system's SDL2 and OpenGL, to check the picture.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
HYB="$(cd "$HERE/../../../shared/Hybrid_MiSTer" && pwd)"
OUT="${2:-$HOME/aliensyndrome/pinedra}"
mkdir -p "$OUT"
case "$1" in
arm)
    R="${PND_RUNTIME:-$HOME/pinedra/runtime/pinedra-runtime-dev-0.5.74}"
    GLINC="${PND_GLINC:-$HOME/pinedra/glinc}"
    export PATH="$HOME/ionfury/bin:$PATH"
    arm-linux-gnueabihf-gcc -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -O3 -ffast-math -Wall -DMISTER_PINEDRA -I"$HYB/hps" \
        -I"$R/runtime/sdl2/include" -I"$R/runtime/include" -idirafter "$GLINC" \
        -o "$OUT/as_view" "$HERE/as_view.c" "$HYB/pinedra/mister_pinedra_gl.c" "$HYB"/hps/*.c \
        -L"$R/runtime/lib" -lSDL2 -lGL -lpthread -lm -ldl -Wl,--allow-shlib-undefined -static-libgcc
    echo "built $OUT/as_view (ARM)"
    ;;
host)
    gcc -O2 -Wall -o "$OUT/as_view.pc" "$HERE/as_view.c" $(sdl2-config --cflags --libs) -lGL -lm
    echo "built $OUT/as_view.pc"
    ;;
*)
    echo "usage: build.sh arm|host [out dir]"
    exit 1
    ;;
esac
