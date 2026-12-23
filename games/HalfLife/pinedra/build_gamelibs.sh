#!/bin/bash
# Half-Life's, Opposing Force's and Blue Shift's game libraries (hlsdk-portable) rebuilt as Danik's Xash3D release built
# them (xash3d build.sh: the same branches, CMake flags and compiler, Debian bullseye's arm-linux-gnueabihf GCC 10.2.1-6),
# with the node graph's guards of patch_nodes.py. WindyCityJess, 2026-12-23; written with the assistance of AI.
# usage: build_gamelibs.sh [patched|plain]   -> ~/hlsdk-pinedra/out/<mode>/<game>/{dlls,cl_dlls}/*.so
#   plain: no patch, to compare with Danik's release (the same bytes when the source and compiler are his)
# Needs: ~/xash3d-mister (git clone --recursive https://github.com/ItsDanik/Xash3D_MiSTer; hlsdk at its submodule commit,
# the bshift and opfor branches as worktrees in build/hlsdk-src, as its build.sh makes them) and the bullseye compiler
# unpacked in ~/bullseye-armhf/root (the .debs of gcc-10-cross 10.2.1-6cross1, binutils 2.35.2-2, cross-toolchain-base
# 2.31-9cross4 from archive.debian.org, dpkg-deb -x; gcc/g++ links to the -10 names).
set -e
MODE=${1:-patched}
HERE=$(cd "$(dirname "$0")" && pwd)
M=$HOME/xash3d-mister
W=$HOME/hlsdk-pinedra
TC=$HOME/bullseye-armhf/root
export PATH=$TC/usr/bin:$PATH
export LD_LIBRARY_PATH=$TC/usr/lib/x86_64-linux-gnu${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}
arm-linux-gnueabihf-g++ --version | head -1
mkdir -p "$W/src" "$W/build" "$W/out/$MODE"
for g in valve:hlsdk:hl bshift:build/hlsdk-src/bshift:hl gearbox:build/hlsdk-src/opfor:opfor; do
    DIR=${g%%:*}; SERVER=${g##*:}; SRCREL=${g#*:}; SRCREL=${SRCREL%:*}
    S=$W/src/$MODE-$DIR
    rsync -a --delete --exclude .git "$M/$SRCREL/" "$S/"
    [ "$MODE" = patched ] && python3 "$HERE/patch_nodes.py" "$S" hlsdk
    B=$W/build/$MODE-$DIR
    rm -rf "$B"
    cmake -S "$S" -B "$B" -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=$M/hybrid/toolchain/mister.cmake \
        -DCMAKE_C_FLAGS=-marm -DCMAKE_CXX_FLAGS=-marm -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
        -DCMAKE_SHARED_LINKER_FLAGS='-static-libstdc++ -static-libgcc' -DSERVER_LIBRARY_NAME=$SERVER \
        -DCMAKE_INSTALL_PREFIX="$W/out/$MODE" > "$W/build/$MODE-$DIR.log" 2>&1
    cmake --build "$B" -j"$(nproc)" >> "$W/build/$MODE-$DIR.log" 2>&1 || { tail -30 "$W/build/$MODE-$DIR.log"; exit 1; }
    rm -rf "$W/out/$MODE/$DIR"
    cmake --install "$B" >> "$W/build/$MODE-$DIR.log" 2>&1
done
# Blue Shift's server library under both names (liblist.gam: hl.dll, gamedll_linux dlls/bshift.so)
cp "$W/out/$MODE/bshift/dlls/hl_armv7hf.so" "$W/out/$MODE/bshift/dlls/bshift_armv7hf.so"
md5sum "$W"/out/$MODE/*/*/*.so
