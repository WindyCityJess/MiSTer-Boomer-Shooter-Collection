#!/bin/bash
# OutRun (CannonBall) for the Pinedra GPU core: the hybrid build's tree as it is (~/ionfury/third/cannonball: the
# upstream snapshot with patch_cannonball_mister.py and patch_cannonball_logo.py, its RGB565 window surface, the pad
# as the hybrid core's joystick, rumble) on the hybrid SDL shim (shared/Hybrid_MiSTer/pinedra/mister_pinedra_sdl.h)
# and the library's Pinedra bridge, against the Pinedra runtime's SDL2. CANNONBALL_PND_PLAIN=1: the upstream
# snapshot alone (games/OutRun/source, SDL's renderer path, no hybrid library) as on 2026-12-14 morning.
# Boost headers: ~/ionfury/third/dl/boost (header-only use). WindyCityJess, 2026-12-14; written with the
# assistance of AI.
# usage: build.sh    -> ~/cannonball-pinedra/out/cannonball (stripped)
set -e
W=$HOME/cannonball-pinedra
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../../.." && pwd)
TC=$HOME/ionfury/ECWolf_MiSTer/hybrid/toolchain/mister.cmake
mkdir -p "$W/out"
. "$REPO/shared/Hybrid_MiSTer/pinedra/hybrid_sdl_kit.sh"
if [ -z "$CANNONBALL_PND_PLAIN" ]; then
    SRC=${SRC:-$HOME/ionfury/third/cannonball}
    FLAGS="$PND_CFLAGS"; LIBS="$PND_LIBS"
else
    SRC=${SRC:-$HERE/../source}
    FLAGS=; LIBS="$SDLSO pthread dl m rt"
fi
rsync -a --delete --exclude build --exclude '*.log' "$SRC/" "$W/src/"
cat > "$W/src/cmake/pinedra.cmake" <<EOT
# CannonBall on the Pinedra GPU core (ARM, the Pinedra runtime's SDL2; no OpenGL of its own)
set(boost_dir $HOME/ionfury/third/dl/boost)
set(sdl2_dir $R/sdl2/lib/cmake/SDL2)
set(platform_link_libs $LIBS)
set(CMAKE_EXE_LINKER_FLAGS "\${CMAKE_EXE_LINKER_FLAGS} -static-libstdc++ $PND_LDFLAGS")
EOT
rm -rf "$W/build"
cmake -S "$W/src/cmake" -B "$W/build" -DTARGET=pinedra.cmake -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$TC" \
    -DCMAKE_FIND_ROOT_PATH="$R/sdl2" -DBoost_INCLUDE_DIR="$HOME/ionfury/third/dl/boost" "-DCMAKE_CXX_FLAGS=-O2 -w -include cstdint -I$R/sdl2/include/SDL2 $FLAGS" \
    > "$W/out/configure.log" 2>&1 || { tail -30 "$W/out/configure.log"; exit 1; }
cmake --build "$W/build" -j"$(nproc)" > "$W/out/build.log" 2>&1 || { grep -n -i " error\|undefined reference" "$W/out/build.log" | head -20; tail -5 "$W/out/build.log"; exit 1; }
$X-strip -o "$W/out/cannonball" "$W/build/cannonball"
$X-readelf -d "$W/out/cannonball" | grep NEEDED
ls -la "$W/out/cannonball"
