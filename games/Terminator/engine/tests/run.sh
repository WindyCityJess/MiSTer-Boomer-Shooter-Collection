#!/bin/bash
# The mission tests on the PC (WSL): SkyNET's and Future Shock's first missions played through their real chains
# (pads, switches, doors, gates) to the mission's end. usage: tests/run.sh <SkyNET GAMEDATA> <Future Shock GAMEDATA>
set -e
cd "$(dirname "$0")/.."
SRC="data.c render.c world.c game.c hud.c weapons.c actors.c sound.c tables.c enemies_tab.c rules.c vehicles.c front.c"
OUT=${OUT:-$HOME/xnbin}
gcc -O1 -g -I. -o "$OUT/skynet_m1" tests/skynet_m1.c $SRC -lm -lpthread
gcc -O1 -g -I. -o "$OUT/fshock_m1" tests/fshock_m1.c $SRC -lm -lpthread
"$OUT/skynet_m1" "$1" 2>/dev/null
"$OUT/fshock_m1" "$2" 2>/dev/null
