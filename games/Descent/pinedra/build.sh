#!/bin/bash
# Descent and Descent II (DXX-Rebirth) for the Pinedra GPU core: the upstream engine with its fixed-function OpenGL
# renderer against the Pinedra runtime's SDL2 and libGL, PhysicsFS built statically.
# WindyCityJess, 2026-12-14; written with the assistance of AI.
# usage: build.sh     -> ~/dxx-pinedra/out/d1x-rebirth, d2x-rebirth (stripped)
# Sources (cloned once into ~/dxx-pinedra): github.com/dxx-rebirth/dxx-rebirth, github.com/icculus/physfs 3.2.0.
# Needs scons (pip install --user scons).
set -e
W=$HOME/dxx-pinedra
R=${PINEDRA_RUNTIME:-$HOME/pinedra/runtime/pinedra-runtime-dev-0.5.74/runtime}
GLINC=$HOME/pinedra/glinc
TC=$HOME/ionfury/ECWolf_MiSTer/hybrid/toolchain/mister.cmake
export PATH=$HOME/ionfury/bin:$HOME/.local/bin:$PATH
X=arm-linux-gnueabihf
mkdir -p "$W/out" "$W/prefix" "$W/pc"
[ -d "$W/dxx-rebirth" ] || git clone -q --depth 1 https://github.com/dxx-rebirth/dxx-rebirth.git "$W/dxx-rebirth"
[ -d "$W/physfs" ] || git clone -q --depth 1 --branch release-3.2.0 https://github.com/icculus/physfs.git "$W/physfs"
if [ ! -f "$W/prefix/lib/libphysfs.a" ]; then
    cmake -S "$W/physfs" -B "$W/physfs-build" -DCMAKE_TOOLCHAIN_FILE="$TC" -DCMAKE_BUILD_TYPE=Release \
        -DPHYSFS_BUILD_SHARED=OFF -DPHYSFS_BUILD_TEST=OFF -DPHYSFS_BUILD_DOCS=OFF -DCMAKE_INSTALL_PREFIX="$W/prefix" \
        -DCMAKE_C_FLAGS="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard" > "$W/out/physfs.log" 2>&1
    cmake --build "$W/physfs-build" -j"$(nproc)" >> "$W/out/physfs.log" 2>&1
    cmake --install "$W/physfs-build" >> "$W/out/physfs.log" 2>&1
fi
# pkg-config files with the real places (the runtime's sdl2.pc names its build folder)
sed -e "s#^prefix=.*#prefix=$R/sdl2#" -e 's# -Wl,-rpath,${libdir} -Wl,--enable-new-dtags##' "$R/sdl2/lib/pkgconfig/sdl2.pc" > "$W/pc/sdl2.pc"
# the runtime has libGLU.so but no GL/glu.h: the three functions the game uses
mkdir -p "$W/inc/GL"
cat > "$W/inc/GL/glu.h" << "GLU"
#pragma once
#include <GL/gl.h>
#ifdef __cplusplus
extern "C" {
#endif
void gluPerspective(GLdouble fovy, GLdouble aspect, GLdouble zNear, GLdouble zFar);
GLint gluBuild2DMipmaps(GLenum target, GLint internalFormat, GLsizei width, GLsizei height, GLenum format, GLenum type, const void *data);
void gluLookAt(GLdouble, GLdouble, GLdouble, GLdouble, GLdouble, GLdouble, GLdouble, GLdouble, GLdouble);
#ifdef __cplusplus
}
#endif
GLU
cd "$W/dxx-rebirth"
ARCH="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard"
PKG_CONFIG_PATH="$W/pc:$W/prefix/lib/pkgconfig" PKG_CONFIG_LIBDIR="$W/pc:$W/prefix/lib/pkgconfig" \
scons -j"$(nproc)" builddir=build-pnd host_platform=linux host_endian=little \
    CXX="$X-g++" \
    opengl=1 opengles=0 sdl2=1 sdlmixer=0 use_udp=1 use_tracker=0 screenshot=none verbosebuild=0 lto=0 debug=0 \
    editor=0 d1x=1 d2x=1 \
    CPPFLAGS="-idirafter $GLINC -idirafter $W/inc -I$W/prefix/include" \
    CXXFLAGS="$ARCH -O2 -fno-pie" \
    LINKFLAGS="$ARCH -no-pie -static-libstdc++ -shared-libgcc -Wl,--allow-shlib-undefined -L$W/prefix/lib -L$R/lib -Wl,-rpath-link,$R/sdl2/lib" \
    > "$W/out/scons.log" 2>&1 || { grep -E "error|Error|undefined|failed" "$W/out/scons.log" | head -30; tail -15 "$W/out/scons.log"; exit 1; }
for g in d1x-rebirth d2x-rebirth; do
    f=$(find "$W/dxx-rebirth/build-pnd" -type f -name "$g" | head -1)
    [ -n "$f" ] && $X-strip -o "$W/out/$g" "$f"
done
ls -la "$W/out"
