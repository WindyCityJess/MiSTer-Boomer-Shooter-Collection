#!/bin/bash
# Dark Forces (The Force Engine) for the Pinedra GPU core: the MiSTer hybrid tree with patch_pinedra.py (its 8-bit
# picture through SDL's renderer on the GPU), the Pinedra runtime's SDL2, the hybrid library on its Pinedra bridge.
# WindyCityJess, 2026-12-14; written with the assistance of AI.
# usage: build.sh    -> ~/tfe-pinedra/out/theforceengine (stripped)
# The tree: a copy of ~/ionfury/third/TFE_MiSTer/theforceengine (left as it is).
set -e
W=$HOME/tfe-pinedra
SRC=${SRC:-$HOME/ionfury/third/TFE_MiSTer}
R=${PINEDRA_RUNTIME:-$HOME/pinedra/runtime/pinedra-runtime-dev-0.5.74/runtime}
GLINC=$HOME/pinedra/glinc
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../../.." && pwd)
export PATH=$HOME/ionfury/bin:$PATH
X=arm-linux-gnueabihf
mkdir -p "$W/out"
rsync -a --delete --exclude .git "$SRC/theforceengine/" "$W/theforceengine/"
python3 "$HERE/patch_pinedra.py" "$W/theforceengine"
# libmh.a: the hybrid library (HEAD) on its Pinedra bridge
rm -rf "$W/hybrid" "$W/mh" && mkdir -p "$W/hybrid" "$W/mh"
(cd "$REPO" && git archive HEAD shared/Hybrid_MiSTer/hps shared/Hybrid_MiSTer/pinedra shared/Hybrid_MiSTer/tools) | tar -x -C "$W/hybrid" --strip-components=2
for f in "$W"/hybrid/hps/*.c "$W/hybrid/pinedra/mister_pinedra_gl.c"; do
    $X-gcc -O2 -g -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -DMISTER_PINEDRA -idirafter "$GLINC" -I"$W/hybrid/hps" -I"$R/include" \
        -c "$f" -o "$W/mh/$(basename "${f%.c}").o"
done
rm -f "$W/mh/libmh.a" && $X-ar rcs "$W/mh/libmh.a" "$W"/mh/*.o
FL="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -DMISTER_PINEDRA -I$W/hybrid/hps -idirafter $GLINC"
cmake -S "$W/theforceengine" -B "$W/build" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$SRC/hybrid/toolchain/mister.cmake" -DCMAKE_FIND_ROOT_PATH="$R/sdl2" -DCMAKE_PREFIX_PATH="$R/sdl2" \
    -DCMAKE_C_FLAGS="$FL" -DCMAKE_CXX_FLAGS="$FL" \
    -DCMAKE_EXE_LINKER_FLAGS="-no-pie -static-libstdc++ -shared-libgcc -Wl,--allow-shlib-undefined -Wl,-rpath-link,$R/sdl2/lib -L$R/lib" \
    -DMISTER_HYBRID=ON -DPINEDRA_MH_LIBRARY="$W/mh/libmh.a;$R/lib/libGL.so.1" \
    > "$W/out/configure.log" 2>&1 || { tail -30 "$W/out/configure.log"; exit 1; }
cmake --build "$W/build" -j"$(nproc)" > "$W/out/build.log" 2>&1 || { grep -E "error|undefined" "$W/out/build.log" | head -30; tail -10 "$W/out/build.log"; exit 1; }
$X-strip -o "$W/out/theforceengine" "$W/build/theforceengine"
$X-readelf -d "$W/out/theforceengine" | grep NEEDED
ls -la "$W/out/theforceengine"
