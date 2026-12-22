#!/bin/sh
# Half-Life (Xash3D FWGS) for the Pinedra GPU core: the engine with its OpenGL renderer (ref_gl, fixed-function
# OpenGL 1.x) instead of the hybrid build's software renderer, against the Pinedra runtime's SDL2 and libGL. A plain
# engine build first (no hybrid library: the pad through SDL's game controller). The games' libraries are the
# hybrid build's (games/dnk/Xash3D/*/dlls, cl_dlls). WindyCityJess, 2026-12-13; written with the assistance of AI.
# usage: build.sh          -> ~/xash3d-pinedra/out/xash3d (stripped) + xash3d.debug
# The tree: a copy of ~/xash3d-mister/xash3d (the Xash3D_MiSTer fork's engine), left as it is.
set -e
W=$HOME/xash3d-pinedra
SRC=${SRC:-$HOME/xash3d-mister/xash3d}
R=${PINEDRA_RUNTIME:-$HOME/pinedra/runtime/pinedra-runtime-dev-0.5.74/runtime}
GLINC=$HOME/pinedra/glinc
export PATH=$HOME/ionfury/bin:$PATH
mkdir -p "$W/out"
rsync -a --delete --exclude .git --exclude build "$SRC/" "$W/xash3d/"
# the runtime's sdl2.pc names its build folder as the prefix: a copy with the real one
mkdir -p "$W/pc" && sed -e "s#^prefix=.*#prefix=$R/sdl2#" -e "s# -Wl,-rpath,\${libdir} -Wl,--enable-new-dtags##" "$R/sdl2/lib/pkgconfig/sdl2.pc" > "$W/pc/sdl2.pc"
X=arm-linux-gnueabihf
# the hybrid library on its Pinedra bridge as a shared library beside the engine (libmh_pnd.so): the pad's house
# layout, rumble and the OSD cheats of the hybrid build (--mister-hybrid, patch_pinedra.py takes its screen out)
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../../.." && pwd)
rm -rf "$W/hybrid" && mkdir -p "$W/hybrid" "$W/mh"
(cd "$REPO" && git archive HEAD shared/Hybrid_MiSTer/hps shared/Hybrid_MiSTer/pinedra shared/Hybrid_MiSTer/tools) | tar -x -C "$W/hybrid" --strip-components=2
$X-gcc -O2 -g -shared -fPIC -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -DMISTER_PINEDRA -idirafter "$GLINC" \
    -I"$W/hybrid/hps" -I"$R/include" "$W"/hybrid/hps/*.c "$W/hybrid/pinedra/mister_pinedra_gl.c" \
    -Wl,--allow-shlib-undefined -Wl,-soname,libmh_pnd.so -o "$W/mh/libmh_pnd.so" -lpthread -lrt -lm
python3 "$HERE/patch_pinedra.py" "$W/xash3d"
# speed (patch_perf.py: the world's polygons in batches; PND_WORLD_BATCH=0 draws as before)
python3 "$HERE/patch_perf.py" "$W/xash3d"
FLAGS="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -fno-pie -marm -idirafter $GLINC -DMISTER_PINEDRA -I$W/hybrid/hps"
LINK="-no-pie -static-libstdc++ -shared-libgcc -Wl,--allow-shlib-undefined -L$R/lib -Wl,-rpath-link,$R/sdl2/lib -L$W/mh -Wl,--no-as-needed -lmh_pnd -Wl,--as-needed"
cd "$W/xash3d"
env CC=$X-gcc CXX=$X-g++ AR=$X-ar LD=$X-ld OBJCOPY=$X-objcopy STRIP=$X-strip \
    CFLAGS="$FLAGS" CXXFLAGS="$FLAGS" LINKFLAGS="$LINK" \
    PKG_CONFIG_PATH=$W/pc PKG_CONFIG_LIBDIR=$W/pc PKG_CONFIG_SYSROOT_DIR= \
    ./waf configure -o "$W/build" -T release --mister-hybrid --enable-stbtt --sdl-use-pkgconfig --disable-werror         > "$W/out/configure.log" 2>&1     || { tail -30 "$W/out/configure.log"; exit 1; }
./waf build > "$W/out/build.log" 2>&1 || { grep -E "error|undefined" "$W/out/build.log" | head -30; tail -15 "$W/out/build.log"; exit 1; }
# not a static build (--static-linking makes the engine look for the games' libraries in its own table too, and it
# found none: "can't initialize client", 2026-12-14): the launcher, the engine and its libraries side by side
rm -rf "$W/out/pkg" && mkdir -p "$W/out/pkg"
./waf install --destdir="$W/out/inst" > "$W/out/install.log" 2>&1 || true
for f in $(find "$W/build" -maxdepth 3 \( -name "xash3d" -o -name "xash" -o -name "*.so" \) -type f); do
    $X-strip -o "$W/out/pkg/$(basename "$f")" "$f"
done
$X-strip -o "$W/out/pkg/libmh_pnd.so" "$W/mh/libmh_pnd.so"
rm -f "$W/out/pkg/xash"
ls -la "$W/out/pkg"
