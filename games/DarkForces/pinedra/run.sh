#!/bin/sh
# Dark Forces on the Pinedra GPU core: The Force Engine (build.sh) with its 8-bit picture on the GPU through SDL's
# renderer, started by Pinedra Collection's daemon through pinedra/cores.d/boomer_shooter_collection.txt. Installed
# as games/dnk/TFE_PND/run.sh; the program is games/dnk/TheForceEngine/theforceengine_pnd. The game's data and the engine's own folders
# (UI_Text, Fonts, Mods...) are the hybrid set's (games/dnk/TheForceEngine, or a USB drive's copy); this build's
# own settings and saved games are under its pinedra/ folder. WindyCityJess, 2026-12-14.
B=/media/fat/games/dnk/TFE_PND
G=/media/fat/games/dnk/TheForceEngine
D=$(for d in /media/usb[0-7]/games/dnk/TheForceEngine "$G"; do [ -d "$d" ] && { echo "$d"; break; }; done)
[ -n "$D" ] || exit 1
mkdir -p "$D/pinedra/config" && cd "$D" || exit 1
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
export HOME="$D/pinedra" XDG_CONFIG_HOME="$D/pinedra/config" XDG_DATA_HOME="$D/pinedra/config"
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh tfe 2> /dev/null
export PND_MODE=${PND_MODE:-640x480}
export PND_CPU_MHZ=${PND_CPU_MHZ:-1000}
# the hybrid library on its Pinedra bridge (the pad, rumble, the OSD): the hybrid core's default buttons by name
export MISTER_HYBRID_JN="R,L,A,B,Y,X,Select,Start"
export MISTER_HYBRID_PND_ANYPAD=1
export MISTER_HYBRID_PND_HIDE=1
# switches for a test: PND_HUD=1, PND_STATS=60, TFE_PND_ARGS
[ -f "$B/env.sh" ] && . "$B/env.sh"
# the program lies in the hybrid set's folder: the engine looks for its support files (UI_Text, Fonts, Mods) beside itself
TFE_DATA_HOME="$D/pinedra/config" exec nice -n ${TFE_PND_NICE:-0} taskset 0x03 "$G/theforceengine_pnd" ${TFE_PND_ARGS:-} "$@" > /tmp/tfe_pinedra.log 2>&1
