#!/bin/sh
# Screamer and Screamer 2 on the Pinedra GPU core: OpenScreamer (build.sh: ItsDanik's hybrid port as it is, on the
# hybrid SDL shim and the library's Pinedra bridge). Started by Pinedra Collection's daemon through
# pinedra/cores.d/boomer_shooter_collection.txt and a one-line script per game. Installed as
# games/dnk/OpenScreamer_PND/run.sh next to the program (OpenScreamer).   run.sh <S1|S2> [arguments]
# The games run in the hybrid set's folder (games/dnk/OpenScreamer, or a USB drive's copy) with that set's
# settings and saved games: the same game code. WindyCityJess, 2026-12-14.
KEY=${1:-S1}; shift
B=/media/fat/games/dnk/OpenScreamer_PND
SET=OpenScreamer
D=$(for d in /media/usb[0-7]/games/dnk/$SET /media/fat/games/dnk/$SET; do [ -d "$d" ] && { echo "$d"; break; }; done)
[ -n "$D" ] && [ -x "$B/OpenScreamer" ] || exit 1
cd "$D" || exit 1
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
export HOME="$D" XDG_CONFIG_HOME="$D/config" XDG_DATA_HOME="$D/config"
# the entry's own settings (pinedra/settings/<slug>.cfg, written by the launcher's page for it: res, vsync, lstick,
# rstick, rumble): the slug is the menu entry's name without " (Pinedra)", lower case, other characters as _
PND_SLUG=$(sed -e 's/ (Pinedra)$//' /tmp/CORENAME 2> /dev/null | tr 'A-Z' 'a-z' | sed -e 's/[^a-z0-9][^a-z0-9]*/_/g' -e 's/^_//' -e 's/_$//')
[ -f /media/fat/pinedra/settings.sh ] && PND_DIR=doom . /media/fat/pinedra/settings.sh "${PND_SLUG:-openscreamer}" 2> /dev/null
export PND_MODE=${PND_MODE:-${pnd_w:-640}x${pnd_h:-480}}
export PND_CPU_MHZ=${PND_CPU_MHZ:-1000}
# the library on its Pinedra bridge: the game by its id, the hybrid core's buttons by name, any pad, the OSD's pages
export MISTER_HYBRID_GAME="$KEY"
export MISTER_HYBRID_JN="A,B,R,L,Y,X,Select,Start"
export MISTER_HYBRID_PND_ANYPAD=1
export MISTER_HYBRID_PND_HIDE=1
# the core's stick sensitivity fields (the OSD's L. / R. Stick Sensitivity lines, or the launcher's values, go there)
export MISTER_HYBRID_PND_STICKS=${MISTER_HYBRID_PND_STICKS:-37:35}
# switches for a test: PND_HUD=1, PND_STATS=60, SCREAMER_PND_ARGS
[ -f "$B/env.sh" ] && . "$B/env.sh"
exec nice -n ${SCREAMER_PND_NICE:-0} taskset 0x03 "$B/OpenScreamer" -home "$D/saves" ${SCREAMER_PND_ARGS:-} "$@" > /tmp/screamer_pinedra.log 2>&1
