#!/bin/bash
. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"   # EDUKE32, SS1_HOST, SCRATCH, WINHOME
# Build Ion Fury (EDuke32 FURY=1, MISTER_HYBRID=1) for MiSTer without docker.
# usage: wsl_build.sh [profile|release]   (profile: MISTER_PROFILE=1, symbols kept)
set -e
KIND=${1:-profile}
W=~/ionfury
R=$W/EDuke32_MiSTer
PATCH="$WINHOME/Desktop/Ion Fury/games/dnk/EDuke32_FURY/ionfury-mister.patch"

# arm-linux-gnueabihf-* names (what mister.cmake and build.sh use) -> tttapa toolchain
TC=$W/x-tools/armv7-neon-linux-gnueabihf/bin
mkdir -p "$W/bin"
for f in "$TC"/armv7-neon-linux-gnueabihf-*; do
    ln -sf "$f" "$W/bin/arm-linux-gnueabihf-${f##*/armv7-neon-linux-gnueabihf-}"
done
export PATH=$W/bin:$PATH

cd "$R"
# SDL2 with the hybrid drivers (once)
if [ ! -f build/sdl/mister/prefix/lib/libSDL2.a ]; then
    sh hybrid/sdl2/build.sh mister build/sdl
fi

# the add-on's patch, once (git apply --check tells whether it is already in)
if git -C eduke32 apply --check "$PATCH" 2>/dev/null; then
    git -C eduke32 apply "$PATCH"
    echo "patch applied"
else
    git -C eduke32 apply --reverse --check "$PATCH" && echo "patch already applied"
fi

PREFIX=$R/build/sdl/mister/prefix
OBJ=$R/build/fury-$KIND/obj
MAKEOPTS=(MISTER_HYBRID=1 FURY=1 PRETTY_OUTPUT=0 LTO=0 "obj=$OBJ" "SDLCONFIG=$PREFIX/bin/sdl2-config"
          RELEASE=1 CROSS=arm-linux-gnueabihf- ARCH=armv7l
          "OPTOPT=-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -fno-pie"
          "CUSTOMOPT=-static-libstdc++ -static-libgcc")
[ "$KIND" = profile ] && MAKEOPTS+=(MISTER_PROFILE=1 STRIP=)
[ -n "$EXTRA" ] && MAKEOPTS+=("$EXTRA")
make -C eduke32 -j"$(nproc)" fury "${MAKEOPTS[@]}" > "$R/build/fury-$KIND.log" 2>&1 || { tail -40 "$R/build/fury-$KIND.log"; exit 1; }
ls -la eduke32/fury* eduke32/eduke32 2>/dev/null || true
mkdir -p "$R/build/fury-$KIND"
for b in eduke32/fury eduke32/eduke32; do [ -f "$b" ] && mv -f "$b" "$R/build/fury-$KIND/fury"; done
ls -la "$R/build/fury-$KIND/fury"
