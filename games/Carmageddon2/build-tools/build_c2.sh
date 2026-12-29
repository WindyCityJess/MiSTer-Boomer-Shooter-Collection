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
    case "$STEP" in host | arm-check) mkdir -p "$SRCDIR"; rsync -r --checksum --delete "$REPO/games/Carmageddon2/carpocalypse2/" "$SRCDIR/" ;; esac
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
        -DCMAKE_C_FLAGS="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -fno-pie" -DCMAKE_C_FLAGS_RELWITHDEBINFO="-O2 -g" \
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

case "$STEP" in
    deps) deps ;;
    src) src ;;
    data) data ;;
    host) host ;;
    arm-check) arm_check ;;
    *) echo "usage: $0 deps|src|data|host|arm-check [build type]"; exit 1 ;;
esac
