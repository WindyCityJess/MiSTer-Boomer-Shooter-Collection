#!/bin/sh
# Wolfenstein 3D and Spear of Destiny on the Pinedra GPU core: ECWolf (build.sh: the hybrid build on the hybrid SDL
# shim, its 8-bit picture through SDL's renderer on the GPU), started by Pinedra Collection's daemon through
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
# the entry's own settings (pinedra/settings/<slug>.cfg, written by the launcher's page for it: res, vsync, lstick,
# rstick, rumble): the slug is the menu entry's name without " (Pinedra)", lower case, other characters as _
PND_SLUG=$(sed -e 's/ (Pinedra)$//' /tmp/CORENAME 2> /dev/null | tr 'A-Z' 'a-z' | sed -e 's/[^a-z0-9][^a-z0-9]*/_/g' -e 's/^_//' -e 's/_$//')
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_SLUG:-ecwolf}" 2> /dev/null
W=${pnd_w:-640}; H=${pnd_h:-480}
export PND_MODE=${PND_MODE:-${W}x$H}
# the hybrid build on the library's Pinedra bridge: the hybrid core's buttons by name, any pad, the OSD's pages;
# its picture is the hybrid core's (320x240 or what the OSD's Resolution line says), scaled by the GPU
export MISTER_HYBRID_JN="R,B,A,Y,X,L,Select,Start"
# the game by its id in the hybrid set's list (the library's MH_PickGame())
case "$DATA" in wl6) export MISTER_HYBRID_GAME=WL ;; *) export MISTER_HYBRID_GAME=$(echo "$DATA" | tr a-z A-Z) ;; esac
export MISTER_HYBRID_PND_ANYPAD=1
export MISTER_HYBRID_PND_HIDE=1
export MISTER_HYBRID_PND_STICKS=${MISTER_HYBRID_PND_STICKS:-40:38,30:28}   # the core's L. / R. Stick Sensitivity fields
# Pinedra's Cheats page (God mode 62, No clipping 61, Give all 60, Next level 57: pulses) onto the hybrid core's
# cheat bits, which the game reads
# Game Speed and Difficulty (the Cheats page of the collection's core file, O[40:38] and O[43:41], 2026-12-15) go to
# the game's own bits of those lines: Game Speed 43:41 (no Difficulty line)
export MISTER_HYBRID_BITMAP="${MISTER_HYBRID_BITMAP:-0:0t,15:25,16:26t,107:27,108:28,109:29,5:30,6:31,35:62t,56:60t,57:57t,41:38,42:39,43:40}"
export PND_CPU_MHZ=${PND_CPU_MHZ:-1000}
# switches for a test: PND_HUD=1, PND_STATS=60, ECWOLF_PND_ARGS (--warp 1 ...)
[ -f "$B/env.sh" ] && . "$B/env.sh"
exec nice -n ${ECWOLF_PND_NICE:-0} taskset 0x03 "$B/ecwolf" --data "$(echo "$DATA" | tr a-z A-Z)" --config "$D/pinedra/ecwolf.cfg" \
    --savedir "$D/pinedra/saves-$DATA" --audiobuffer 1024 ${ECWOLF_PND_ARGS:-} "$@" > /tmp/ecwolf_pinedra.log 2>&1
