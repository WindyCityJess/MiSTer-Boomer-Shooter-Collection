#!/bin/bash
# Descent and Descent II for the Pinedra GPU core with the hybrid core's game code: ItsDanik's DXXRebirth_MiSTer
# (github.com/ItsDanik/DXXRebirth_MiSTer, its game submodule ItsDanik/dxx-rebirth, branch mister: the software
# renderer, the pad's layout, the OSD's options and cheats, the FM / MIDI music of the hybrid core) with its sources
# as they are, on the hybrid SDL shim and the library's Pinedra bridge (shared/Hybrid_MiSTer/pinedra): the game's
# 320 x 200 or 320 x 240 frame is scaled by the GPU over the whole screen. build.sh is the other build: upstream
# DXX-Rebirth with its OpenGL renderer, without the MiSTer code.
# WindyCityJess, 2026-12-14; written with the assistance of AI.
# usage: build_hybrid.sh    -> ~/dxx-pinedra-hybrid/out/d1x-rebirth, d2x-rebirth (stripped)
# Sources: ~/ionfury/third/DXXRebirth_MiSTer (cloned, with its dxxrebirth submodule); PhysicsFS from build.sh's
# work folder (~/dxx-pinedra/prefix: run build.sh once); SDL2_mixer: the hybrid builds' static library; SDL2_image
# (the PCX screens): the Pinedra runtime's.
set -e
W=$HOME/dxx-pinedra-hybrid
SRC=${SRC:-$HOME/ionfury/third/DXXRebirth_MiSTer/dxxrebirth}
PHYS=$HOME/dxx-pinedra/prefix
HP=${HYBRID_SDL_PREFIX:-$HOME/ionfury/EDuke32_MiSTer/build/sdl/mister/prefix}
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../../.." && pwd)
export PATH=$HOME/ionfury/bin:$HOME/.local/bin:$PATH
[ -f "$PHYS/lib/libphysfs.a" ] || { echo "no $PHYS/lib/libphysfs.a: run build.sh first"; exit 1; }
[ -f "$SRC/SConstruct" ] || { echo "no $SRC (git submodule update --init dxxrebirth)"; exit 1; }
mkdir -p "$W/out"
PND_MIXER_INC=$HP/include/SDL2
. "$REPO/shared/Hybrid_MiSTer/pinedra/hybrid_sdl_kit.sh"
rsync -a --delete --exclude .git --exclude build-pnd "$SRC/" "$W/src/"
# pkg-config answers: the runtime's SDL2 (the kit's sdl2.pc), the hybrid builds' static SDL2_mixer after it
cat > "$W/pc/SDL2_mixer.pc" <<EOT
Name: SDL2_mixer
Description: the hybrid builds' static SDL2_mixer, its headers after the Pinedra runtime's SDL2
Version: 2.8.2
Requires: sdl2
Libs: $HP/lib/libSDL2_mixer.a $HP/lib/libvorbisfile.a $HP/lib/libvorbis.a $HP/lib/libogg.a
Cflags: -idirafter $HP/include/SDL2
EOT
# SDL2_image (PCX: the title and menu screens): the Pinedra runtime's shared library
cat > "$W/pc/SDL2_image.pc" <<EOT
Name: SDL2_image
Description: the Pinedra runtime's SDL2_image
Version: 2.8.2
Requires: sdl2
Libs: -L$R/sdl2/lib -lSDL2_image
Cflags: -I$R/sdl2/include/SDL2
EOT
cp "$PHYS/lib/pkgconfig/physfs.pc" "$W/pc/" 2> /dev/null || true
cd "$W/src"
# -fno-tree-vectorize: the hybrid build's (gcc 14 turns a shift in check_vec into a NEON shift by 0)
ARCH="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -fno-pie -fno-tree-vectorize"
PKG_CONFIG_PATH="$W/pc:$PHYS/lib/pkgconfig" PKG_CONFIG_LIBDIR="$W/pc:$PHYS/lib/pkgconfig" \
scons -j"$(nproc)" builddir=build-pnd host_platform=linux host_endian=little \
    CXX="$X-g++" \
    sdl2=1 opengl=0 mister_hybrid=1 sdlimage=1 sdlmixer=1 adlmidi=runtime use_udp=1 use_tracker=0 ipv6=0 \
    screenshot=none verbosebuild=0 lto=0 debug=0 editor=0 d1x=1 d2x=1 \
    CPPFLAGS="$PND_CFLAGS -I$R/sdl2/include/SDL2 -I$PHYS/include" \
    CXXFLAGS="$ARCH -O2" \
    LINKFLAGS="$ARCH -static-libstdc++ $PND_LDFLAGS -L$PHYS/lib -L$W/mh" \
    LIBS="mh pthread dl rt m" \
    > "$W/out/scons.log" 2>&1 || { grep -E "error|Error|undefined|failed" "$W/out/scons.log" | head -30; tail -15 "$W/out/scons.log"; exit 1; }
for g in d1x-rebirth d2x-rebirth; do
    f=$(find "$W/src/build-pnd" -type f -name "$g" | head -1)
    [ -n "$f" ] && $X-strip -o "$W/out/$g" "$f"
done
$X-readelf -d "$W/out/d1x-rebirth" | grep NEEDED
ls -la "$W/out"
