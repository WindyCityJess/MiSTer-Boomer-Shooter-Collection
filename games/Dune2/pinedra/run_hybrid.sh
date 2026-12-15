#!/bin/sh
# Dune II on the Pinedra GPU core, the hybrid build (the installed one, see build.sh): OpenDUNE
# (OPENDUNE_PND_HYBRID=1 build.sh: the hybrid build's tree on the hybrid SDL shim and the
# library's Pinedra bridge: the pad as the mouse as on the hybrid core, the OSD's cheats). Started by Pinedra
# Collection's daemon through pinedra/cores.d/boomer_shooter_collection.txt. Installed as
# games/dnk/OpenDUNE_PND/run.sh next to the program (opendune). The game runs in the hybrid set's folder
# (games/dnk/ECWolf_DUNE2, or a USB drive's copy) with that set's opendune.ini and saved games: the same game code.
# WindyCityJess, 2026-12-14.
B=/media/fat/games/dnk/OpenDUNE_PND
G=/media/fat/games/dnk/ECWolf_DUNE2
D=$(for d in /media/usb[0-7]/games/dnk/ECWolf_DUNE2 "$G"; do [ -d "$d" ] && { echo "$d"; break; }; done)
[ -n "$D" ] || exit 1
cd "$D" || exit 1
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
export HOME="$D" XDG_CONFIG_HOME="$D/config" XDG_DATA_HOME="$D/config"
# the entry's own settings (pinedra/settings/<slug>.cfg, written by the launcher's page for it: res, vsync, lstick,
# rstick, rumble): the slug is the menu entry's name without " (Pinedra)", lower case, other characters as _
PND_SLUG=$(sed -e 's/ (Pinedra)$//' /tmp/CORENAME 2> /dev/null | tr 'A-Z' 'a-z' | sed -e 's/[^a-z0-9][^a-z0-9]*/_/g' -e 's/^_//' -e 's/_$//')
[ -f /media/fat/pinedra/settings.sh ] && PND_DIR=doom . /media/fat/pinedra/settings.sh "${PND_SLUG:-opendune}" 2> /dev/null
export PND_MODE=${PND_MODE:-${pnd_w:-640}x${pnd_h:-480}}
export PND_CPU_MHZ=${PND_CPU_MHZ:-1000}
[ -f "$D/eduke32_env.sh" ] && . "$D/eduke32_env.sh"
export MISTER_HYBRID_SET=ECWolf_DUNE2
export MISTER_HYBRID_JN="R,B,A,Y,X,L,Select,Start"
export MISTER_HYBRID_PND_ANYPAD=1
export MISTER_HYBRID_PND_HIDE=1
# switches for a test: PND_HUD=1, PND_STATS=60, OPENDUNE_PND_ARGS
[ -f "$B/env.sh" ] && . "$B/env.sh"
exec nice -n ${OPENDUNE_PND_NICE:-0} taskset 0x03 "$B/opendune" ${OPENDUNE_PND_ARGS:-} "$@" > /tmp/opendune_pinedra.log 2>&1
