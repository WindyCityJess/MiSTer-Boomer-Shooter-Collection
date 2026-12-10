#!/bin/bash
# Carmageddon (Dethrace) for the Pinedra GPU core: BRender's glrend with its
# fixed-function OpenGL 1.x path (BRENDER_GL1), drawn through the Pinedra
# runtime's SDL2 and libGL; the hybrid library on its Pinedra bridge for the
# pad, sound and OSD. Runs in WSL, no Docker. See ../PINEDRA.md.
#
# usage: build_pinedra.sh [arm|host|host-gl3|all] [RelWithDebInfo|Release|Debug]
#   arm       ARM binary for the MiSTer       -> $OUT/arm/Dethrace (stripped), dethrace (symbols)
#   host      the same code for this PC (Mesa's libGL with a compatibility
#             context, the system's libSDL2)  -> $OUT/host/dethrace
#   host-gl3  the PC build with glrend's own GL 3.1 shader path, to compare
#             pictures with                   -> $OUT/host-gl3/dethrace
#
# The sources are HEAD's (git archive: other sessions' uncommitted work stays
# out) with this build's own files laid over them from the working tree; the
# hybrid library is shared/Hybrid_MiSTer's (HEAD), built with -DMISTER_PINEDRA.
#
# Environment:
#   OUT=~/dethrace-pinedra                  build directory
#   PINEDRA_RUNTIME=~/pinedra/runtime/pinedra-runtime-dev-0.5.74/runtime
#   PINEDRA_GLINC=~/pinedra/glinc           GL/gl.h, GL/glext.h
#   HOST_SDL_INCLUDE=~/ionfury/host-sdl/prefix/include   SDL2 headers for the PC builds
set -e
TARGET=${1:-arm}
TYPE=${2:-RelWithDebInfo}
HERE=$(cd "$(dirname "$0")" && pwd)
CARMA=$(cd "$HERE/.." && pwd)
REPO=$(cd "$CARMA/../.." && pwd)
OUT=${OUT:-$HOME/dethrace-pinedra}
R=${PINEDRA_RUNTIME:-$HOME/pinedra/runtime/pinedra-runtime-dev-0.5.74/runtime}
GLINC=${PINEDRA_GLINC:-$HOME/pinedra/glinc}
HOST_SDL_INCLUDE=${HOST_SDL_INCLUDE:-$HOME/ionfury/host-sdl/prefix/include}
export PATH=$HOME/ionfury/bin:$PATH

# This build's files (under games/Carmageddon/dethrace/): the GL1 path of glrend,
# the CMake options and the MiSTer platform's OpenGL window, the game's overlay
# hook (the flush before the pratcam, gPD_overlay_hook)
GL=dethrace/lib/BRender-v1.3.2/drivers/glrend
DR=dethrace/src/DETHRACE
OWN_FILES="
$GL/CMakeLists.txt
$GL/drv.h
$GL/drv_ip.h
$GL/gl1.h
$GL/gl1rend.c
$GL/video.c
$GL/devpmglf.c
$GL/devpixmp.c
$GL/gstored.c
$GL/v1model.c
$GL/renderer.c
$GL/util.c
$GL/sbuffer.c
$GL/sbuffer.h
dethrace/src/harness/CMakeLists.txt
dethrace/src/harness/platforms/mister.c
$DR/pd/sys.h
$DR/pc-all/allsys.c
$DR/common/graphics.c
$DR/common/pratcam.c
$DR/common/displays.c
$DR/common/pratcam.h
$DR/common/init.c
$DR/common/flicplay.c
"

sources() {
    rm -rf "$OUT/src.new"
    mkdir -p "$OUT/src.new/dethrace" "$OUT/src.new/hybrid" "$OUT/src"
    (cd "$REPO" && git archive HEAD games/Carmageddon/dethrace) | tar -x -C "$OUT/src.new/dethrace" --strip-components=3
    (cd "$REPO" && git archive HEAD shared/Hybrid_MiSTer/hps shared/Hybrid_MiSTer/pinedra shared/Hybrid_MiSTer/tools) | tar -x -C "$OUT/src.new/hybrid" --strip-components=2
    for f in $OWN_FILES; do
        mkdir -p "$OUT/src.new/dethrace/$(dirname "$f")"
        cp "$CARMA/dethrace/$f" "$OUT/src.new/dethrace/$f"
    done
    # only what changed gets a new time: the next build compiles that alone
    rsync -r --checksum --delete "$OUT/src.new/" "$OUT/src/"
    rm -rf "$OUT/src.new"
}

# SDL2 as an imported shared library, for find_package(SDL2 CONFIG)
sdl_config() { # dir include-dirs library
    mkdir -p "$1"
    cat > "$1/SDL2Config.cmake" <<EOF
set(SDL2_FOUND TRUE)
set(SDL2_INCLUDE_DIRS "$2")
set(SDL2_LIBRARIES SDL2::SDL2)
if(NOT TARGET SDL2::SDL2)
  add_library(SDL2::SDL2 SHARED IMPORTED)
  set_target_properties(SDL2::SDL2 PROPERTIES IMPORTED_LOCATION "$3" INTERFACE_INCLUDE_DIRECTORIES "$2")
endif()
EOF
    echo 'set(PACKAGE_VERSION 2.30.9)
set(PACKAGE_VERSION_COMPATIBLE TRUE)' > "$1/SDL2ConfigVersion.cmake"
}

build_arm() {
    [ -f "$R/lib/libGL.so.1" ] || { echo "no Pinedra runtime at $R"; exit 1; }
    sdl_config "$OUT/cmake-arm" "$R/sdl2/include;$R/sdl2/include/SDL2" "$R/lib/libSDL2-2.0.so.0"
    local FLAGS="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -fno-pie -idirafter $GLINC -I$R/include"
    # -shared-libgcc: no static unwinder next to the MiSTer's libgcc_s (games/UnrealTournament/PINEDRA.md, "The d8 crash")
    cmake -S "$OUT/src/dethrace/dethrace" -B "$OUT/arm" -G Ninja -DCMAKE_BUILD_TYPE="$TYPE" \
        -DCMAKE_TOOLCHAIN_FILE="$OUT/src/dethrace/toolchain/mister.cmake" \
        -DCMAKE_C_FLAGS="$FLAGS" -DCMAKE_C_FLAGS_RELWITHDEBINFO="-O2 -g" -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
        -DCMAKE_EXE_LINKER_FLAGS="-no-pie -shared-libgcc -Wl,--allow-shlib-undefined" \
        -DDETHRACE_PLATFORM_SDL2=OFF -DDETHRACE_PLATFORM_MISTER=ON -DDETHRACE_MISTER_PINEDRA=ON \
        -DMISTER_HYBRID_HPS="$OUT/src/hybrid/hps" -DDETHRACE_SOUND_ENABLED=ON -DDETHRACE_NET_ENABLED=OFF \
        -DBRENDER_GL1=ON -DBRENDER_GL1_LIBRARY="$R/lib/libGL.so.1" \
        -DSDL2_DIR="$OUT/cmake-arm" > "$OUT/arm-configure.log" 2>&1 || { tail -30 "$OUT/arm-configure.log"; exit 1; }
    cmake --build "$OUT/arm" -j"$(nproc)" > "$OUT/arm-build.log" 2>&1 || { grep -E "error|undefined" "$OUT/arm-build.log" | head -40; tail -20 "$OUT/arm-build.log"; exit 1; }
    grep -E "warning" "$OUT/arm-build.log" | grep -E "gl1rend|mister.c" | head -20 || true
    arm-linux-gnueabihf-strip -o "$OUT/arm/Dethrace" "$OUT/arm/dethrace"

    # what it needs on the MiSTer: the runtime's SDL2 and GL, glibc no newer than the MiSTer's (2.31)
    echo "== arm/Dethrace"
    ls -la "$OUT/arm/Dethrace"
    md5sum "$OUT/arm/Dethrace"
    arm-linux-gnueabihf-readelf -d "$OUT/arm/Dethrace" | grep NEEDED
    echo -n "newest glibc symbol: "
    arm-linux-gnueabihf-objdump -T "$OUT/arm/Dethrace" | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -1
    echo -n "libgcc_s versions needed: "
    arm-linux-gnueabihf-objdump -T "$OUT/arm/Dethrace" | grep -o 'GCC_[0-9.]*' | sort -uV | tr '\n' ' '; echo
    if arm-linux-gnueabihf-nm "$OUT/arm/dethrace" | grep -q ' [tT] _Unwind_VRS_Pop$'; then
        echo "ERROR: a static unwinder (libgcc_eh) is linked in"; exit 1
    fi
    # every GL function it calls must be in Pinedra's driver (the stub has its names)
    local missing=$(arm-linux-gnueabihf-nm -u "$OUT/arm/dethrace" | awk '$2 ~ /^gl[A-Z]/ {print $2}' | sort -u | while read -r s; do
        arm-linux-gnueabihf-nm -D --defined-only "$R/lib/libGL.so.1" | awk '{print $3}' | grep -qx "$s" || echo "$s"; done)
    [ -z "$missing" ] || { echo "ERROR: GL functions the Pinedra driver does not have: $missing"; exit 1; }
}

build_host() { # dir gl1(ON|OFF)
    local SDLLIB=$(ls /usr/lib/x86_64-linux-gnu/libSDL2-2.0.so.0 2>/dev/null)
    local GLLIB=$(ls /usr/lib/x86_64-linux-gnu/libGL.so.1 2>/dev/null)
    [ -n "$SDLLIB" ] && [ -n "$GLLIB" ] || { echo "host: no libSDL2-2.0.so.0 or libGL.so.1"; exit 1; }
    sdl_config "$OUT/cmake-host" "$HOST_SDL_INCLUDE;$HOST_SDL_INCLUDE/SDL2" "$SDLLIB"
    cmake -S "$OUT/src/dethrace/dethrace" -B "$OUT/$1" -G Ninja -DCMAKE_BUILD_TYPE="$TYPE" \
        -DCMAKE_C_FLAGS="-idirafter $GLINC -I$R/include" -DCMAKE_C_FLAGS_RELWITHDEBINFO="-O2 -g" -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
        -DDETHRACE_PLATFORM_SDL2=OFF -DDETHRACE_PLATFORM_MISTER=ON -DDETHRACE_MISTER_PINEDRA=ON \
        -DMISTER_HYBRID_HPS="$OUT/src/hybrid/hps" -DDETHRACE_SOUND_ENABLED=OFF -DDETHRACE_NET_ENABLED=OFF \
        -DBRENDER_GL1="$2" -DBRENDER_GL1_LIBRARY="$GLLIB" \
        -DSDL2_DIR="$OUT/cmake-host" > "$OUT/$1-configure.log" 2>&1 || { tail -30 "$OUT/$1-configure.log"; exit 1; }
    cmake --build "$OUT/$1" -j"$(nproc)" > "$OUT/$1-build.log" 2>&1 || { grep -E "error|undefined" "$OUT/$1-build.log" | head -40; tail -20 "$OUT/$1-build.log"; exit 1; }
    grep -E "warning" "$OUT/$1-build.log" | grep -E "gl1rend|mister.c" | head -20 || true
    ls -la "$OUT/$1/dethrace"
}

mkdir -p "$OUT"
sources
case "$TARGET" in
    arm) build_arm ;;
    host) build_host host ON ;;
    host-gl3) build_host host-gl3 OFF ;;
    all) build_host host ON; build_host host-gl3 OFF; build_arm ;;
    *) echo "usage: $0 [arm|host|host-gl3|all] [build type]"; exit 1 ;;
esac
