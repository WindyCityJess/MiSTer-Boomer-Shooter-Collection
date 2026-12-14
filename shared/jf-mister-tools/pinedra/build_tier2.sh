#!/bin/bash
# A tier-2 game on JonoF's Build (jfwhaven2, jfcorr8, jfshaolin, jfskilander, jffate, jftekwar, jfwhaven) for the
# Pinedra GPU core: the hybrid build's tree (~/ionfury/tier2/<name>, left as it is) with patch_pinedra_jfbuild.py
# (its 8-bit picture through SDL's renderer on the GPU, the pad from the library), the Pinedra runtime's SDL2, the
# hybrid library on its Pinedra bridge. WindyCityJess, 2026-12-14; written with the assistance of AI.
# usage: build_tier2.sh <name>    -> ~/tier2-pinedra/<name>/out/<name> (stripped)
set -e
NAME=${1:?name of the tree, e.g. jfwhaven2}
W=$HOME/tier2-pinedra/$NAME
SRC=${SRC:-$HOME/ionfury/tier2/$NAME}
R=${PINEDRA_RUNTIME:-$HOME/pinedra/runtime/pinedra-runtime-dev-0.5.74/runtime}
TC=$HOME/ionfury/ECWolf_MiSTer/hybrid/toolchain/mister.cmake
# SDL2_mixer (Fate): the hybrid builds' static library
HP=${HYBRID_SDL_PREFIX:-$HOME/ionfury/EDuke32_MiSTer/build/sdl/mister/prefix}
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../../.." && pwd)
export PATH=$HOME/ionfury/bin:$PATH
X=arm-linux-gnueabihf
mkdir -p "$W/out"
rsync -a --delete --exclude .git --exclude build --exclude 'build-*' --exclude '*.log' "$SRC/" "$W/tree/"
python3 "$HERE/patch_pinedra_jfbuild.py" "$W/tree"
# the shared SDL2 of the runtime instead of the hybrid's static one
sed -i -e 's/SDL2::SDL2-static/SDL2::SDL2/g' "$W/tree/CMakeLists.txt"
# libmh.a: the hybrid library (HEAD) on its Pinedra bridge, without its OpenGL overlay (these games draw in software)
rm -rf "$W/hybrid" "$W/mh" && mkdir -p "$W/hybrid" "$W/mh"
(cd "$REPO" && git archive HEAD shared/Hybrid_MiSTer/hps shared/Hybrid_MiSTer/tools) | tar -x -C "$W/hybrid" --strip-components=2
for f in "$W"/hybrid/hps/*.c; do
    $X-gcc -O2 -g -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -DMISTER_PINEDRA -I"$W/hybrid/hps" -c "$f" -o "$W/mh/$(basename "${f%.c}").o"
done
rm -f "$W/mh/libmh.a" && $X-ar rcs "$W/mh/libmh.a" "$W"/mh/*.o
FL="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -DMISTER_PINEDRA=1 -I$W/hybrid/hps"
MIX=; [ "$NAME" = jffate ] && MIX="-DSDL2_mixer_DIR=$HP/lib/cmake/SDL2_mixer"
rm -rf "$W/build"
cmake -S "$W/tree" -B "$W/build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$TC" \
    -DCMAKE_FIND_ROOT_PATH="$R/sdl2;$HP" -DCMAKE_PREFIX_PATH="$R/sdl2" -DMISTER_HYBRID=ON $MIX \
    -DCMAKE_C_FLAGS="$FL" -DCMAKE_CXX_FLAGS="$FL" \
    -DCMAKE_EXE_LINKER_FLAGS="-no-pie -static-libstdc++ -shared-libgcc -Wl,--allow-shlib-undefined -Wl,-rpath-link,$R/sdl2/lib -L$R/lib" \
    -DCMAKE_C_STANDARD_LIBRARIES="$W/mh/libmh.a -lpthread -ldl -lrt -lm" \
    > "$W/out/configure.log" 2>&1 || { tail -30 "$W/out/configure.log"; exit 1; }
cmake --build "$W/build" -j"$(nproc)" > "$W/out/build.log" 2>&1 || { grep -E "error|undefined" "$W/out/build.log" | sed 's/.*: //' | sort | uniq -c | sort -rn | head -30; exit 1; }
$X-strip -o "$W/out/$NAME" "$W/build/$NAME"
$X-readelf -d "$W/out/$NAME" | grep NEEDED
ls -la "$W/out/$NAME"
