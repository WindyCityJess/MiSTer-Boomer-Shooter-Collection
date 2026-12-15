#!/bin/bash
# Alien Resurrection for the Pinedra GPU core: the hybrid port's program (build-tools/build_mister.sh: the recompiled
# game with our MiSTer front end mister/mister_main.c) with its sources and its build script as they are. The
# script's compiler is a wrapper (pndcc, written here) that adds -DMISTER_PINEDRA everywhere, the library
# presenter's header to everything but the library (shared/Hybrid_MiSTer/pinedra/mister_pinedra_present.h:
# MH_Present and MH_PresentBuffer to a texture the GPU scales) and, at the link, the presenter and the Pinedra
# runtime's SDL2. The library then runs on its Pinedra bridge (pad, rumble, sound).
# WindyCityJess, 2026-12-14; written with the assistance of AI.
# usage: build.sh    -> ~/alienres-pinedra/out/alienres (stripped)
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
HYB=$(cd "$HERE/../../../shared/Hybrid_MiSTer" && pwd)
W=$HOME/alienres-pinedra
R=${PINEDRA_RUNTIME:-$HOME/pinedra/runtime/pinedra-runtime-dev-0.5.74/runtime}
X=$HOME/ionfury/bin/arm-linux-gnueabihf-gcc
SDLSO=$(ls "$R"/sdl2/lib/libSDL2-2.0.so.0 "$R"/lib/libSDL2-2.0.so.0 2> /dev/null | head -1)
mkdir -p "$W/out"
$X -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -O2 -g -DMISTER_PINEDRA -I"$HYB/hps" -I"$HYB/pinedra" -I"$R/sdl2/include/SDL2" \
    -c "$HYB/pinedra/mister_pinedra_present.c" -o "$W/present.o"
cat > "$W/pndcc" <<EOT
#!/bin/bash
# the hybrid build script's compiler for a Pinedra build (games/AlienResurrection/pinedra/build.sh)
link=1; lib=0
for a in "\$@"; do [ "\$a" = -c ] && link=0; case "\$a" in */hps/*.c) lib=1 ;; esac; done
if [ \$link = 1 ]; then
    exec $X "\$@" "$W/present.o" "$SDLSO" -shared-libgcc -Wl,--allow-shlib-undefined -Wl,-rpath-link,$R/sdl2/lib -L$R/lib
elif [ \$lib = 1 ]; then
    exec $X -DMISTER_PINEDRA "\$@"
else
    exec $X -DMISTER_PINEDRA -I$HYB/pinedra -include mister_pinedra_present.h "\$@"
fi
EOT
chmod +x "$W/pndcc"
CC_OVERRIDE="$W/pndcc" bash "$HERE/../build-tools/build_mister.sh" recompiled "$W/out"
ls -la "$W/out/alienres"
