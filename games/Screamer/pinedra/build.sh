#!/bin/bash
# Screamer and Screamer 2 (OpenScreamer, ItsDanik's MiSTer port) for the Pinedra GPU core: the hybrid build's sources as they
# are (MISTER_HYBRID on), against the Pinedra runtime's SDL2 with the hybrid SDL shim and the library presenter (the
# game has its window from SDL and shows its frames with MH_Present(): mister_pinedra_present.h)
# (shared/Hybrid_MiSTer/pinedra/mister_pinedra_sdl.h) and the hybrid library on its Pinedra bridge.
# WindyCityJess, 2026-12-14; written with the assistance of AI.
# usage: build.sh    -> ~/openscreamer-pinedra/out/OpenScreamer (stripped)
# The tree: ~/ionfury/third/OpenScreamer_MiSTer (git clone --recurse-submodules of
# https://github.com/ItsDanik/OpenScreamer_MiSTer), left as it is.
set -e
W=$HOME/openscreamer-pinedra
SRC=${SRC:-$HOME/ionfury/third/OpenScreamer_MiSTer}
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../../.." && pwd)
mkdir -p "$W/out"
. "$REPO/shared/Hybrid_MiSTer/pinedra/hybrid_sdl_kit.sh"
rm -rf "$W/build"
PKG_CONFIG_LIBDIR="$W/pc" PKG_CONFIG_PATH="$W/pc" cmake -S "$SRC/openscreamer/port" -B "$W/build" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$SRC/hybrid/toolchain/mister.cmake" -DMISTER_HYBRID=ON \
    -DCMAKE_C_FLAGS="$PND_CFLAGS -include $W/hybrid/pinedra/mister_pinedra_present.h" -DCMAKE_EXE_LINKER_FLAGS="$PND_LDFLAGS" -DCMAKE_C_STANDARD_LIBRARIES="$PND_LIBS" \
    > "$W/out/configure.log" 2>&1 || { tail -30 "$W/out/configure.log"; exit 1; }
cmake --build "$W/build" -j"$(nproc)" > "$W/out/build.log" 2>&1 || { grep -E "error|undefined" "$W/out/build.log" | sed 's/.*: //' | sort | uniq -c | sort -rn | head -30; exit 1; }
$X-strip -o "$W/out/OpenScreamer" "$W/build/openscreamer"
$X-readelf -d "$W/out/OpenScreamer" | grep NEEDED
ls -la "$W/out/OpenScreamer"
