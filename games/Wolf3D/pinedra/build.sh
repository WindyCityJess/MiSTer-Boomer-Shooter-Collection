#!/bin/bash
# ECWolf (Wolfenstein 3D, Spear of Destiny, and the sets on its engine) for the Pinedra GPU core: the hybrid build's
# sources as they are (MISTER_HYBRID on: the pad layout, rumble, quick save on L4 / R4, the OSD's cheats), against the
# Pinedra runtime's SDL2 with the hybrid SDL shim (shared/Hybrid_MiSTer/pinedra/mister_pinedra_sdl.h: the 8-bit
# window surface through SDL's renderer on the GPU) and the hybrid library on its Pinedra bridge.
# ECWOLF_PND_PLAIN=1: the plain engine of 2026-12-13 instead (no hybrid library; SDL's own pad).
# WindyCityJess, 2026-12-13 / 14; written with the assistance of AI.
# usage: build.sh    -> ~/ecwolf-pinedra/out/ecwolf (stripped), ecwolf.pk3
# The tree: a copy of ~/ionfury/ECWolf_MiSTer/ecwolf (left as it is); its host tools from that tree's build/tools.
set -e
W=$HOME/ecwolf-pinedra
SRC=${SRC:-$HOME/ionfury/ECWolf_MiSTer}
R=${PINEDRA_RUNTIME:-$HOME/pinedra/runtime/pinedra-runtime-dev-0.5.74/runtime}
export PATH=$HOME/ionfury/bin:$PATH
# SDL2_net and SDL2_mixer: the hybrid builds' static libraries (the Pinedra runtime has no SDL2_net)
HP=${HYBRID_SDL_PREFIX:-$HOME/ionfury/EDuke32_MiSTer/build/sdl/mister/prefix}
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../../.." && pwd)
rm -rf "$W/build"
mkdir -p "$W/out" "$W/build/deps/gdtoa"
if [ -z "$ECWOLF_PND_PLAIN" ]; then
    PND_MIXER_INC=$HP/include/SDL2
    . "$REPO/shared/Hybrid_MiSTer/pinedra/hybrid_sdl_kit.sh"
    HYB=(-DMISTER_HYBRID=ON "-DCMAKE_C_FLAGS=$PND_CFLAGS" "-DCMAKE_CXX_FLAGS=$PND_CFLAGS" "-DCMAKE_CXX_STANDARD_LIBRARIES=$PND_LIBS" "-DCMAKE_C_STANDARD_LIBRARIES=$PND_LIBS")
else
    HYB=(-DMISTER_HYBRID=OFF)
fi
rsync -a --delete --exclude .git "$SRC/ecwolf/" "$W/ecwolf/"
if [ ! -f "$W/tools/ImportExecutables.cmake" ]; then
    cmake -S "$W/ecwolf" -B "$W/tools" -DCMAKE_BUILD_TYPE=Release -DTOOLS_ONLY=ON -DINTERNAL_ZLIB=ON -DINTERNAL_BZIP2=ON > "$W/out/tools.log" 2>&1
    cmake --build "$W/tools" -j"$(nproc)" >> "$W/out/tools.log" 2>&1
fi
# gdtoa's answers for ARMv7 hard-float (it would run a program on the target)
printf '#define IEEE_8087\n#define Arith_Kind_ASL 1\n' > "$W/build/deps/gdtoa/arith.h"
printf '#define f_QNAN 0x7fc00000\n#define d_QNAN0 0x0\n#define d_QNAN1 0x7ff80000\n' > "$W/build/deps/gdtoa/gd_qnan.h"
cmake -S "$W/ecwolf" -B "$W/build" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$SRC/hybrid/toolchain/mister.cmake" -DCMAKE_FIND_ROOT_PATH="$R/sdl2;$HP" \
    -DCMAKE_PREFIX_PATH="$R/sdl2" -DIMPORT_EXECUTABLES="$W/tools/ImportExecutables.cmake" \
    -DCMAKE_EXE_LINKER_FLAGS="-no-pie -static-libstdc++ -shared-libgcc -Wl,--allow-shlib-undefined -Wl,-rpath-link,$R/sdl2/lib -L$R/lib" \
    "${HYB[@]}" -DNO_GTK=ON -DINTERNAL_ZLIB=ON -DINTERNAL_BZIP2=ON -DINTERNAL_JPEG=ON -DSDL2_net_DIR=$HP/lib/cmake/SDL2_net -DSDL2_mixer_DIR=$HP/lib/cmake/SDL2_mixer \
    > "$W/out/configure.log" 2>&1 || { tail -30 "$W/out/configure.log"; exit 1; }
cmake --build "$W/build" -j"$(nproc)" > "$W/out/build.log" 2>&1 || { grep -E "error|undefined" "$W/out/build.log" | head -30; tail -10 "$W/out/build.log"; exit 1; }
arm-linux-gnueabihf-strip -o "$W/out/ecwolf" "$W/build/ecwolf"
cp "$W/build/ecwolf.pk3" "$W/out/"
arm-linux-gnueabihf-readelf -d "$W/out/ecwolf" | grep NEEDED
ls -la "$W/out/ecwolf" "$W/out/ecwolf.pk3"
