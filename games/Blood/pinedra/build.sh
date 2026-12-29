#!/bin/bash
# Ion Fury for the Pinedra GPU core: EDuke32 (FURY=1) with MISTER_PINEDRA=1 (the hybrid build's game,
# Polymost drawing through Pinedra's fixed-function OpenGL 1.x, POLYMOST_GL1), the Pinedra runtime's
# SDL2 and libGL, the hybrid library (shared/Hybrid_MiSTer, HEAD) on its Pinedra bridge.
# usage: build.sh [arm|host] [release|debug]
#   arm   -> ~/fury-pinedra/out/arm/fury (stripped) + fury.debug
#   host  -> ~/fury-pinedra/out/host/fury (this PC, Mesa; for testing the GL1 path)
# GAME=duke builds the Duke Nukem 3D game (eduke32, for the EDuke32 sets: NAM, WWII GI, the mods...) the same
#   way -> ~/fury-pinedra/out/<target>-duke/eduke32 (2026-12-13)
set -e
TARGET=${1:-arm}
KIND=${2:-release}
W=$HOME/nblood-pinedra
REPO=${REPO:-$(cd "$(dirname "$0")/../../.." && pwd)}   # the collection repository (this file's)
R=${PINEDRA_RUNTIME:-$HOME/pinedra/runtime/pinedra-runtime-dev-0.5.74/runtime}
GLINC=$HOME/pinedra/glinc
export PATH=$HOME/ionfury/bin:$PATH
OUT=$W/out/$TARGET
[ "$KIND" = pgo ] && OUT=$W/out/$TARGET-pgo
GAME=${GAME:-fury}
case $GAME in rr) BIN=rednukem; TGT=rr ;; exhumed) BIN=pcexhumed; TGT=exhumed ;; sw) BIN=voidsw; TGT=sw ;; tekwar) BIN=etekwar; TGT=tekwar ;; witchaven) BIN=ewitchaven; TGT=witchaven ;; *) BIN=nblood; TGT=blood ;; esac; GAMEOPT=; OUT=$OUT-$TGT
mkdir -p "$OUT"

# the hybrid library at HEAD (other sessions' uncommitted work stays out)
rm -rf "$W/hybrid.new" && mkdir -p "$W/hybrid.new"
(cd "$REPO" && git archive HEAD shared/Hybrid_MiSTer/hps shared/Hybrid_MiSTer/pinedra shared/Hybrid_MiSTer/tools) |
    tar -x -C "$W/hybrid.new" --strip-components=2
mkdir -p "$W/hybrid" && rsync -r --checksum --delete "$W/hybrid.new/" "$W/hybrid/" && rm -rf "$W/hybrid.new"

if [ "$TARGET" = arm ]; then
    CC=arm-linux-gnueabihf-gcc; AR=arm-linux-gnueabihf-ar
    ARCHF="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -fno-pie"
    SDLCONFIG=$R/sdl2/bin/sdl2-config
    GLLIB=$R/lib/libGL.so.1
    MAKEX=(CROSS=arm-linux-gnueabihf- ARCH=armv7l "OPTOPT=$ARCHF")
    LINKX="-no-pie -shared-libgcc -Wl,--allow-shlib-undefined -L$R/lib -static-libstdc++"
else
    CC=gcc; AR=ar; ARCHF=""
    SDLCONFIG=$W/host-sdl/bin/sdl2-config
    GLLIB=/usr/lib/x86_64-linux-gnu/libGL.so.1
    MAKEX=()
    LINKX=""
fi

# libmh.a: hps/*.c + the GL helper, -DMISTER_PINEDRA
MHOBJ=$OUT/mh && rm -rf "$MHOBJ" && mkdir -p "$MHOBJ"
for f in "$W"/hybrid/hps/*.c "$W"/hybrid/pinedra/mister_pinedra_gl.c; do
    $CC -O2 -g $ARCHF -DMISTER_PINEDRA -idirafter "$GLINC" -I"$W/hybrid/hps" -I"$R/include" -c "$f" -o "$MHOBJ/$(basename "${f%.c}").o"
done
rm -f "$OUT/libmh.a" && $AR rcs "$OUT/libmh.a" "$MHOBJ"/*.o

MAKEOPTS=(MISTER_PINEDRA=1 $GAMEOPT PRETTY_OUTPUT=0 LTO=0 "obj=$OUT/obj" "SDLCONFIG=$SDLCONFIG"
          "MH_LIBS=$OUT/libmh.a $GLLIB" "${MAKEX[@]}")
case $KIND in
    release) MAKEOPTS+=(RELEASE=1 STRIP=) ;;
    debug)   MAKEOPTS+=(RELEASE=0 STRIP=) ;;
    # the hybrid build's profile (~/ionfury/pgo-data: the game code, CON VM and collision; Polymost has none),
    # its .gcda files moved to this build's object paths
    pgo)     MAKEOPTS+=(RELEASE=1 STRIP=)
             PGO=$W/pgo-data; rm -rf "$PGO"; mkdir -p "$PGO$OUT"
             cp -r "$HOME/ionfury/pgo-data$HOME/ionfury/EDuke32_MiSTer/build/fury-pgo/obj" "$PGO$OUT/"
             PGOFLAGS="-fprofile-use=$PGO -fprofile-partial-training -fprofile-correction -Wno-missing-profile -Wno-coverage-mismatch -Wno-error=coverage-mismatch" ;;
esac
[ -n "$LINKX" ] && MAKEOPTS+=("CUSTOMOPT=-idirafter $GLINC -I$W/hybrid/hps $PGOFLAGS" "LINKERFLAGS=$LINKX") || MAKEOPTS+=("CUSTOMOPT=-idirafter $GLINC -I$W/hybrid/hps $PGOFLAGS")
# the hybrid tree's Game Speed and Difficulty lines (the Cheats page; idempotent), which this tree does not get by itself
python3 "$REPO/games/Blood/build-tools/patch_nbloodspeed.py" "$W/nblood" > /dev/null
python3 "$REPO/games/Blood/build-tools/patch_nblooddifficulty.py" "$W/nblood" > /dev/null
cd "$W/nblood"
make -j"$(nproc)" $TGT "${MAKEOPTS[@]}" > "$OUT/build.log" 2>&1 || { grep -E "error|undefined" "$OUT/build.log" | head -40; tail -15 "$OUT/build.log"; exit 1; }
mv -f $BIN "$OUT/$BIN.debug"
if [ "$TARGET" = arm ]; then
    arm-linux-gnueabihf-strip -o "$OUT/$BIN" "$OUT/$BIN.debug"
    arm-linux-gnueabihf-readelf -d "$OUT/$BIN" | grep NEEDED
    echo -n "newest glibc symbol: "; arm-linux-gnueabihf-objdump -T "$OUT/$BIN" | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -1
    if arm-linux-gnueabihf-nm "$OUT/$BIN.debug" | grep -q ' [tT] _Unwind_VRS_Pop$'; then echo "ERROR: static unwinder linked in"; exit 1; fi
else
    cp -f "$OUT/$BIN.debug" "$OUT/$BIN"
fi
ls -la "$OUT/$BIN"; md5sum "$OUT/$BIN"
