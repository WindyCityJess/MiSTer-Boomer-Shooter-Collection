#!/bin/bash
# Build Turok: Dinosaur Hunter (turok-port) for the MiSTer's ARM without Docker: the WSL cross toolchain
# (~/ionfury/bin, crosstool-NG gcc 14, glibc as the MiSTer's) and the hybrid SDL2 prefix built by
# EDuke32_MiSTer (build/sdl/mister/prefix: libSDL2.a carries the MH_ library, SDL_mistervideo/audio).
# MiSTer port, 2026-11-29.
#
# usage: tools/build_mister.sh <turok-port tree> [out dir]      -> <out>/turok (+ turok.sym, mh_message)
#        tools/build_mister.sh <turok-port tree> <out> host     -> <out>/softtest: the rasterizer on the PC
# env:   PREFIX  the hybrid SDL prefix (default ~/ionfury/EDuke32_MiSTer/build/sdl/mister/prefix)
#        CROSS   the toolchain triplet (default arm-linux-gnueabihf)
#        OPT     optimisation (default -O2)
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC=${1:?usage: build_mister.sh <turok-port tree> [out dir] [host]}
OUT=${2:-$HOME/ionfury/third/turok-build}
MODE=${3:-mister}
PREFIX=${PREFIX:-$HOME/ionfury/EDuke32_MiSTer/build/sdl/mister/prefix}
CROSS=${CROSS:-arm-linux-gnueabihf}
OPT=${OPT:--O2}
export PATH=$HOME/ionfury/bin:$PATH
[ -d "$SRC/src/PR/tengine" ] || { echo "$SRC is not the turok-port tree" >&2; exit 1; }

python3 "$HERE/../mister/patch_turok_mister.py" "$SRC"
python3 "$HERE/../mister/patch_turok_rumble.py" "$SRC"   # gamepad rumble (2026-12-02)
python3 "$HERE/../mister/patch_turok_cheats.py" "$SRC"   # the OSD Cheats page (2026-12-04)
python3 "$HERE/../mister/patch_turok_centerview.py" "$SRC"   # R3 centers the view (g_look_center; 2026-12-14)
python3 "$HERE/../mister/patch_turok_logos.py" "$SRC"   # legal screen and company logos skipped, bow intro kept (QOL.txt, 2026-12-16)
# L4 / R4 quick save and load (8BitDo back paddles; tools/patch_paddle_quicksave.py, 2026-12-08). Last: it edits
# port/fast3d/gfx_mister.cpp, which patch_turok_mister.py copies in fresh at every build, so it never stacks up
python3 "$HERE/../../../tools/patch_paddle_quicksave.py" turok "$SRC" || exit 1

OBJ=$OUT/obj
rm -rf "$OBJ"; mkdir -p "$OBJ"
cd "$SRC"

WARN="-w -fcommon -fno-builtin -fno-strict-aliasing -fno-stack-protector -fno-pie -fwrapv \
      -Wno-implicit-function-declaration -Wno-int-conversion -Wno-incompatible-pointer-types -Wno-implicit-int -Wno-return-mismatch"
GAME_D="-DPLATFORM_PORT=1 -DTUROK_MISTER=1 -D_LANGUAGE_C=1 -D_MIPS_SZLONG=32 -DF3DEX_GBI -DN_MICRO -D_FINALROM -DNDEBUG -DSHIP_IT"   # TUROK_MISTER: the MiSTer build (no quit item in the pause menu, 2026-12-02)
GAME_I="-Isrc/PR/tengine -Ilib/ultralib/include -Ilib/ultralib/include/PR -Iport/include"
PORT_I="-Ilib/ultralib/include -Ilib/ultralib/include/PRinternal -Iport/include"
GU_I="$PORT_I -Ilib/ultralib/include/PR"
F3D_I="-Ilib/ultralib/include -Iport/fast3d -Iport/fast3d/shaders -Iport/include"
SDL_I="-I$PREFIX/include/SDL2 -D_REENTRANT"
GFX_DEF="-DGFX_USE_MISTER"

if [ "$MODE" = host ]; then
    # the rasterizer alone, natively: mister/softtest.cpp draws known triangles and writes a PPM
    g++ -std=gnu++20 -O2 -g $GFX_DEF -DPLATFORM_PORT=1 -D_LANGUAGE_C=1 -DF3DEX_GBI -DN_MICRO -DNDEBUG $F3D_I -w \
        "$HERE/../mister/softtest.cpp" port/fast3d/gfx_soft.cpp port/fast3d/gfx_cc.cpp -lm -o "$OUT/softtest"
    echo "built $OUT/softtest"
    exit 0
fi

ARM="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard"
CC="$CROSS-gcc $ARM $OPT -g"
CXX="$CROSS-g++ $ARM $OPT -g"

n=0
for f in src/PR/tengine/*.c; do
    b=$(basename "$f" .c); [ "$b" = coll ] && continue
    $CC -std=gnu11 $GAME_D $GAME_I -include port/include/turok_port.h $WARN -c "$f" -o "$OBJ/$b.o"; n=$((n+1))
done
echo "[build] game TUs: $n"
# the N64 audio library (libaudio: the synthesizer, the sound and sequence players). The game's own copy,
# turoksnd/abi from its source archive, is user-supplied and never committed: at port/src/turoksnd (Jess's
# location) or turoksnd (upstream's). Without it the stub links and the game is silent.
TSND=""
for d in port/src/turoksnd turoksnd; do [ -f "$d/abi/synthesizer.c" ] && { TSND=$d; break; }; done
for f in port/src/*.c; do
    b=$(basename "$f" .c)
    case $b in *3ds*) continue;; esac
    [ "$b" = audio_lib_stub ] && [ -n "$TSND" ] && continue
    $CC -std=gnu11 -DPLATFORM_PORT=1 -D_LANGUAGE_C=1 -DF3DEX_GBI -DNDEBUG $GFX_DEF $SDL_I $PORT_I -Iport/fast3d -Iport/fast3d/shaders $WARN -c "$f" -o "$OBJ/port_$b.o"
done
if [ -n "$TSND" ]; then
    # as upstream's tools/build_port.sh: the game's libaudio.h first (one ABI for game and library), buildss for em.h
    TSND_I="-I$TSND/abi -Ilib/ultralib/include/PR -Ilib/ultralib/include -I$TSND/abi/buildss"
    nta=0
    for f in "$TSND"/abi/*.c; do
        b=$(basename "$f" .c)
        $CC -std=gnu11 -DPLATFORM_PORT=1 -D_LANGUAGE_C=1 -D_MIPS_SZLONG=32 -DF3DEX_GBI -DNDEBUG $TSND_I $WARN -c "$f" -o "$OBJ/tsnd_$b.o"; nta=$((nta+1))
    done
    echo "[build] libaudio TUs: $nta ($TSND)"
else
    echo "[build] no turoksnd/abi: audio_lib_stub.c linked, the game is silent"
fi
for f in mtxutil ortho perspective lookat lookatref; do
    $CC -DPLATFORM_PORT=1 -D_LANGUAGE_C=1 -DF3DEX_GBI -DNDEBUG $GU_I $WARN -c lib/ultralib/src/gu/$f.c -o "$OBJ/gu_$f.o"
done
F3D_D="-DPLATFORM_PORT=1 $GFX_DEF -D_LANGUAGE_C=1 -DF3DEX_GBI -DN_MICRO -DNDEBUG"
for f in gfx_pc gfx_cc gfx_soft gfx_mister; do
    $CXX -std=gnu++20 $F3D_D $F3D_I $SDL_I -w -fno-pie -c port/fast3d/$f.cpp -o "$OBJ/f3d_$f.o"
done
echo "[build] linking"
$CXX -no-pie -static-libstdc++ -static-libgcc -rdynamic "$OBJ"/*.o "$PREFIX/lib/libSDL2.a" -lpthread -lm -ldl -lrt -o "$OUT/turok.sym"
$CROSS-strip -o "$OUT/turok" "$OUT/turok.sym"
# the launch script's messages on the core's picture (hybrid/tools/mh_message.c)
HYB="$HERE/../hybrid"
if [ -f "$HYB/tools/mh_message.c" ]; then
    $CROSS-gcc $ARM -O2 -static -I"$HYB/hps" -o "$OUT/mh_message" "$HYB/tools/mh_message.c" "$HYB"/hps/*.c -lpthread -lm 2>/dev/null \
        && echo "[build] mh_message" || echo "[build] mh_message: not built (hps sources?)"
fi
ls -la "$OUT/turok" "$OUT/turok.sym"
md5sum "$OUT/turok"
