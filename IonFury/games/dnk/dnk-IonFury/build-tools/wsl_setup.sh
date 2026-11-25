#!/bin/bash
# Toolchain + host tools for building Ion Fury (EDuke32 FURY=1) for MiSTer, no docker/sudo.
set -e
W=~/ionfury
cd "$W"
for t in make cmake python3 curl gcc g++ xz pkg-config git patch; do
    printf '%s: ' "$t"; command -v "$t" || echo MISSING
done
if [ ! -x "$W/x-tools/armv7-neon-linux-gnueabihf/bin/armv7-neon-linux-gnueabihf-gcc" ]; then
    curl -fsSL https://github.com/tttapa/toolchains/releases/download/1.4.0/x-tools-armv7-neon-linux-gnueabihf-gcc14.tar.xz | tar -xJ -C "$W"
fi
ls "$W/x-tools"
"$W/x-tools/armv7-neon-linux-gnueabihf/bin/armv7-neon-linux-gnueabihf-gcc" --version | head -1
# glibc version of the sysroot (MiSTer has 2.31)
ls "$W/x-tools/armv7-neon-linux-gnueabihf/armv7-neon-linux-gnueabihf/sysroot/lib/" | grep -E '^libc[.-]' | head
if ! command -v cmake >/dev/null; then
    [ -d "$W/cmake" ] || { curl -fsSL https://github.com/Kitware/CMake/releases/download/v3.31.6/cmake-3.31.6-linux-x86_64.tar.gz | tar -xz -C "$W" && mv "$W/cmake-3.31.6-linux-x86_64" "$W/cmake"; }
    "$W/cmake/bin/cmake" --version | head -1
fi
