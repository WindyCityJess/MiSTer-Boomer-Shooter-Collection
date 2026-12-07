#!/bin/bash
# xnengine for the MiSTer's ARM (WSL cross toolchain ~/ionfury/bin, as Turok's tools/build_mister.sh), linked with
# the hybrid library's sources (Hybrid_MiSTer/hps) directly: no SDL.
#   build_mister.sh [out dir]   -> <out>/xnengine (stripped) and xnengine.sym
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
HYB="$HERE/../../../shared/Hybrid_MiSTer"
OUT=${1:-$HOME/xnbin/mister}
CROSS=${CROSS:-arm-linux-gnueabihf}
export PATH=$HOME/ionfury/bin:$PATH
mkdir -p "$OUT"
ARM="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard"
$CROSS-gcc $ARM -O2 -g -ffast-math -Wall -Wno-misleading-indentation -I"$HYB/hps" -I"$HERE" \
    "$HERE"/data.c "$HERE"/render.c "$HERE"/world.c "$HERE"/game.c "$HERE"/hud.c "$HERE"/weapons.c "$HERE"/actors.c "$HERE"/sound.c "$HERE"/tables.c "$HERE"/enemies_tab.c "$HERE"/rules.c "$HERE"/vehicles.c "$HERE"/front.c "$HERE"/main_mister.c "$HYB"/hps/*.c \
    -static -lpthread -lm -lrt -o "$OUT/xnengine.sym"
$CROSS-strip -o "$OUT/xnengine" "$OUT/xnengine.sym"
ls -la "$OUT/xnengine"
