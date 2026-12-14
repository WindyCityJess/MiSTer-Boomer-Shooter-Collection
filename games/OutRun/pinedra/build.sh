#!/bin/sh
# OutRun (CannonBall) for the Pinedra GPU core: the upstream snapshot as it is (games/OutRun/source), its SDL2
# renderer path (a streaming texture, which Pinedra's SDL2 scales on the GPU), against the Pinedra runtime's SDL2.
# Boost headers: ~/ionfury/third/dl/boost (header-only use). WindyCityJess, 2026-12-14; written with the
# assistance of AI.
# usage: build.sh    -> ~/cannonball-pinedra/out/cannonball (stripped)
set -e
W=$HOME/cannonball-pinedra
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=${SRC:-$HERE/../source}
R=${PINEDRA_RUNTIME:-$HOME/pinedra/runtime/pinedra-runtime-dev-0.5.74/runtime}
TC=$HOME/ionfury/ECWolf_MiSTer/hybrid/toolchain/mister.cmake
export PATH=$HOME/ionfury/bin:$PATH
mkdir -p "$W/out"
rsync -a --delete "$SRC/" "$W/src/"
SDLSO=$(ls "$R"/sdl2/lib/libSDL2-2.0.so.0 "$R"/lib/libSDL2-2.0.so.0 2> /dev/null | head -1)
cat > "$W/src/cmake/pinedra.cmake" <<EOT
# CannonBall on the Pinedra GPU core (ARM, the Pinedra runtime's SDL2; SDL's renderer, no OpenGL of its own)
set(boost_dir $HOME/ionfury/third/dl/boost)
set(sdl2_dir $R/sdl2/lib/cmake/SDL2)
set(platform_link_libs $SDLSO pthread dl m rt)
set(CMAKE_EXE_LINKER_FLAGS "\${CMAKE_EXE_LINKER_FLAGS} -no-pie -static-libstdc++ -shared-libgcc -Wl,--allow-shlib-undefined -Wl,-rpath-link,$R/sdl2/lib -L$R/lib")
EOT
cmake -S "$W/src/cmake" -B "$W/build" -DTARGET=pinedra.cmake -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$TC" \
    -DCMAKE_FIND_ROOT_PATH="$R/sdl2" -DBoost_INCLUDE_DIR="$HOME/ionfury/third/dl/boost" "-DCMAKE_CXX_FLAGS=-O2 -w -include cstdint -I$R/sdl2/include/SDL2" \
    > "$W/out/configure.log" 2>&1 || { tail -30 "$W/out/configure.log"; exit 1; }
cmake --build "$W/build" -j"$(nproc)" > "$W/out/build.log" 2>&1 || { grep -n -i " error\|undefined reference" "$W/out/build.log" | head -20; tail -5 "$W/out/build.log"; exit 1; }
arm-linux-gnueabihf-strip -o "$W/out/cannonball" "$W/build/cannonball"
arm-linux-gnueabihf-readelf -d "$W/out/cannonball" | grep NEEDED
ls -la "$W/out/cannonball"
