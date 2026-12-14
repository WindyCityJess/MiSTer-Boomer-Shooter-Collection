#!/bin/sh
# Strife (Crispy Strife) for the Pinedra GPU core: the plain engine (no hybrid library: its own SDL2 renderer path,
# which Pinedra's SDL2 runs on the GPU as a streaming texture) against the Pinedra runtime's SDL2.
# WindyCityJess, 2026-12-14; written with the assistance of AI.
# usage: build_strife.sh    -> ~/crispy-pinedra/out/crispy-strife (stripped)
# The tree: a copy of ~/ionfury/third/CrispyDoom_MiSTer/crispydoom (left as it is; its MiSTer code is behind
# MISTER_HYBRID, off here).
set -e
W=$HOME/crispy-pinedra
SRC=${SRC:-$HOME/ionfury/third/CrispyDoom_MiSTer}
R=${PINEDRA_RUNTIME:-$HOME/pinedra/runtime/pinedra-runtime-dev-0.5.74/runtime}
export PATH=$HOME/ionfury/bin:$PATH
# SDL2_net and SDL2_mixer: the hybrid builds' static libraries (the Pinedra runtime has no SDL2_net)
HP=${HYBRID_SDL_PREFIX:-$HOME/ionfury/EDuke32_MiSTer/build/sdl/mister/prefix}
mkdir -p "$W/out"
rsync -a --delete --exclude .git "$SRC/crispydoom/" "$W/crispydoom/"
cmake -S "$W/crispydoom" -B "$W/build" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$SRC/hybrid/toolchain/mister.cmake" -DCMAKE_FIND_ROOT_PATH="$R/sdl2;$HP" \
    -DCMAKE_PREFIX_PATH="$R/sdl2;$HP" \
    -DCMAKE_EXE_LINKER_FLAGS="-no-pie -shared-libgcc -Wl,--allow-shlib-undefined -Wl,-rpath-link,$R/sdl2/lib -L$R/lib" \
    -DCMAKE_C_STANDARD_LIBRARIES="-lm -lpthread -ldl" \
    -DMISTER_HYBRID=OFF -DENABLE_SDL2_NET=ON -DENABLE_SDL2_MIXER=ON \
    > "$W/out/configure.log" 2>&1 || { tail -30 "$W/out/configure.log"; exit 1; }
cmake --build "$W/build" -j"$(nproc)" --target crispy-strife > "$W/out/build.log" 2>&1 || { grep -E "error|undefined" "$W/out/build.log" | head -30; tail -10 "$W/out/build.log"; exit 1; }
arm-linux-gnueabihf-strip -o "$W/out/crispy-strife" "$W/build/src/crispy-strife"
arm-linux-gnueabihf-readelf -d "$W/out/crispy-strife" | grep NEEDED
ls -la "$W/out/crispy-strife"
