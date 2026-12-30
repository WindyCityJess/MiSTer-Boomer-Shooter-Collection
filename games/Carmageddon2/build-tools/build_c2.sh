#!/bin/bash
# Carmageddon II: Carpocalypse Now, from Carpocalypse2 (Link4Electronics, GPL-3.0),
# the open decompilation of the game with BRender and an SDL3 platform.
# First stage of the Pinedra port: everything that can be done on the PC.
# Runs in WSL Ubuntu, no Docker, no system packages. See ../PINEDRA.md.
#
# usage: build_c2.sh <step> [build type]
#   deps       SDL3 (from source), glslang and innoextract (their releases)  -> $W/tools
#   src        upstream at the pinned commit                                  -> $W/Carpocalypse2
#   data       DATA and music out of the GOG installer ($SETUP)               -> $W/gog, a run folder $W/run
#   host       upstream as it is for this PC (SDL3 platform, all renderers)   -> $W/build-host/carpocalypse2
#   arm-check  the same tree cross-compiled for the MiSTer's CPU with a
#              console-only SDL3: proof that the game's code builds for
#              32-bit ARM. NOT a Pinedra build (no Pinedra SDL2 platform and
#              no fixed-function path yet).                                   -> $W/build-arm/carpocalypse2
#   mister-host  the MiSTer platform (platform/mister: SDL2, the hybrid library) for this PC with glrend's
#                shaders, to test the platform by itself                      -> $W/build-mister-host/carpocalypse2
#   mister-gl1   the same with glrend's fixed-function path (BRENDER_GL1) on Mesa's compatibility context: the
#                code the MiSTer runs, on the PC (run_mister.sh)              -> $W/build-mister-gl1/carpocalypse2
#   pinedra      the ARM binary for the Pinedra GPU core: the runtime's SDL2 and libGL, with the checks of
#                games/Carmageddon/build-tools/build_pinedra.sh               -> $W/build-pinedra/Carmageddon2
#                (stripped; carpocalypse2 beside it has the symbols; qemu_test.sh runs it under qemu)
#
# Nothing is written into the repository; no game data comes near it.
#
# Environment:
#   W=~/carma2-work     work folder (sources, tools, data, builds)
#   SETUP=...           the GOG installer (default: games/Carmageddon/originals/...)
set -e
STEP=${1:-host}
TYPE=${2:-RelWithDebInfo}
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../../.." && pwd)
W=${W:-$HOME/carma2-work}
T=$W/tools
SETUP=${SETUP:-$REPO/games/Carmageddon/originals/Carmageddon2CarpocalypseNow/setup_carmageddon2_2.1.0.28.exe}
UPSTREAM=https://github.com/Link4Electronics/Carpocalypse2.git
UPSTREAM_COMMIT=5a20d41e688213bd90d1108b651c2ff52ff1ef59   # main, 2026-11-15 (230 commits)
SDL3_TAG=release-3.4.16                                    # upstream's .github/sdl3-version.txt
GLSLANG_URL=https://github.com/KhronosGroup/glslang/releases/download/16.6.0/glslang-16.6.0-linux-x86_64-release.zip
INNOEXTRACT_URL=https://constexpr.org/innoextract/files/innoextract-1.9-linux.tar.xz
export PATH=$T/glslang/bin:$HOME/ionfury/bin:$PATH
mkdir -p "$W" "$T" "$W/dl"
# The source the builds use: the repository's copy (games/Carmageddon2/carpocalypse2, made by vendor_c2.sh from the
# pinned upstream; our changes go there), copied to $W/src so that the build does not run on the Windows drive.
# C2_SRC=upstream builds the untouched clone ($W/Carpocalypse2) instead.
if [ "${C2_SRC:-}" != upstream ] && [ -f "$REPO/games/Carmageddon2/carpocalypse2/CMakeLists.txt" ]; then
    SRCDIR=$W/src
    case "$STEP" in host | arm-check | mister-host | mister-gl1 | pinedra) mkdir -p "$SRCDIR"; rsync -r --checksum --delete "$REPO/games/Carmageddon2/carpocalypse2/" "$SRCDIR/" ;; esac
else
    SRCDIR=$W/Carpocalypse2
fi

sdl3_source() {
    [ -d "$W/dl/SDL" ] || git clone --depth 1 --branch "$SDL3_TAG" https://github.com/libsdl-org/SDL.git "$W/dl/SDL"
}

deps() {
    cd "$W/dl"
    if [ ! -x "$T/glslang/bin/glslang" ]; then
        curl -fsSL -o glslang.zip "$GLSLANG_URL"
        rm -rf "$T/glslang"; mkdir -p "$T/glslang"; (cd "$T/glslang" && unzip -q "$W/dl/glslang.zip")
    fi
    if [ ! -x "$T/innoextract" ]; then
        curl -fsSL -o innoextract.tar.xz "$INNOEXTRACT_URL"
        rm -rf ie; mkdir ie; tar -xJf innoextract.tar.xz -C ie
        cp "$(find ie -path '*amd64*' -name innoextract -type f | head -1)" "$T/innoextract"; chmod +x "$T/innoextract"
    fi
    if [ ! -f "$T/sdl3/lib/cmake/SDL3/SDL3Config.cmake" ]; then
        sdl3_source
        # X11 for Xvfb runs, offscreen and dummy besides; no Wayland, no XTest (their headers are not installed)
        cmake -S SDL -B SDL/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$T/sdl3" \
            -DSDL_UNIX_CONSOLE_BUILD=ON -DSDL_X11_XTEST=OFF -DSDL_WAYLAND=OFF -DSDL_SHARED=ON -DSDL_STATIC=OFF \
            -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF > "$W/dl/sdl3-configure.log" 2>&1 || { tail -30 "$W/dl/sdl3-configure.log"; exit 1; }
        cmake --build SDL/build -j"$(nproc)" > "$W/dl/sdl3-build.log" 2>&1 || { tail -30 "$W/dl/sdl3-build.log"; exit 1; }
        cmake --install SDL/build > /dev/null
    fi
    "$T/innoextract" --version | head -1
    "$T/glslang/bin/glslang" --version | head -1
    ls "$T/sdl3/lib/"libSDL3.so.0.*
}

src() {
    [ -d "$W/Carpocalypse2/.git" ] || git clone --recurse-submodules "$UPSTREAM" "$W/Carpocalypse2"
    cd "$W/Carpocalypse2"
    git fetch -q origin
    git checkout -q "$UPSTREAM_COMMIT"
    git submodule update --init --recursive -q
    git log -1 --format='%H %ad %s' --date=short
}

data() {
    [ -f "$SETUP" ] || { echo "no installer at $SETUP"; exit 1; }
    case "$W" in "$REPO"*) echo "W must be outside the repository"; exit 1 ;; esac
    if [ ! -d "$W/gog/app/DATA" ]; then
        rm -rf "$W/gog"; mkdir -p "$W/gog"
        "$T/innoextract" -s -d "$W/gog" -I app/DATA -I app/music "$SETUP"
    fi
    # the game writes its options and saved games into DATA: it runs on a copy
    if [ ! -d "$W/run/DATA" ]; then
        mkdir -p "$W/run"
        cp -r "$W/gog/app/DATA" "$W/run/DATA"
        ln -s "$W/gog/app/music" "$W/run/MUSIC"
    fi
    du -sh "$W/gog/app/DATA" "$W/gog/app/music"
}

host() {
    cmake -S "$SRCDIR" -B "$W/build-host" -G Ninja -DCMAKE_BUILD_TYPE="$TYPE" \
        -DCARPOCALYPSE2_PLATFORM=SDL3 -DCMAKE_PREFIX_PATH="$T/sdl3" -DCMAKE_BUILD_RPATH="$T/sdl3/lib" \
        > "$W/host-configure.log" 2>&1 || { tail -30 "$W/host-configure.log"; exit 1; }
    cmake --build "$W/build-host" -j"$(nproc)" > "$W/host-build.log" 2>&1 || { grep -E "error|undefined" "$W/host-build.log" | head -40; tail -15 "$W/host-build.log"; exit 1; }
    ls -la "$W/build-host/carpocalypse2"
}

arm_check() {
    command -v arm-linux-gnueabihf-gcc > /dev/null || { echo "no ARM toolchain in ~/ionfury/bin"; exit 1; }
    local TC=$REPO/games/Carmageddon/dethrace/toolchain/mister.cmake
    # SDL3 for ARM with no video or audio back ends: only so that the SDL3 platform compiles and links
    if [ ! -f "$T/sdl3-arm/lib/cmake/SDL3/SDL3Config.cmake" ]; then
        sdl3_source
        cmake -S "$W/dl/SDL" -B "$W/dl/SDL/build-arm" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$TC" \
            -DCMAKE_INSTALL_PREFIX="$T/sdl3-arm" -DSDL_UNIX_CONSOLE_BUILD=ON -DSDL_X11=OFF -DSDL_WAYLAND=OFF \
            -DSDL_ALSA=OFF -DSDL_PULSEAUDIO=OFF -DSDL_PIPEWIRE=OFF -DSDL_JACK=OFF -DSDL_SNDIO=OFF -DSDL_KMSDRM=OFF \
            -DSDL_OPENGL=OFF -DSDL_OPENGLES=OFF -DSDL_VULKAN=OFF -DSDL_LIBUDEV=OFF -DSDL_DBUS=OFF -DSDL_IBUS=OFF \
            -DSDL_LIBURING=OFF -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF \
            > "$W/dl/sdl3-arm-configure.log" 2>&1 || { tail -30 "$W/dl/sdl3-arm-configure.log"; exit 1; }
        cmake --build "$W/dl/SDL/build-arm" -j"$(nproc)" > "$W/dl/sdl3-arm-build.log" 2>&1 || { grep -E "error" "$W/dl/sdl3-arm-build.log" | head -20; tail -15 "$W/dl/sdl3-arm-build.log"; exit 1; }
        cmake --install "$W/dl/SDL/build-arm" > /dev/null
    fi
    cmake -S "$SRCDIR" -B "$W/build-arm" -G Ninja -DCMAKE_BUILD_TYPE="$TYPE" -DCMAKE_TOOLCHAIN_FILE="$TC" \
        -DCMAKE_C_FLAGS="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -fsigned-char -fno-pie" -DCMAKE_C_FLAGS_RELWITHDEBINFO="-O2 -g" \
        -DCMAKE_EXE_LINKER_FLAGS="-no-pie -shared-libgcc -Wl,--allow-shlib-undefined" \
        -DCMAKE_C_STANDARD_LIBRARIES="-ldl" \
        -DCARPOCALYPSE2_PLATFORM=SDL3 -DSDL3_DIR="$T/sdl3-arm/lib/cmake/SDL3" \
        > "$W/arm-configure.log" 2>&1 || { tail -30 "$W/arm-configure.log"; exit 1; }
    cmake --build "$W/build-arm" -j"$(nproc)" > "$W/arm-build.log" 2>&1 || { grep -E "error|undefined" "$W/arm-build.log" | head -40; tail -15 "$W/arm-build.log"; exit 1; }
    echo "== build-arm/carpocalypse2 (compile check only: SDL3 platform, not for Pinedra)"
    ls -la "$W/build-arm/carpocalypse2"
    file "$W/build-arm/carpocalypse2" | cut -d, -f1-3
    arm-linux-gnueabihf-size "$W/build-arm/carpocalypse2"
    arm-linux-gnueabihf-readelf -d "$W/build-arm/carpocalypse2" | grep NEEDED
    echo -n "newest glibc symbol: "
    arm-linux-gnueabihf-objdump -T "$W/build-arm/carpocalypse2" | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -1
}

#
# The MiSTer platform (carpocalypse2/src/carma2/platform/mister) and glrend's fixed-function path (BRENDER_GL1),
# as games/Carmageddon/build-tools/build_pinedra.sh builds Dethrace's.
#
R=${PINEDRA_RUNTIME:-$HOME/pinedra/runtime/pinedra-runtime-dev-0.5.74/runtime}
GLINC=${PINEDRA_GLINC:-$HOME/pinedra/glinc}
HOST_SDL_INCLUDE=${HOST_SDL_INCLUDE:-$HOME/ionfury/host-sdl/prefix/include}

# the hybrid library: shared/Hybrid_MiSTer's (HEAD: other sessions' uncommitted work stays out)
hybrid_sources() {
    rm -rf "$W/hybrid.new"; mkdir -p "$W/hybrid.new" "$W/hybrid"
    (cd "$REPO" && git archive HEAD shared/Hybrid_MiSTer/hps shared/Hybrid_MiSTer/pinedra shared/Hybrid_MiSTer/tools) | tar -x -C "$W/hybrid.new" --strip-components=2
    rsync -r --checksum --delete "$W/hybrid.new/" "$W/hybrid/"
    rm -rf "$W/hybrid.new"
}

# SDL2 as an imported shared library, for find_package(SDL2 CONFIG)
sdl2_config() { # dir include-dirs library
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

# the MiSTer platform for this PC: the system's SDL2 and Mesa. $1: build folder, $2: BRENDER_GL1 ON or OFF
mister_host() {
    local SDLLIB=/usr/lib/x86_64-linux-gnu/libSDL2-2.0.so.0 GLLIB=/usr/lib/x86_64-linux-gnu/libGL.so.1
    [ -f "$SDLLIB" ] && [ -f "$GLLIB" ] || { echo "no libSDL2-2.0.so.0 or libGL.so.1 on this PC"; exit 1; }
    hybrid_sources
    sdl2_config "$W/cmake-host" "$HOST_SDL_INCLUDE;$HOST_SDL_INCLUDE/SDL2" "$SDLLIB"
    cmake -S "$SRCDIR" -B "$W/$1" -G Ninja -DCMAKE_BUILD_TYPE="$TYPE" \
        -DCMAKE_C_FLAGS="-idirafter $GLINC -I$R/include" -DCMAKE_C_FLAGS_RELWITHDEBINFO="-O2 -g" \
        -DCARPOCALYPSE2_PLATFORM=MISTER -DMISTER_HYBRID_HPS="$W/hybrid/hps" \
        -DBRENDER_GL1="$2" -DBRENDER_GL1_LIBRARY="$GLLIB" -DSDL2_DIR="$W/cmake-host" \
        > "$W/$1-configure.log" 2>&1 || { tail -30 "$W/$1-configure.log"; exit 1; }
    cmake --build "$W/$1" -j"$(nproc)" > "$W/$1-build.log" 2>&1 || { grep -E "error|undefined" "$W/$1-build.log" | head -40; tail -15 "$W/$1-build.log"; exit 1; }
    grep -E "warning" "$W/$1-build.log" | grep -E "platform/mister|gl1" | head -20 || true
    ls -la "$W/$1/carpocalypse2"
}

# the Pinedra binary for the MiSTer: the runtime's SDL2 and libGL (a link stub; the installed driver at run time)
pinedra() {
    command -v arm-linux-gnueabihf-gcc > /dev/null || { echo "no ARM toolchain in ~/ionfury/bin"; exit 1; }
    [ -f "$R/lib/libGL.so.1" ] || { echo "no Pinedra runtime at $R"; exit 1; }
    local TC=$REPO/games/Carmageddon/dethrace/toolchain/mister.cmake
    local OUT=$W/build-pinedra
    hybrid_sources
    sdl2_config "$W/cmake-arm" "$R/sdl2/include;$R/sdl2/include/SDL2" "$R/lib/libSDL2-2.0.so.0"
    # -shared-libgcc: no static unwinder next to the MiSTer's libgcc_s (games/UnrealTournament/PINEDRA.md, "The d8 crash")
    cmake -S "$SRCDIR" -B "$OUT" -G Ninja -DCMAKE_BUILD_TYPE="$TYPE" -DCMAKE_TOOLCHAIN_FILE="$TC" \
        -DCMAKE_C_FLAGS="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -fsigned-char -fno-pie -idirafter $GLINC -I$R/include" \
        -DCMAKE_C_FLAGS_RELWITHDEBINFO="-O2 -g" \
        -DCMAKE_EXE_LINKER_FLAGS="-no-pie -shared-libgcc -Wl,--allow-shlib-undefined" -DCMAKE_SKIP_RPATH=ON \
        -DCARPOCALYPSE2_PLATFORM=MISTER -DMISTER_HYBRID_HPS="$W/hybrid/hps" \
        -DBRENDER_GL1=ON -DBRENDER_GL1_LIBRARY="$R/lib/libGL.so.1" -DSDL2_DIR="$W/cmake-arm" \
        > "$W/pinedra-configure.log" 2>&1 || { tail -30 "$W/pinedra-configure.log"; exit 1; }
    cmake --build "$OUT" -j"$(nproc)" > "$W/pinedra-build.log" 2>&1 || { grep -E "error|undefined" "$W/pinedra-build.log" | head -40; tail -15 "$W/pinedra-build.log"; exit 1; }
    grep -E "warning" "$W/pinedra-build.log" | grep -E "platform/mister|gl1" | head -20 || true
    arm-linux-gnueabihf-strip -o "$OUT/Carmageddon2" "$OUT/carpocalypse2"

    # what it needs on the MiSTer: the runtime's SDL2 and GL, glibc no newer than the MiSTer's
    echo "== build-pinedra/Carmageddon2 (stripped; carpocalypse2 has the symbols)"
    ls -la "$OUT/Carmageddon2"
    md5sum "$OUT/Carmageddon2"
    arm-linux-gnueabihf-readelf -d "$OUT/Carmageddon2" | grep NEEDED
    echo -n "newest glibc symbol: "
    arm-linux-gnueabihf-objdump -T "$OUT/Carmageddon2" | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -1
    echo -n "libgcc_s versions needed: "
    arm-linux-gnueabihf-objdump -T "$OUT/Carmageddon2" | grep -o 'GCC_[0-9.]*' | sort -uV | tr '\n' ' '; echo
    if arm-linux-gnueabihf-nm "$OUT/carpocalypse2" | grep -q ' [tT] _Unwind_VRS_Pop$'; then
        echo "ERROR: a static unwinder (libgcc_eh) is linked in"; exit 1
    fi
    # every GL function it calls must be in Pinedra's driver (the stub has its names)
    local missing=$(arm-linux-gnueabihf-nm -u "$OUT/carpocalypse2" | awk '$2 ~ /^gl[A-Z]/ {print $2}' | sort -u | while read -r s; do
        arm-linux-gnueabihf-nm -D --defined-only "$R/lib/libGL.so.1" | awk '{print $3}' | grep -qx "$s" || echo "$s"; done)
    [ -z "$missing" ] || { echo "ERROR: GL functions the Pinedra driver does not have: $missing"; exit 1; }
    echo "GL functions called: $(arm-linux-gnueabihf-nm -u "$OUT/carpocalypse2" | awk '$2 ~ /^gl[A-Z]/' | wc -l), all in the Pinedra driver"
}

case "$STEP" in
    mister-host) mister_host build-mister-host OFF ;;
    mister-gl1) mister_host build-mister-gl1 ON ;;
    pinedra) pinedra ;;
    deps) deps ;;
    src) src ;;
    data) data ;;
    host) host ;;
    arm-check) arm_check ;;
    *) echo "usage: $0 deps|src|data|host|arm-check|mister-host|mister-gl1|pinedra [build type]"; exit 1 ;;
esac
