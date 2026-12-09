#!/bin/sh
# build.sh without the toolchain container (WindyCityJess, written with AI assistance, 2026-12-08): the same
# configure and flags, run natively in WSL. The ARM compiler is the collection's crosstool-NG GCC 14 with
# glibc 2.27 (~/ionfury/bin), not the container's Debian GCC 10; the result needs glibc 2.29 at most (objdump -T).
# usage: tools/wsl_build.sh [mister|host] [engine]    (engine: skip the games' libraries)
#   PGO=generate|use as build.sh (build/pgo); CALLGRIND=1 on host: -g kept, no strip
set -e
cd "$(dirname "$0")/.."
TARGET=${1:-mister}
ONLY=${2:-}
ROOT=$PWD
PREFIX=$ROOT/build/sdl/$TARGET/prefix
OUT=build/$TARGET
export PATH=$HOME/ionfury/bin:$PATH

[ -f "$PREFIX/lib/libSDL2.a" ] || sh hybrid/sdl2/build.sh "$TARGET" build/sdl

if [ "$TARGET" = mister ]; then
    FLAGS="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -fno-pie -marm"
    LINK="-no-pie -static-libstdc++ -static-libgcc"
    X=arm-linux-gnueabihf
    TOOLS="CC=$X-gcc CXX=$X-g++ AR=$X-ar LD=$X-ld OBJCOPY=$X-objcopy STRIP=$X-strip"
    BITS=
    CMAKE_LINK="-static-libstdc++ -static-libgcc"
    if [ -z "$PGO" ] && [ -d build/pgo ]; then PGO=use; fi
    PGOFLAGS=
    case "$PGO" in
    generate)
        PGOFLAGS="-fprofile-generate=/tmp/xash3d-pgo -fprofile-update=atomic"
        LINK="$LINK $PGOFLAGS" ;;
    use)
        PGOFLAGS="-fprofile-use=$ROOT/build/pgo -fprofile-partial-training -fprofile-correction -Wno-missing-profile -Wno-coverage-mismatch" ;;
    esac
    FLAGS="$FLAGS $PGOFLAGS"
    CMAKE_CROSS="-DCMAKE_TOOLCHAIN_FILE=$ROOT/hybrid/toolchain/mister.cmake -DCMAKE_C_FLAGS=-marm -DCMAKE_CXX_FLAGS=-marm"
else
    FLAGS="-fno-pie"
    [ -n "$CALLGRIND" ] && FLAGS="$FLAGS -g"
    LINK="-no-pie"
    TOOLS=
    BITS="-8"
    CMAKE_CROSS="-D64BIT=ON"
    CMAKE_LINK=
fi

rm -f "$OUT/engine/engine/xash"
(
  cd xash3d &&
  env $TOOLS CFLAGS="$FLAGS" CXXFLAGS="$FLAGS" LINKFLAGS="$LINK" \
      PKG_CONFIG_PATH=$PREFIX/lib/pkgconfig PKG_CONFIG_LIBDIR=$PREFIX/lib/pkgconfig \
    ./waf configure -o ../$OUT/engine -T ${WAF_TYPE:-release} $BITS --mister-hybrid \
      --enable-soft --disable-gl --enable-stbtt --sdl-use-pkgconfig --disable-werror \
      --static-linking=filesystem_stdio,ref_soft,menu > ../$OUT-configure.log 2>&1 &&
  ./waf build > ../$OUT-waf.log 2>&1
) || { tail -30 "$OUT-configure.log" "$OUT-waf.log"; exit 1; }
cp "$OUT/engine/engine/xash" "$OUT/xash3d"
ls -la "$OUT/xash3d"
[ "$ONLY" = engine ] && exit 0

mkdir -p build/hlsdk-src
for g in valve:master:hl bshift:bshift:hl gearbox:opfor:opfor; do
    DIR=${g%%:*}
    SERVER=${g##*:}
    BRANCH=${g#*:}
    BRANCH=${BRANCH%:*}
    SRC=hlsdk
    if [ "$BRANCH" != master ]; then
        SRC=build/hlsdk-src/$BRANCH
        if [ ! -d "$SRC" ]; then
            git -C hlsdk worktree add -q --detach "../$SRC" "origin/$BRANCH"
            git -C "$SRC" submodule update -q --init --reference "$ROOT/hlsdk/freevgui"
        fi
    fi
    ( cmake -S $SRC -B $OUT/hlsdk/$DIR -DCMAKE_BUILD_TYPE=Release $CMAKE_CROSS \
        -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_SHARED_LINKER_FLAGS="$CMAKE_LINK" \
        -DSERVER_LIBRARY_NAME=$SERVER -DCMAKE_INSTALL_PREFIX=$ROOT/$OUT/games > $OUT-hlsdk-$DIR.log 2>&1 &&
      cmake --build $OUT/hlsdk/$DIR -j$(nproc) >> $OUT-hlsdk-$DIR.log 2>&1 &&
      cmake --install $OUT/hlsdk/$DIR >> $OUT-hlsdk-$DIR.log 2>&1 ) || { tail -30 "$OUT-hlsdk-$DIR.log"; exit 1; }
done
for f in "$OUT"/games/bshift/dlls/hl_*.so; do
    cp "$f" "$OUT/games/bshift/dlls/bshift_${f##*/hl_}"
done
ls -la "$OUT"/games/*/*/*.so
