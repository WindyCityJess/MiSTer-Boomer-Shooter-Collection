#!/bin/sh
# Corridor 7: Alien Invasion on the Pinedra GPU core: EC7Wolf (build.sh) with its own SDL2 picture, which Pinedra's
# SDL2 puts on the GPU, started by Pinedra Collection's daemon through pinedra/cores.d/boomer_shooter_collection.txt.
# Installed as games/dnk/EC7Wolf_PND/run.sh next to the program (ec7wolf, ec7wolf.pk3).
# The game's data is the hybrid set's folder (games/dnk/ECWolf_CORR7, or a USB drive's copy); this build's own
# settings and saved games are in its pinedra/ folder. WindyCityJess, 2026-12-14.
B=/media/fat/games/dnk/EC7Wolf_PND
G=/media/fat/games/dnk/ECWolf_CORR7
D=$(for d in /media/usb[0-7]/games/dnk/ECWolf_CORR7 "$G"; do [ -d "$d" ] && { echo "$d"; break; }; done)
[ -n "$D" ] || exit 1
mkdir -p "$D/pinedra/saves" && cd "$D" || exit 1
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
export HOME="$D/pinedra"
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh ec7wolf 2> /dev/null
W=${pnd_w:-640}; H=${pnd_h:-480}
export PND_MODE=${PND_MODE:-${W}x$H}
# the game draws 320x200 and SDL scales it on the GPU (as the Wolfenstein entries: the software renderer is slow
# at 640x480); EC7WOLF_PND_RES="640 480" for the larger picture
set -- --res ${EC7WOLF_PND_RES:-320 200} "$@"
# switches for a test: PND_HUD=1, PND_STATS=60, EC7WOLF_PND_ARGS
[ -f "$B/env.sh" ] && . "$B/env.sh"
exec nice -n ${EC7WOLF_PND_NICE:-0} taskset 0x03 "$B/ec7wolf" --data CO7 --config "$D/pinedra/ec7wolf.cfg" \
    --savedir "$D/pinedra/saves" --fullscreen ${EC7WOLF_PND_ARGS:-} "$@" > /tmp/ec7wolf_pinedra.log 2>&1
