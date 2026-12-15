#!/bin/sh
# Descent and Descent II on the Pinedra GPU core: DXX-Rebirth (build.sh) with its OpenGL renderer, started by Pinedra
# Collection's daemon through pinedra/cores.d/boomer_shooter_collection.txt and a one-line script per game.
# Installed as games/dnk/DXX_PND/run.sh next to the programs (d1x-rebirth, d2x-rebirth).
#   run.sh <d1|d2> [engine arguments]
# The game's data is the hybrid set's (games/dnk/DXXRebirth, or a USB drive's copy); this build's
# own pilots, settings and saved games are under games/dnk/DXX_PND/home. WindyCityJess, 2026-12-14.
GAME=${1:-d1}; shift
B=/media/fat/games/dnk/DXX_PND
G=/media/fat/games/dnk/DXXRebirth
D=$(for d in /media/usb[0-7]/games/dnk/DXXRebirth "$G"; do [ -d "$d" ] && { echo "$d"; break; }; done)
[ -n "$D" ] || exit 1
# Descent II without its movies: the intro movie ended the program on the SS1 (2026-12-14)
case "$GAME" in d2) PROG=d2x-rebirth; NEED=DESCENT2.HOG; set -- -nomovies "$@" ;; *) PROG=d1x-rebirth; NEED=DESCENT.HOG ;; esac
DATA=$D   # both games' files lie in the set's folder itself
[ -f "$DATA/$NEED" ] || [ -f "$DATA/$(echo $NEED | tr A-Z a-z)" ] || exit 1
mkdir -p "$B/home" && cd "$DATA" || exit 1
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
export HOME="$B/home"
# the entry's own settings (pinedra/settings/<slug>.cfg, written by the launcher's page for it: res, vsync, lstick,
# rstick, rumble): the slug is the menu entry's name without " (Pinedra)", lower case, other characters as _
PND_SLUG=$(sed -e 's/ (Pinedra)$//' /tmp/CORENAME 2> /dev/null | tr 'A-Z' 'a-z' | sed -e 's/[^a-z0-9][^a-z0-9]*/_/g' -e 's/^_//' -e 's/_$//')
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_SLUG:-dxx}" 2> /dev/null
W=${pnd_w:-640}; H=${pnd_h:-480}
export PND_MODE=${PND_MODE:-${W}x$H}
export PND_CPU_MHZ=${PND_CPU_MHZ:-1000}
# switches for a test: PND_HUD=1, PND_STATS=60, DXX_PND_ARGS
[ -f "$B/env.sh" ] && . "$B/env.sh"
exec nice -n ${DXX_PND_NICE:-0} taskset 0x03 "$B/$PROG" -hogdir "$DATA" ${DXX_PND_ARGS:-} "$@" > /tmp/dxx_pinedra.log 2>&1
