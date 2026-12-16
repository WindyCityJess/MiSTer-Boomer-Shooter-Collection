#!/bin/sh
# Corridor 7: Alien Invasion on the Pinedra GPU core: EC7Wolf (build.sh: the hybrid build on the hybrid SDL
# shim), started by Pinedra Collection's daemon through pinedra/cores.d/boomer_shooter_collection.txt.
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
# the entry's own settings (pinedra/settings/<slug>.cfg, written by the launcher's page for it: res, vsync, lstick,
# rstick, rumble): the slug is the menu entry's name without " (Pinedra)", lower case, other characters as _
PND_SLUG=$(sed -e 's/ (Pinedra)$//' /tmp/CORENAME 2> /dev/null | tr 'A-Z' 'a-z' | sed -e 's/[^a-z0-9][^a-z0-9]*/_/g' -e 's/^_//' -e 's/_$//')
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_SLUG:-ec7wolf}" 2> /dev/null
W=${pnd_w:-640}; H=${pnd_h:-480}
export PND_MODE=${PND_MODE:-${W}x$H}
# the hybrid build on the library's Pinedra bridge: the hybrid core's buttons by name, any pad, the OSD's pages
export MISTER_HYBRID_JN="R,B,A,Y,X,L,Select,Start"
export MISTER_HYBRID_PND_ANYPAD=1
export MISTER_HYBRID_PND_HIDE=1
export MISTER_HYBRID_PND_STICKS=${MISTER_HYBRID_PND_STICKS:-40:38,30:28}   # the core's L. / R. Stick Sensitivity fields
# Pinedra's Cheats page (God mode 62, No clipping 61, Give all 60, Next level 57: pulses) onto the hybrid core's
# cheat bits, which the game reads
# Game Speed and Difficulty (the Cheats page of the collection's core file, O[40:38] and O[43:41], 2026-12-15) go to
# the game's own bits of those lines: Game Speed 43:41 (no Difficulty line)
export MISTER_HYBRID_BITMAP="${MISTER_HYBRID_BITMAP:-0:0t,15:25,16:26t,107:27,108:28,109:29,5:30,6:31,35:62t,56:60t,57:57t,41:38,42:39,43:40}"
export PND_CPU_MHZ=${PND_CPU_MHZ:-1000}
# switches for a test: PND_HUD=1, PND_STATS=60, EC7WOLF_PND_ARGS
[ -f "$B/env.sh" ] && . "$B/env.sh"
exec nice -n ${EC7WOLF_PND_NICE:-0} taskset 0x03 "$B/ec7wolf" --data CO7 --config "$D/pinedra/ec7wolf.cfg" \
    --savedir "$D/pinedra/saves" --audiobuffer 1024 ${EC7WOLF_PND_ARGS:-} "$@" > /tmp/ec7wolf_pinedra.log 2>&1
