#!/bin/bash
# SiN for the Pinedra GPU core: the hybrid port's program (the private build script sin-port/build_mister.sh:
# sin-engine with our software renderer and MiSTer layer, and the game library) with its sources and its build
# script as they are. The script's tool prefix is a folder of wrappers (pnd-gcc, written here) that add
# -DMISTER_PINEDRA everywhere, the library presenter's header to everything but the library
# (shared/Hybrid_MiSTer/pinedra/mister_pinedra_present.h: MH_Present to a texture the GPU scales) and, at the
# program's link, the presenter and the Pinedra runtime's SDL2. The library then runs on its Pinedra bridge.
# The game library is the hybrid build's, unchanged. Nothing of the game's code is in this folder.
# WindyCityJess, 2026-12-15; written with the assistance of AI.
# usage: build.sh    -> ~/sin-pinedra/out/sin (stripped), gamearm.so
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
HYB=$(cd "$HERE/../../../shared/Hybrid_MiSTer" && pwd)
SINPORT=${SINPORT:-/mnt/c/Users/Jess/Home/Claude/sin-port}
W=$HOME/sin-pinedra
R=${PINEDRA_RUNTIME:-$HOME/pinedra/runtime/pinedra-runtime-dev-0.5.74/runtime}
T=$HOME/ionfury/bin/arm-linux-gnueabihf
SDLSO=$(ls "$R"/sdl2/lib/libSDL2-2.0.so.0 "$R"/lib/libSDL2-2.0.so.0 2> /dev/null | head -1)
mkdir -p "$W/out" "$W/bin"
$T-gcc -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -O2 -g -DMISTER_PINEDRA -I"$HYB/hps" -I"$HYB/pinedra" -I"$R/sdl2/include/SDL2" \
    -c "$HYB/pinedra/mister_pinedra_present.c" -o "$W/present.o"
for t in g++ ld objcopy strip ar; do ln -sf "$T-$t" "$W/bin/pnd-$t"; done
cat > "$W/bin/pnd-gcc" <<EOT
#!/bin/bash
# the hybrid build script's compiler for a Pinedra build (games/SiN/pinedra/build.sh)
link=1; lib=0; so=0
for a in "\$@"; do [ "\$a" = -c ] && link=0; [ "\$a" = -shared ] && so=1; case "\$a" in */hps/*.c) lib=1 ;; esac; done
if [ \$link = 1 ] && [ \$so = 0 ]; then
    exec $T-gcc "\$@" "$W/present.o" "$SDLSO" -shared-libgcc -Wl,--allow-shlib-undefined -Wl,-rpath-link,$R/sdl2/lib -L$R/lib
elif [ \$link = 1 ]; then
    exec $T-gcc "\$@"
elif [ \$lib = 1 ]; then
    exec $T-gcc -DMISTER_PINEDRA "\$@"
else
    exec $T-gcc -DMISTER_PINEDRA -I$HYB/pinedra -include mister_pinedra_present.h "\$@"
fi
EOT
chmod +x "$W/bin/pnd-gcc"
CROSS="$W/bin/pnd" HYB="$HYB" bash "$SINPORT/build_mister.sh" "$W/out"
ls -la "$W/out/sin" "$W/out/gamearm.so"
