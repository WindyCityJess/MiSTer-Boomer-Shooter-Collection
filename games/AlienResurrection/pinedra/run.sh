#!/bin/sh
# Alien Resurrection on the Pinedra GPU core: the hybrid port's program built by build.sh (its frames through the library
# presenter, the library on its Pinedra bridge: the pad's house layout, rumble, L4 / R4 quick save and load as on
# the hybrid core). Started by Pinedra Collection's daemon through pinedra/cores.d/boomer_shooter_collection.txt.
# Installed as games/dnk/AlienRes_PND/run.sh next to the program. The game runs in the hybrid set's folder
# (games/dnk/jfSW_ALIENRES, or a USB drive's copy) with that set's data, settings and saved games.
# WindyCityJess, 2026-12-14.
B=/media/fat/games/dnk/AlienRes_PND
G=/media/fat/games/dnk/jfSW_ALIENRES
D=$(for d in /media/usb[0-7]/games/dnk/jfSW_ALIENRES "$G"; do [ -d "$d" ] && { echo "$d"; break; }; done)
[ -n "$D" ] && [ -x "$B/alienres" ] || exit 1
cd "$D" || exit 1
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
export HOME="$D" XDG_CONFIG_HOME="$D/config" XDG_DATA_HOME="$D/config" ALIENRES_SAVE_DIR="$D/saves"
# the entry's own settings (pinedra/settings/<slug>.cfg, written by the launcher's page for it: res, vsync, lstick,
# rstick, rumble): the slug is the menu entry's name without " (Pinedra)", lower case, other characters as _
PND_SLUG=$(sed -e 's/ (Pinedra)$//' /tmp/CORENAME 2> /dev/null | tr 'A-Z' 'a-z' | sed -e 's/[^a-z0-9][^a-z0-9]*/_/g' -e 's/^_//' -e 's/_$//')
[ -f /media/fat/pinedra/settings.sh ] && PND_DIR=doom . /media/fat/pinedra/settings.sh "${PND_SLUG:-alienres}" 2> /dev/null
export PND_MODE=${PND_MODE:-${pnd_w:-640}x${pnd_h:-480}}
export PND_CPU_MHZ=${PND_CPU_MHZ:-1000}
# no wait for the field at the present unless the launcher's Vertical sync row says so: a frame here takes more
# than one field, and waiting rounds it up to the next (two fields become three)
export PND_VSYNC=${PND_VSYNC:-0}
# the hybrid set's own switches, then the library on its Pinedra bridge
[ -f "$D/alienres_env.sh" ] && . "$D/alienres_env.sh"
export MISTER_HYBRID_SET=jfSW_ALIENRES
export MISTER_HYBRID_JN="R,B,A,L,Y,X,Select,Start"
export MISTER_HYBRID_PND_ANYPAD=1
export MISTER_HYBRID_PND_HIDE=1
export MISTER_HYBRID_PND_STICKS=${MISTER_HYBRID_PND_STICKS:-28:26,31:29}
# The Cheats page of the collection's core file: God mode (pulse 62) flips the game's bit 33 (no damage from enemy
# attacks), Difficulty O[43:41] goes to the game's field 60:58 (the damage enemies do: 50 to 200 %). 2026-12-15
export MISTER_HYBRID_PND_HIDE=${MISTER_HYBRID_PND_HIDE:-1}
export MISTER_HYBRID_BITMAP="${MISTER_HYBRID_BITMAP:-0:0t,15:25,16:26t,107:27,108:28,109:29,5:30,6:31,33:62t,58:41,59:42,60:43}"
# switches for a test: PND_HUD=1, PND_STATS=60, ALIENRES_ARGS
[ -f "$B/env.sh" ] && . "$B/env.sh"
exec nice -n ${ALIENRES_PND_NICE:-0} taskset 0x03 "$B/alienres" --disc "$D" ${ALIENRES_ARGS:-} "$@" > /tmp/alienres_pinedra.log 2>&1
