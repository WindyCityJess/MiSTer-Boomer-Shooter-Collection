#!/bin/bash
# Build Turok: Dinosaur Hunter for the Pinedra GPU core (fixed-function OpenGL 1.4 on the MiSTer) without
# Docker: the WSL cross toolchain (~/ionfury/bin, gcc 14, the MiSTer's ABI) against the Pinedra runtime's dev
# bundle (its SDL2 2.30.9 with Pinedra's video/input/sound drivers and the libGL.so.1 link stub).
# A SEPARATE build: the port tree is copied first (the hybrid build's tree and binaries stay as they are),
# patched like the hybrid build plus mister/patch_turok_pinedra.py, and built with GFX_USE_PINEDRA.
# Pinedra port, 2026-12-07. See ../PINEDRA.md.
#
# usage: tools/build_pinedra.sh [turok-port tree] [out dir]
#   -> <out>/turok (stripped), turok.sym (with symbols, for addr2line), pkg/ (what goes onto the card)
# env:   RUNTIME  the dev bundle (default ~/pinedra/runtime/pinedra-runtime-dev-0.5.74)
#        GLINC    GL/gl.h, GL/glext.h, KHR/khrplatform.h (default ~/pinedra/glinc)
#        TREE     where the copy of the port tree goes (default ~/ionfury/third/turok-pinedra-src)
#        CROSS    the toolchain triplet (default arm-linux-gnueabihf); OPT (default -O2)
#        PINEDRA_SDK  an unpacked Pinedra SDK release (core/, lib/, standalone/): copied into pkg/
#        PINEDRA_MH=1  also link the hybrid library's Pinedra backend (Hybrid_MiSTer hps/ with -DMISTER_PINEDRA
#                 and pinedra/mister_pinedra_gl.c; HYBRID = that folder, default ../../shared/Hybrid_MiSTer):
#                 the OSD cheat lines, rumble, the FPS counter and messages through MH_*
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC=${1:-$HOME/ionfury/third/turok-port}
OUT=${2:-$HOME/ionfury/third/turok-pinedra-build}
TREE=${TREE:-$HOME/ionfury/third/turok-pinedra-src}
RUNTIME=${RUNTIME:-$HOME/pinedra/runtime/pinedra-runtime-dev-0.5.74}
GLINC=${GLINC:-$HOME/pinedra/glinc}
CROSS=${CROSS:-arm-linux-gnueabihf}
OPT=${OPT:--O2}
HYBRID=${HYBRID:-$HERE/../../../shared/Hybrid_MiSTer}
export PATH=$HOME/ionfury/bin:$PATH
[ -d "$SRC/src/PR/tengine" ] || { echo "$SRC is not the turok-port tree" >&2; exit 1; }
[ -f "$RUNTIME/runtime/lib/libSDL2-2.0.so.0" ] || { echo "no Pinedra runtime dev bundle at $RUNTIME" >&2; exit 1; }
[ -f "$GLINC/GL/gl.h" ] || { echo "no GL headers at $GLINC" >&2; exit 1; }
[ "$(cd "$SRC" && pwd)" != "$(mkdir -p "$TREE" && cd "$TREE" && pwd)" ] || { echo "TREE must not be the source tree" >&2; exit 1; }

echo "[pinedra] copying $SRC -> $TREE"
rsync -a --delete --exclude .git "$SRC/" "$TREE/"
python3 "$HERE/../mister/patch_turok_mister.py" "$TREE" >/dev/null
python3 "$HERE/../mister/patch_turok_rumble.py" "$TREE" >/dev/null
python3 "$HERE/../mister/patch_turok_cheats.py" "$TREE" >/dev/null
python3 "$HERE/../mister/patch_turok_centerview.py" "$TREE" >/dev/null
python3 "$HERE/../mister/patch_turok_pinedra.py" "$TREE"

OBJ=$OUT/obj
rm -rf "$OBJ"; mkdir -p "$OBJ"
cd "$TREE"

WARN="-w -fcommon -fno-builtin -fno-strict-aliasing -fno-stack-protector -fno-pie -fwrapv \
      -Wno-implicit-function-declaration -Wno-int-conversion -Wno-incompatible-pointer-types -Wno-implicit-int -Wno-return-mismatch"
GAME_D="-DPLATFORM_PORT=1 -DTUROK_MISTER=1 -D_LANGUAGE_C=1 -D_MIPS_SZLONG=32 -DF3DEX_GBI -DN_MICRO -D_FINALROM -DNDEBUG -DSHIP_IT"
GAME_I="-Isrc/PR/tengine -Ilib/ultralib/include -Ilib/ultralib/include/PR -Iport/include"
PORT_I="-Ilib/ultralib/include -Ilib/ultralib/include/PRinternal -Iport/include"
GU_I="$PORT_I -Ilib/ultralib/include/PR"
F3D_I="-Ilib/ultralib/include -Iport/fast3d -Iport/fast3d/shaders -Iport/include"
SDL_I="-I$RUNTIME/runtime/sdl2/include/SDL2 -D_REENTRANT"
GL_I="-I$RUNTIME/runtime/include -idirafter $GLINC"
GFX_DEF="-DGFX_USE_PINEDRA"
MH_I=""; MH_D=""
if [ "${PINEDRA_MH:-0}" = 1 ]; then
    [ -f "$HYBRID/hps/mister_pinedra.h" ] || { echo "PINEDRA_MH=1: no $HYBRID/hps/mister_pinedra.h" >&2; exit 1; }
    MH_I="-I$HYBRID/hps"; MH_D="-DTUROK_PINEDRA_MH"
fi

ARM="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard"
CC="$CROSS-gcc $ARM $OPT -g"
CXX="$CROSS-g++ $ARM $OPT -g"

n=0
for f in src/PR/tengine/*.c; do
    b=$(basename "$f" .c); [ "$b" = coll ] && continue
    $CC -std=gnu11 $GAME_D $GAME_I -include port/include/turok_port.h $WARN -c "$f" -o "$OBJ/$b.o"; n=$((n+1))
done
echo "[pinedra] game TUs: $n"
TSND=""
for d in port/src/turoksnd turoksnd; do [ -f "$d/abi/synthesizer.c" ] && { TSND=$d; break; }; done
for f in port/src/*.c; do
    b=$(basename "$f" .c)
    case $b in *3ds*) continue;; esac
    [ "$b" = audio_lib_stub ] && [ -n "$TSND" ] && continue
    $CC -std=gnu11 -DPLATFORM_PORT=1 -D_LANGUAGE_C=1 -DF3DEX_GBI -DNDEBUG $GFX_DEF $SDL_I $PORT_I -Iport/fast3d -Iport/fast3d/shaders $WARN -c "$f" -o "$OBJ/port_$b.o"
done
if [ -n "$TSND" ]; then
    TSND_I="-I$TSND/abi -Ilib/ultralib/include/PR -Ilib/ultralib/include -I$TSND/abi/buildss"
    nta=0
    for f in "$TSND"/abi/*.c; do
        b=$(basename "$f" .c)
        $CC -std=gnu11 -DPLATFORM_PORT=1 -D_LANGUAGE_C=1 -D_MIPS_SZLONG=32 -DF3DEX_GBI -DNDEBUG $TSND_I $WARN -c "$f" -o "$OBJ/tsnd_$b.o"; nta=$((nta+1))
    done
    echo "[pinedra] libaudio TUs: $nta ($TSND)"
else
    echo "[pinedra] no turoksnd/abi: audio_lib_stub.c linked, the game is silent"
fi
for f in mtxutil ortho perspective lookat lookatref; do
    $CC -DPLATFORM_PORT=1 -D_LANGUAGE_C=1 -DF3DEX_GBI -DNDEBUG $GU_I $WARN -c lib/ultralib/src/gu/$f.c -o "$OBJ/gu_$f.o"
done
F3D_D="-DPLATFORM_PORT=1 $GFX_DEF $MH_D -D_LANGUAGE_C=1 -DF3DEX_GBI -DN_MICRO -DNDEBUG"
for f in gfx_pc gfx_cc; do
    $CXX -std=gnu++20 $F3D_D $F3D_I $SDL_I -w -fno-pie -c port/fast3d/$f.cpp -o "$OBJ/f3d_$f.o"
done
# the backend itself with warnings on: it is new code
for f in gfx_pinedra gfx_pinedra_wm; do
    $CXX -std=gnu++20 $F3D_D $F3D_I $SDL_I $GL_I $MH_I -Wall -Wno-unused-function -Wno-misleading-indentation -fno-pie \
        -c port/fast3d/$f.cpp -o "$OBJ/f3d_$f.o"
done
if [ -n "$MH_D" ]; then
    for f in "$HYBRID"/hps/*.c "$HYBRID"/pinedra/mister_pinedra_gl.c; do
        b=$(basename "$f" .c)
        $CC -std=gnu11 -DMISTER_PINEDRA $MH_I $GL_I -w -fno-pie -c "$f" -o "$OBJ/mh_$b.o"
    done
    echo "[pinedra] hybrid library (Pinedra backend) linked"
fi
echo "[pinedra] linking"
mkdir -p "$OUT"
$CXX -no-pie -static-libstdc++ -static-libgcc -rdynamic "$OBJ"/*.o -L"$RUNTIME/runtime/lib" -lSDL2 -lGL \
    -Wl,--allow-shlib-undefined -lpthread -lm -ldl -lrt -o "$OUT/turok.sym"
$CROSS-strip -o "$OUT/turok" "$OUT/turok.sym"

# what goes onto the card (PINEDRA.md "On the MiSTer"): pkg/Turok_PND -> /media/fat/Turok_PND. The Pinedra core and
# the driver + runtime (core/, lib/) come from a Pinedra SDK release (the same release for both); with PINEDRA_SDK
# naming an unpacked release they are copied in, with its launcher.sh and a filled-in setup script.
PKG=$OUT/pkg/Turok_PND
rm -rf "$OUT/pkg"; mkdir -p "$PKG"
cp "$OUT/turok" "$PKG/turok"
cat > "$PKG/run.sh" <<'EOF'
#!/bin/sh
# Turok on the Pinedra GPU core. The driver and runtime from lib/ (a copy of a Pinedra SDK release's lib/, the
# same release as core/*.rbf), or, without lib/, Pinedra Collection's (when its core runs the game: the
# collection's cores.d shortcut). The game data (the ROM) from TUROK_DATA. Pinedra port, 2026-12-07.
cd "$(dirname "$0")" || exit 1
HERE=$PWD
LIB="$HERE/lib"
[ -f "$LIB/libGL.so.1" ] || LIB=/media/fat/pinedra/lib
export LD_LIBRARY_PATH="$LIB"
[ -f "$LIB/segv_report.so" ] && export LD_PRELOAD="$LIB/segv_report.so"
# where the ROM and the saves live: by default the hybrid set's folder, so both builds share them
DATA=${TUROK_DATA:-/media/fat/games/dnk/Turok}
[ -d "$DATA" ] || DATA="$HERE"
[ -n "$TUROK_ROM" ] || for r in "$DATA"/*.z64 "$DATA"/*.n64 "$DATA"/*.v64; do [ -f "$r" ] && { export TUROK_ROM="$r"; break; }; done
# its own settings file (the window and pad rows differ from the hybrid build's), first copied from turok.cfg
export TUROK_CFG=${TUROK_CFG:-$DATA/turok_pnd.cfg}
[ -f "$TUROK_CFG" ] || [ ! -f "$DATA/turok.cfg" ] || cp "$DATA/turok.cfg" "$TUROK_CFG"
# the hybrid library (a PINEDRA_MH build) leaves the sound to the game's own SDL audio
export MISTER_HYBRID_PND_AUDIO=${MISTER_HYBRID_PND_AUDIO:-off}
# Pinedra Collection's Cheats page (the OSD): shown with mask bit 0 (the daemon sets it for its own games only); its
# lines onto the bits turok_osd_cheats() reads: God mode 33 (invincibility), No clipping 34 (fly mode), Infinite
# ammo 36 (each press flips them), Give all 56 (all weapons and keys), Next level 57 (2026-12-13)
export MISTER_HYBRID_PND_HIDE=1
export MISTER_HYBRID_BITMAP="0:0t,15:25,16:26t,107:27,108:28,109:29,5:30,6:31,33:62t,34:61t,36:58t,56:60t,57:57t"
# the ARM at 1000 MHz while the game runs (the driver sets it back at the end): on the SS1 5 minutes of level 1 at
# 59-63 ms a frame against 74-79 at 800, stable; 1200 crashed the game and Main_MiSTer (2026-12-08/09)
export PND_CPU_MHZ=${PND_CPU_MHZ:-1000}
# the entry's own settings (pinedra/settings/<slug>.cfg, the launcher's page for it): crt_240p=1 has the driver draw
# 240 lines for a 15 kHz CRT (PND_240P), vsync; the slug is the menu entry's name, lower case, other characters as _
PND_SLUG=$(sed -e 's/ (Pinedra)$//' /tmp/CORENAME 2> /dev/null | tr 'A-Z' 'a-z' | sed -e 's/[^a-z0-9][^a-z0-9]*/_/g' -e 's/^_//' -e 's/_$//')
[ -z "$PND_SLUG" ] || [ ! -f /media/fat/pinedra/settings.sh ] || . /media/fat/pinedra/settings.sh "$PND_SLUG" 2> /dev/null
# switches for a test (PINEDRA.md): PND_HUD=1, PND_STATS=60, TUROK_PND_STATS=1, TUROK_WARP=0 (level 1)
[ -f "$HERE/env.sh" ] && . "$HERE/env.sh"
cd "$DATA" || exit 1
exec "$HERE/turok" "$@"
EOF
chmod +x "$PKG/run.sh"
echo "Turok PND|run.sh" > "$PKG/launcher.txt"
if [ -n "$PINEDRA_SDK" ]; then
    if [ -f "$PINEDRA_SDK/lib/libGL.so.1" ] && ls "$PINEDRA_SDK"/core/*.rbf >/dev/null 2>&1; then
        mkdir -p "$PKG/core" "$PKG/lib"
        cp "$(ls "$PINEDRA_SDK"/core/*.rbf | head -n 1)" "$PKG/core/Turok_PND.rbf"
        cp -a "$PINEDRA_SDK"/lib/. "$PKG/lib/"
        echo "[pinedra] core and lib/ from $PINEDRA_SDK"
    fi
    if [ -f "$PINEDRA_SDK/standalone/launcher.sh" ] && [ -f "$PINEDRA_SDK/standalone/setup.sh" ]; then
        cp "$PINEDRA_SDK/standalone/launcher.sh" "$PKG/launcher.sh"; chmod +x "$PKG/launcher.sh"
        mkdir -p "$OUT/pkg/Scripts"
        sed -e 's|^PORT_DIR=.*|PORT_DIR=/media/fat/Turok_PND|' \
            -e 's|^CORE=.*|CORE=Turok_PND/core/Turok_PND|' \
            -e 's|^MENU_DIR=.*|MENU_DIR="/media/fat/_Other"|' \
            -e 's/^SHORTCUTS=.*/SHORTCUTS=("Turok (Pinedra)|Turok PND")/' \
            "$PINEDRA_SDK/standalone/setup.sh" > "$OUT/pkg/Scripts/turok_pnd_setup.sh"
        chmod +x "$OUT/pkg/Scripts/turok_pnd_setup.sh"
        echo "[pinedra] launcher.sh and Scripts/turok_pnd_setup.sh from $PINEDRA_SDK"
    fi
fi
ls -la "$OUT/turok" "$OUT/turok.sym"
$CROSS-readelf -d "$OUT/turok" | grep NEEDED
echo "[pinedra] glibc versions needed: $($CROSS-objdump -T "$OUT/turok" | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -1)"
md5sum "$OUT/turok"
