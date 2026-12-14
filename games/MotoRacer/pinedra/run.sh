#!/bin/sh
# Moto Racer on the Pinedra GPU core: OpenMotoRacer (build.sh: the hybrid build's sources on the hybrid SDL shim
# and the library's Pinedra bridge). Started by Pinedra Collection's daemon through
# pinedra/cores.d/boomer_shooter_collection.txt. Installed as games/dnk/OpenMotoRacer_PND/run.sh next to the
# program (OpenMotoRacer). The game runs in the hybrid set's folder (games/dnk/OpenMotoRacer, or a USB drive's
# copy) with that set's settings and saved games: the same game code. WindyCityJess, 2026-12-14.
B=/media/fat/games/dnk/OpenMotoRacer_PND
SET=OpenMotoRacer
D=$(for d in /media/usb[0-7]/games/dnk/$SET /media/fat/games/dnk/$SET; do [ -d "$d" ] && { echo "$d"; break; }; done)
[ -n "$D" ] && [ -x "$B/OpenMotoRacer" ] || exit 1
cd "$D" || exit 1
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
export HOME="$D" XDG_CONFIG_HOME="$D/config" XDG_DATA_HOME="$D/config"
[ -f /media/fat/pinedra/settings.sh ] && PND_DIR=doom . /media/fat/pinedra/settings.sh openmotoracer 2> /dev/null
export PND_MODE=${PND_MODE:-640x480}
export PND_CPU_MHZ=${PND_CPU_MHZ:-1000}
# the library on its Pinedra bridge: the hybrid core's buttons by name, any pad, the OSD's pages
export MISTER_HYBRID_JN="A,B,X,Y,L,R,Select,Start"
export MISTER_HYBRID_PND_ANYPAD=1
export MISTER_HYBRID_PND_HIDE=1
# switches for a test: PND_HUD=1, PND_STATS=60, OMR_PND_ARGS
[ -f "$B/env.sh" ] && . "$B/env.sh"
exec nice -n ${OMR_PND_NICE:-0} taskset 0x03 "$B/OpenMotoRacer" -home saves ${OMR_PND_ARGS:-} "$@" > /tmp/omr_pinedra.log 2>&1
