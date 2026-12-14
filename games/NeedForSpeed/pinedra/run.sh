#!/bin/sh
# The Need for Speed SE on the Pinedra GPU core: ReNFS (build.sh: the hybrid build's sources on the hybrid SDL shim
# and the library's Pinedra bridge). Started by Pinedra Collection's daemon through
# pinedra/cores.d/boomer_shooter_collection.txt. Installed as games/dnk/ReNFS_PND/run.sh next to the
# program (ReNFS). The game runs in the hybrid set's folder (games/dnk/ReNFS, or a USB drive's
# copy) with that set's settings and saved games: the same game code. WindyCityJess, 2026-12-14.
B=/media/fat/games/dnk/ReNFS_PND
SET=ReNFS
D=$(for d in /media/usb[0-7]/games/dnk/$SET /media/fat/games/dnk/$SET; do [ -d "$d" ] && { echo "$d"; break; }; done)
[ -n "$D" ] && [ -x "$B/ReNFS" ] || exit 1
cd "$D" || exit 1
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
export HOME="$D" XDG_CONFIG_HOME="$D/config" XDG_DATA_HOME="$D/config"
[ -f /media/fat/pinedra/settings.sh ] && PND_DIR=doom . /media/fat/pinedra/settings.sh renfs 2> /dev/null
export PND_MODE=${PND_MODE:-640x480}
export PND_CPU_MHZ=${PND_CPU_MHZ:-1000}
# the library on its Pinedra bridge: the hybrid core's buttons by name, any pad, the OSD's pages
export MISTER_HYBRID_JN="A,B,R,L,X,Y,Select,Start"
export MISTER_HYBRID_PND_ANYPAD=1
export MISTER_HYBRID_PND_HIDE=1
# switches for a test: PND_HUD=1, PND_STATS=60, RENFS_PND_ARGS
[ -f "$B/env.sh" ] && . "$B/env.sh"
exec nice -n ${RENFS_PND_NICE:-0} taskset 0x03 "$B/ReNFS" -home saves ${RENFS_PND_ARGS:-} "$@" > /tmp/renfs_pinedra.log 2>&1
