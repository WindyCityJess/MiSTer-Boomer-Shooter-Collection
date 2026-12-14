#!/bin/sh
# Rise of the Triad on the Pinedra GPU core: rottexpr (build.sh) with its own SDL2 picture, which Pinedra's SDL2
# puts on the GPU, started by Pinedra Collection's daemon through pinedra/cores.d/boomer_shooter_collection.txt.
# Installed as games/dnk/ROTT_PND/run.sh next to the program (rott). The game's data is the hybrid set's folder
# (games/dnk/jfSW_ROTT, or a USB drive's copy); this build's own settings are under its pinedra/ folder.
# WindyCityJess, 2026-12-14.
B=/media/fat/games/dnk/ROTT_PND
G=/media/fat/games/dnk/jfSW_ROTT
D=$(for d in /media/usb[0-7]/games/dnk/jfSW_ROTT "$G"; do [ -d "$d" ] && { echo "$d"; break; }; done)
[ -n "$D" ] || exit 1
mkdir -p "$D/pinedra/config" && cd "$D" || exit 1
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
export HOME="$D/pinedra" XDG_CONFIG_HOME="$D/pinedra/config" XDG_DATA_HOME="$D/pinedra/config"
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh rott 2> /dev/null
W=${pnd_w:-640}; H=${pnd_h:-480}
export PND_MODE=${PND_MODE:-${W}x$H}
# switches for a test: PND_HUD=1, PND_STATS=60, ROTT_PND_ARGS; ROTT_PND_RES=640x480 for the game's own larger view
[ -f "$B/env.sh" ] && . "$B/env.sh"
exec nice -n ${ROTT_PND_NICE:-0} taskset 0x03 "$B/rott" fullscreen resolution ${ROTT_PND_RES:-320x200} ${ROTT_PND_ARGS:-} "$@" \
    > /tmp/rott_pinedra.log 2>&1
