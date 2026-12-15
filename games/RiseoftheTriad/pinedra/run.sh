#!/bin/sh
# Rise of the Triad on the Pinedra GPU core: rottexpr (build_hybrid.sh: the hybrid build on the hybrid SDL shim and
# the library's Pinedra bridge: the pad as on the hybrid core, rumble, quick save on L4 / R4, the crosshair, FM
# music, the OSD). Started by Pinedra Collection's daemon through pinedra/cores.d/boomer_shooter_collection.txt.
# Installed as games/dnk/ROTT_PND/run.sh next to the program (rott). The game runs in the hybrid set's folder
# (games/dnk/jfSW_ROTT, or a USB drive's copy) with that set's settings and saved games: the same game code.
# (The plain build of build.sh was started with: rott fullscreen resolution 320x200, HOME in pinedra/.)
# WindyCityJess, 2026-12-14.
B=/media/fat/games/dnk/ROTT_PND
G=/media/fat/games/dnk/jfSW_ROTT
D=$(for d in /media/usb[0-7]/games/dnk/jfSW_ROTT "$G"; do [ -d "$d" ] && { echo "$d"; break; }; done)
[ -n "$D" ] || exit 1
cd "$D" || exit 1
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
export HOME="$D" XDG_CONFIG_HOME="$D/config" XDG_DATA_HOME="$D/config"
# the entry's own settings (pinedra/settings/<slug>.cfg, written by the launcher's page for it: res, vsync, lstick,
# rstick, rumble): the slug is the menu entry's name without " (Pinedra)", lower case, other characters as _
PND_SLUG=$(sed -e 's/ (Pinedra)$//' /tmp/CORENAME 2> /dev/null | tr 'A-Z' 'a-z' | sed -e 's/[^a-z0-9][^a-z0-9]*/_/g' -e 's/^_//' -e 's/_$//')
[ -f /media/fat/pinedra/settings.sh ] && PND_DIR=doom . /media/fat/pinedra/settings.sh "${PND_SLUG:-rott}" 2> /dev/null
export PND_MODE=${PND_MODE:-${pnd_w:-640}x${pnd_h:-480}}
export PND_CPU_MHZ=${PND_CPU_MHZ:-1000}
[ -f "$D/eduke32_env.sh" ] && . "$D/eduke32_env.sh"
export MISTER_HYBRID_SET=jfSW_ROTT
export MISTER_HYBRID_JN="R,B,A,L,Y,X,Select,Start"
export MISTER_HYBRID_PND_ANYPAD=1
export MISTER_HYBRID_PND_HIDE=1
# Pinedra's Cheats page (God mode 62, No clipping 61, Give all 60, Infinite ammo 58, Next level 57: pulses) onto the
# hybrid core's cheat bits, which the game reads
export MISTER_HYBRID_BITMAP="${MISTER_HYBRID_BITMAP:-0:0t,15:25,16:26t,107:27,108:28,109:29,5:30,6:31,33:62t,34:61t,56:60t,36:58t,57:57t}"
# switches for a test: PND_HUD=1, PND_STATS=60, ROTT_PND_ARGS
[ -f "$B/env.sh" ] && . "$B/env.sh"
exec nice -n ${ROTT_PND_NICE:-0} taskset 0x03 "$B/rott" ${ROTT_PND_ARGS:-} "$@" > /tmp/rott_pinedra.log 2>&1
