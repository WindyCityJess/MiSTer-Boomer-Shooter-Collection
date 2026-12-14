#!/bin/sh
# Wolfenstein 3D and Spear of Destiny on the Pinedra GPU core: ECWolf (build.sh) with its own SDL2 picture, which
# Pinedra's SDL2 puts on the GPU, started by Pinedra Collection's daemon through
# pinedra/cores.d/boomer_shooter_collection.txt and a one-line script per game (sets/<data>.sh). Installed as
# games/dnk/ECWolf_PND/run.sh next to the program (ecwolf, ecwolf.pk3).
#   run.sh <wl6|sod|sd2|sd3> [engine arguments]
# The game's data is the hybrid set's folder (games/dnk/ECWolf, or a USB drive's copy); this build's own settings
# and saved games are in its pinedra/ folder. WindyCityJess, 2026-12-13.
DATA=${1:-wl6}; shift
B=/media/fat/games/dnk/ECWolf_PND
G=/media/fat/games/dnk/ECWolf
D=$(for d in /media/usb[0-7]/games/dnk/ECWolf "$G"; do [ -d "$d" ] && { echo "$d"; break; }; done)
[ -n "$D" ] || exit 1
mkdir -p "$D/pinedra/saves-$DATA" && cd "$D" || exit 1
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
export HOME="$D/pinedra"
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh ecwolf 2> /dev/null
W=${pnd_w:-640}; H=${pnd_h:-480}
export PND_MODE=${PND_MODE:-${W}x$H}
# the game draws 320x200 (its software renderer took 130 ms a frame at 640x480 on the SS1, 2026-12-14) and
# SDL scales it on the GPU; ECWOLF_PND_RES="640 480" for the larger picture
set -- --res ${ECWOLF_PND_RES:-320 200} "$@"
# switches for a test: PND_HUD=1, PND_STATS=60, ECWOLF_PND_ARGS (--warp 1 ...)
[ -f "$B/env.sh" ] && . "$B/env.sh"
exec nice -n ${ECWOLF_PND_NICE:-0} taskset 0x03 "$B/ecwolf" --data "$(echo "$DATA" | tr a-z A-Z)" --config "$D/pinedra/ecwolf.cfg" \
    --savedir "$D/pinedra/saves-$DATA" --fullscreen ${ECWOLF_PND_ARGS:-} "$@" > /tmp/ecwolf_pinedra.log 2>&1
