#!/bin/sh
# Terminator: SkyNET and Future Shock on the Pinedra GPU core: xnengine (build.sh), its frames through the Pinedra
# runtime's SDL2, the hybrid library on its Pinedra bridge (the pad, rumble, sound and music, the OSD). Started by
# Pinedra Collection's daemon through pinedra/cores.d/boomer_shooter_collection.txt and a one-line script per game.
# Installed as games/dnk/XnGine_PND/run.sh next to the program (xnengine).   run.sh <skynet|fshock> [arguments]
# A game runs in its hybrid set's folder (games/dnk/jfSW_SKYNET, jfSW_FSHOCK, or a USB drive's copy) with that
# set's saved games: the same game code. WindyCityJess, 2026-12-14.
KEY=${1:-skynet}; shift
B=/media/fat/games/dnk/XnGine_PND
case "$KEY" in
skynet) SET=jfSW_SKYNET ;;
fshock) SET=jfSW_FSHOCK; set -- -fs "$@" ;;
*) exit 1 ;;
esac
D=$(for d in /media/usb[0-7]/games/dnk/$SET /media/fat/games/dnk/$SET; do [ -d "$d" ] && { echo "$d"; break; }; done)
[ -n "$D" ] && [ -x "$B/xnengine" ] || exit 1
cd "$D" || exit 1
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
export HOME="$D" XDG_CONFIG_HOME="$D/config" XDG_DATA_HOME="$D/config"
[ -f /media/fat/pinedra/settings.sh ] && PND_DIR=doom . /media/fat/pinedra/settings.sh xnengine 2> /dev/null
export PND_MODE=${PND_MODE:-640x480}
export PND_CPU_MHZ=${PND_CPU_MHZ:-1000}
[ -f "$D/eduke32_env.sh" ] && . "$D/eduke32_env.sh"
export MISTER_HYBRID_SET="$SET"
export MISTER_HYBRID_JN="R,B,A,L,Y,X,Select,Start"
export MISTER_HYBRID_PND_ANYPAD=1
export MISTER_HYBRID_PND_HIDE=1
# the game's frame: 320 x 200 over the whole screen
export MISTER_HYBRID_PND_FRAME=320x200
# switches for a test: PND_HUD=1, PND_STATS=60, XN_PND_ARGS (-map N)
[ -f "$B/env.sh" ] && . "$B/env.sh"
exec nice -n ${XN_PND_NICE:-0} taskset 0x03 "$B/xnengine" ${XN_PND_ARGS:-} "$@" "$D/GAMEDATA" > /tmp/xn_pinedra.log 2>&1
