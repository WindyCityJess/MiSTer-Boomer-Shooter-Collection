#!/bin/bash
# Unreal Tournament (SurrealEngine) for the Pinedra GPU core: the GL1 render
# device, the Pinedra runtime's SDL2 and libGL. Runs in WSL. See ../PINEDRA.md.
#
# usage: build_pinedra.sh [arm|host|all] [Release|RelWithDebInfo|Debug]
#   arm   ARM binary for the MiSTer     -> $OUT/arm/surrealengine (+ SurrealEngine.pk3)
#   host  the same code for this PC (Mesa's libGL, the system's libSDL2), to
#         compare frames with the software device (SURREAL_SHOT)
#
# The sources are HEAD's (git archive: other sessions' uncommitted work stays
# out) with this build's own files laid over them from the working tree.
#
# Environment:
#   OUT=~/ut-pinedra                        build directory
#   PINEDRA_RUNTIME=~/pinedra/runtime/pinedra-runtime-dev-0.5.74/runtime
#   PINEDRA_GLINC=~/pinedra/glinc           GL/gl.h, GL/glext.h
#   PK3=~/ut-pad/SurrealEngine.pk3          the engine's resources from a native build (arm)
#   HOST_SDL_INCLUDE=~/ionfury/host-sdl/prefix/include   SDL2 headers for the host build
set -e
TARGET=${1:-arm}
TYPE=${2:-Release}
HERE=$(cd "$(dirname "$0")" && pwd)
UT=$(cd "$HERE/.." && pwd)
REPO=$(cd "$UT/../.." && pwd)
OUT=${OUT:-$HOME/ut-pinedra}
R=${PINEDRA_RUNTIME:-$HOME/pinedra/runtime/pinedra-runtime-dev-0.5.74/runtime}
GLINC=${PINEDRA_GLINC:-$HOME/pinedra/glinc}
PK3=${PK3:-$HOME/ut-pad/SurrealEngine.pk3}
HOST_SDL_INCLUDE=${HOST_SDL_INCLUDE:-$HOME/ionfury/host-sdl/prefix/include}
export PATH=$HOME/ionfury/bin:$PATH

# This build's files: new ones and the three edited ones (CMake option, device
# factory, the OpenGL window)
OWN_FILES="
CMakeLists.txt
SurrealEngine/GameWindow.cpp
SurrealEngine/RenderDevice/RenderDevice.cpp
SurrealEngine/MiSTer/mister_port_pinedra.c
SurrealEngine/MiSTer/MisterGamepad.cpp
SurrealEngine/Engine.cpp
SurrealEngine/ObjectTravelInfo.cpp
SurrealEngine/Render/RenderSubsystem.cpp
SurrealEngine/Render/BspClipper.cpp
SurrealEngine/Render/BspClipper.h
SurrealEngine/RenderDevice/OpenGL1/GL1Api.h
SurrealEngine/RenderDevice/OpenGL1/GL1RenderDevice.cpp
SurrealEngine/RenderDevice/OpenGL1/GL1RenderDevice.h
SurrealEngine/RenderDevice/OpenGL1/GL1Textures.cpp
SurrealEngine/RenderDevice/OpenGL1/GL1Textures.h
"

sources() {
    rm -rf "$OUT/src.new"
    mkdir -p "$OUT/src.new" "$OUT/src"
    (cd "$REPO" && git archive HEAD games/UnrealTournament/surrealengine) | tar -x -C "$OUT/src.new" --strip-components=3
    for f in $OWN_FILES; do
        mkdir -p "$OUT/src.new/$(dirname "$f")"
        cp "$UT/surrealengine/$f" "$OUT/src.new/$f"
    done
    # only what changed gets a new time: the next build compiles that alone
    rsync -r --checksum --delete "$OUT/src.new/" "$OUT/src/"
    rm -rf "$OUT/src.new"
}

# The hybrid library on its Pinedra bridge (the pad, L4/R4, rumble: MisterGamepad.cpp): shared/Hybrid_MiSTer's
# hps/*.c at HEAD, built with -DMISTER_PINEDRA into $OUT/mh-<target>/libmh.a
build_mh() { # target(arm|host)
    local D="$OUT/mh-$1" CC=gcc AR=ar CF=""
    if [ "$1" = arm ]; then CC=arm-linux-gnueabihf-gcc; AR=arm-linux-gnueabihf-ar; CF="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -fno-pie"; fi
    rm -rf "$D" && mkdir -p "$D/src" "$D/obj"
    (cd "$REPO" && git archive HEAD shared/Hybrid_MiSTer/hps shared/Hybrid_MiSTer/tools) | tar -x -C "$D/src" --strip-components=2
    for f in "$D"/src/hps/*.c; do
        $CC -O2 -g $CF -DMISTER_PINEDRA -I"$D/src/hps" -c "$f" -o "$D/obj/$(basename "${f%.c}").o"
    done
    $AR rcs "$D/libmh.a" "$D"/obj/*.o
    MH_FLAGS="-DPINEDRA_MH_LIBRARY=$D/libmh.a -DPINEDRA_MH_INCLUDE=$D/src/hps"
}

# SDL2 as an imported shared library, for find_package(SDL2): SDL2::SDL2 (and
# SDL2::SDL2-static, which the MISTER_HYBRID part of CMakeLists.txt names, the same)
sdl_config() { # dir include-dirs library
    mkdir -p "$1"
    cat > "$1/SDL2Config.cmake" <<EOF
set(SDL2_FOUND TRUE)
set(SDL2_INCLUDE_DIRS "$2")
set(SDL2_INCLUDE_DIR "$2")
set(SDL2_LIBRARIES SDL2::SDL2)
set(SDL2_LIBRARY SDL2::SDL2)
if(NOT TARGET SDL2::SDL2)
  add_library(SDL2::SDL2 SHARED IMPORTED)
  set_target_properties(SDL2::SDL2 PROPERTIES IMPORTED_LOCATION "$3" INTERFACE_INCLUDE_DIRECTORIES "$2")
  add_library(SDL2::SDL2-static INTERFACE IMPORTED)
  set_target_properties(SDL2::SDL2-static PROPERTIES INTERFACE_LINK_LIBRARIES SDL2::SDL2)
endif()
EOF
    echo 'set(PACKAGE_VERSION 2.30.9)
set(PACKAGE_VERSION_COMPATIBLE TRUE)' > "$1/SDL2ConfigVersion.cmake"
}

build_arm() {
    [ -f "$PK3" ] || { echo "no $PK3 (SurrealEngine.pk3 of a native build): PK3=<file>"; exit 1; }
    [ -f "$R/lib/libGL.so.1" ] || { echo "no Pinedra runtime at $R"; exit 1; }
    build_mh arm
    sdl_config "$OUT/cmake-arm" "$R/sdl2/include;$R/sdl2/include/SDL2" "$R/lib/libSDL2-2.0.so.0"
    local FLAGS="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -fno-pie -idirafter $GLINC"
    # -shared-libgcc, not -static-libgcc: glibc's backtrace() (Exception::Throw) dlopens the
    # MiSTer's /lib/libgcc_s.so.1, an older unwinder whose register block is 8 bytes shorter
    # than GCC 14's static one; mixed, they shift d8-d15 by one register. See ../PINEDRA.md.
    cmake -S "$OUT/src" -B "$OUT/arm" -G Ninja -DCMAKE_BUILD_TYPE="$TYPE" \
        -DCMAKE_TOOLCHAIN_FILE="$UT/hybrid/toolchain/mister.cmake" \
        -DCMAKE_C_FLAGS="$FLAGS" -DCMAKE_CXX_FLAGS="$FLAGS" \
        -DCMAKE_EXE_LINKER_FLAGS="-no-pie -static-libstdc++ -shared-libgcc -Wl,--allow-shlib-undefined" \
        -DMISTER_HYBRID=ON -DMISTER_PINEDRA=ON -DENABLE_SDL3=OFF \
        -DSDL2_DIR="$OUT/cmake-arm" -DPINEDRA_GL_LIBRARY="$R/lib/libGL.so.1" \
        -DSURREAL_HOST_PK3="$PK3" $MH_FLAGS > "$OUT/arm-configure.log"
    cmake --build "$OUT/arm" --target SurrealEngine -j"$(nproc)" > "$OUT/arm-build.log" 2>&1 || { tail -40 "$OUT/arm-build.log"; exit 1; }
    cp "$OUT/arm/SurrealEngine" "$OUT/arm/surrealengine"

    # what it needs on the MiSTer: the runtime's SDL2 and GL, glibc no newer than the MiSTer's (2.31)
    echo "== arm/surrealengine"
    ls -la "$OUT/arm/surrealengine"
    md5sum "$OUT/arm/surrealengine"
    arm-linux-gnueabihf-readelf -d "$OUT/arm/surrealengine" | grep NEEDED
    echo -n "newest glibc symbol: "
    arm-linux-gnueabihf-objdump -T "$OUT/arm/surrealengine" | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -1
    echo -n "libgcc_s versions needed (up to GCC_4.0.0: any libgcc_s since GCC 4): "
    arm-linux-gnueabihf-objdump -T "$OUT/arm/surrealengine" | grep -o 'GCC_[0-9.]*' | sort -uV | tr '\n' ' '; echo
    # one unwinder only: none of libgcc_eh may be linked in
    if arm-linux-gnueabihf-nm "$OUT/arm/surrealengine" | grep -q ' [tT] _Unwind_VRS_Pop$'; then
        echo "ERROR: a static unwinder (libgcc_eh) is linked in"; exit 1
    fi
}

build_host() {
    local SDLLIB=$(ls /usr/lib/x86_64-linux-gnu/libSDL2-2.0.so.0 2>/dev/null)
    local GLLIB=$(ls /usr/lib/x86_64-linux-gnu/libGL.so.1 2>/dev/null)
    [ -n "$SDLLIB" ] && [ -n "$GLLIB" ] || { echo "host: no libSDL2-2.0.so.0 or libGL.so.1"; exit 1; }
    build_mh host
    sdl_config "$OUT/cmake-host" "$HOST_SDL_INCLUDE;$HOST_SDL_INCLUDE/SDL2" "$SDLLIB"
    local FLAGS="-idirafter $GLINC"
    cmake -S "$OUT/src" -B "$OUT/host" -G Ninja -DCMAKE_BUILD_TYPE="$TYPE" \
        -DCMAKE_C_FLAGS="$FLAGS" -DCMAKE_CXX_FLAGS="$FLAGS" \
        -DMISTER_HYBRID=ON -DMISTER_PINEDRA=ON -DENABLE_SDL3=OFF \
        -DSDL2_DIR="$OUT/cmake-host" -DPINEDRA_GL_LIBRARY="$GLLIB" $MH_FLAGS > "$OUT/host-configure.log"
    cmake --build "$OUT/host" --target SurrealEngine -j"$(nproc)" > "$OUT/host-build.log" 2>&1 || { tail -40 "$OUT/host-build.log"; exit 1; }
    ls -la "$OUT/host/SurrealEngine" "$OUT/host/SurrealEngine.pk3"
}

mkdir -p "$OUT"
sources
case "$TARGET" in
    arm) build_arm ;;
    host) build_host ;;
    all) build_host; build_arm ;;
    *) echo "usage: $0 [arm|host|all] [build type]"; exit 1 ;;
esac
