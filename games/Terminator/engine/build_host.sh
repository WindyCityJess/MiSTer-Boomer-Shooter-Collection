#!/bin/bash
# xnengine on the PC (WSL): xnhost (headless: -shot, -bench) and, when SDL2 is found, xnhost-sdl (a window).
set -e
cd "$(dirname "$0")"
OUT=${OUT:-$HOME/xnbin}
mkdir -p "$OUT"
SRC="data.c render.c world.c game.c hud.c weapons.c actors.c sound.c tables.c enemies_tab.c rules.c vehicles.c front.c main_host.c"
gcc -O2 -g -Wall -Wno-misleading-indentation -o "$OUT/xnhost" $SRC -lm -lpthread
echo "built $OUT/xnhost"
if pkg-config --exists sdl2 2>/dev/null; then
  gcc -O2 -g -Wall -Wno-misleading-indentation -DXN_SDL $(pkg-config --cflags sdl2) -o "$OUT/xnhost-sdl" $SRC $(pkg-config --libs sdl2) -lm
  echo "built $OUT/xnhost-sdl"
fi
