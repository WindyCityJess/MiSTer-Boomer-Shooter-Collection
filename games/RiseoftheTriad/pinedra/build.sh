#!/bin/sh
# Rise of the Triad (rottexpr) for the Pinedra GPU core: the engine before the hybrid build's changes (its own SDL2
# renderer path and SDL_mixer music, which Pinedra's SDL2 runs) against the Pinedra runtime's SDL2 and SDL2_mixer.
# WindyCityJess, 2026-12-14; written with the assistance of AI.
# usage: build.sh [shareware]   -> ~/rott-pinedra/out/rott (registered / commercial data) or rott-sw
# The tree: ~/ionfury/third/rottexpr at the commit before "MiSTer hybrid core build" (git archive; left as it is).
set -e
W=$HOME/rott-pinedra
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=${SRC:-$HOME/ionfury/third/rottexpr}
BASE=${BASE:-407e3d8}
R=${PINEDRA_RUNTIME:-$HOME/pinedra/runtime/pinedra-runtime-dev-0.5.74/runtime}
export PATH=$HOME/ionfury/bin:$PATH
SW=0; NAME=rott; [ "$1" = shareware ] && { SW=1; NAME=rott-sw; }
rm -rf "$W/src" && mkdir -p "$W/src" "$W/out"
git -C "$SRC" archive "$BASE" src | tar -x -C "$W"
# the zone: 900 MB asked for at once upstream, more than the MiSTer has free: 96 MB as the hybrid build
sed -i "s/^    return MAXMEMORYSIZE;/    return 96 * 1024 * 1024;/" "$W/src/z_zone.c"
grep -q "return 96 \* 1024 \* 1024;" "$W/src/z_zone.c" || { echo "z_zone.c: Z_AvailHeap not found"; exit 1; }
X=arm-linux-gnueabihf
make -C "$W/src" -j"$(nproc)" CC=$X-gcc SHAREWARE=$SW \
    CFLAGS="-std=gnu17 -O2 -g -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -fno-pie -fcommon -w -I$R/sdl2/include -I$R/sdl2/include/SDL2 -D_REENTRANT -include $HERE/pnd_stretch.h" \
    LDLIBS="-no-pie -shared-libgcc -Wl,--allow-shlib-undefined -L$R/sdl2/lib -L$R/lib -lSDL2_mixer -lSDL2 -lm -lpthread" \
    > "$W/out/build-$NAME.log" 2>&1 || { grep -E "error|undefined" "$W/out/build-$NAME.log" | head -30; tail -8 "$W/out/build-$NAME.log"; exit 1; }
$X-strip -o "$W/out/$NAME" "$W/src/rott"
cp "$W/src/rott" "$W/out/$NAME.debug"
$X-readelf -d "$W/out/$NAME" | grep NEEDED
ls -la "$W/out/$NAME"
