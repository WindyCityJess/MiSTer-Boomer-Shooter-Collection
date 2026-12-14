#!/bin/bash
# EC7Wolf (Corridor 7: Alien Invasion on ECWolf) for the Pinedra GPU core: the hybrid build's engine
# (MISTER_HYBRID on) on the hybrid SDL shim (its 8-bit window surface through SDL's renderer on the GPU) and the
# library's Pinedra bridge, against the Pinedra runtime's SDL2. WindyCityJess, 2026-12-14; written with the assistance of AI.
# usage: build.sh    -> ~/ec7wolf-pinedra/out/ec7wolf (stripped), ec7wolf.pk3
# The tree: a copy of ~/ionfury/EC7Wolf (left as it is).
set -e
W=$HOME/ec7wolf-pinedra
SRC=${SRC:-$HOME/ionfury/EC7Wolf}
TC=$HOME/ionfury/ECWolf_MiSTer/hybrid/toolchain/mister.cmake
R=${PINEDRA_RUNTIME:-$HOME/pinedra/runtime/pinedra-runtime-dev-0.5.74/runtime}
export PATH=$HOME/ionfury/bin:$PATH
# SDL2_net and SDL2_mixer: the hybrid builds' static libraries (the Pinedra runtime has no SDL2_net)
HP=${HYBRID_SDL_PREFIX:-$HOME/ionfury/EDuke32_MiSTer/build/sdl/mister/prefix}
# this tree's CMake leaves the SDL2 targets empty (the hybrid build names the libraries itself): named here too
SDLSO=$(ls "$R"/sdl2/lib/libSDL2-2.0.so.0 "$R"/lib/libSDL2-2.0.so.0 2> /dev/null | head -1)
mkdir -p "$W/out"
# the hybrid build (the pad layout, rumble, quick save on L4 / R4, the OSD) on the hybrid SDL shim and the library's
# Pinedra bridge (2026-12-14)
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../../.." && pwd)
PND_MIXER_INC=$HP/include/SDL2
. "$REPO/shared/Hybrid_MiSTer/pinedra/hybrid_sdl_kit.sh"
rm -rf "$W/build" && mkdir -p "$W/build/deps/gdtoa" "$W/build/deps/gdtoa"
rsync -a --delete --exclude .git --exclude build "$SRC/" "$W/ecwolf/"
# IWad::CheckGameFilter("Corridor7") without a name lookup per texel (half of the CPU time in a level)
python3 "$(cd "$(dirname "$0")" && pwd)/../build-tools/patch_ec7filtercache.py" "$W/ecwolf"
if [ ! -f "$W/tools/ImportExecutables.cmake" ]; then
    cmake -S "$W/ecwolf" -B "$W/tools" -DCMAKE_BUILD_TYPE=Release -DTOOLS_ONLY=ON -DINTERNAL_ZLIB=ON -DINTERNAL_BZIP2=ON > "$W/out/tools.log" 2>&1
    cmake --build "$W/tools" -j"$(nproc)" >> "$W/out/tools.log" 2>&1
fi
# gdtoa's answers for ARMv7 hard-float (it would run a program on the target)
printf '#define IEEE_8087\n#define Arith_Kind_ASL 1\n' > "$W/build/deps/gdtoa/arith.h"
printf '#define f_QNAN 0x7fc00000\n#define d_QNAN0 0x0\n#define d_QNAN1 0x7ff80000\n' > "$W/build/deps/gdtoa/gd_qnan.h"
cmake -S "$W/ecwolf" -B "$W/build" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$TC" -DFORCE_CROSSCOMPILE=ON -DCMAKE_FIND_ROOT_PATH="$R/sdl2;$HP" \
    -DCMAKE_PREFIX_PATH="$R/sdl2" -DIMPORT_EXECUTABLES="$W/tools/ImportExecutables.cmake" \
    -DCMAKE_EXE_LINKER_FLAGS="-no-pie -static-libstdc++ -shared-libgcc -Wl,--allow-shlib-undefined -Wl,-rpath-link,$R/sdl2/lib -L$R/lib" \
    "-DCMAKE_CXX_FLAGS=$PND_CFLAGS -I$R/sdl2/include/SDL2 -idirafter $HP/include/SDL2" "-DCMAKE_C_FLAGS=$PND_CFLAGS -I$R/sdl2/include/SDL2 -idirafter $HP/include/SDL2" \n    "-DCMAKE_CXX_STANDARD_LIBRARIES=$HP/lib/libSDL2_mixer.a $HP/lib/libSDL2_net.a $PND_LIBS" -DMISTER_HYBRID=ON \n    -DECWOLF_RENDERER_OPENGL=OFF -DNO_GTK=ON -DINTERNAL_ZLIB=ON -DINTERNAL_BZIP2=ON -DINTERNAL_JPEG=ON -DSDL2_net_DIR=$HP/lib/cmake/SDL2_net -DSDL2_mixer_DIR=$HP/lib/cmake/SDL2_mixer \
    > "$W/out/configure.log" 2>&1 || { tail -30 "$W/out/configure.log"; exit 1; }
cmake --build "$W/build" -j"$(nproc)" > "$W/out/build.log" 2>&1 || { grep -E "error|undefined" "$W/out/build.log" | head -30; tail -10 "$W/out/build.log"; exit 1; }
arm-linux-gnueabihf-strip -o "$W/out/ec7wolf" "$W/build/ec7wolf"
cp "$W/build/ec7wolf.pk3" "$W/out/"
arm-linux-gnueabihf-readelf -d "$W/out/ec7wolf" | grep NEEDED
ls -la "$W/out/ec7wolf" "$W/out/ec7wolf.pk3"
