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
# the entry's own settings (pinedra/settings/<slug>.cfg, written by the launcher's page for it: res, vsync, lstick,
# rstick, rumble): the slug is the menu entry's name without " (Pinedra)", lower case, other characters as _
PND_SLUG=$(sed -e 's/ (Pinedra)$//' /tmp/CORENAME 2> /dev/null | tr 'A-Z' 'a-z' | sed -e 's/[^a-z0-9][^a-z0-9]*/_/g' -e 's/^_//' -e 's/_$//')
[ -f /media/fat/pinedra/settings.sh ] && PND_DIR=doom . /media/fat/pinedra/settings.sh "${PND_SLUG:-xnengine}" 2> /dev/null
export PND_MODE=${PND_MODE:-${pnd_w:-640}x${pnd_h:-480}}
export PND_CPU_MHZ=${PND_CPU_MHZ:-1000}
[ -f "$D/eduke32_env.sh" ] && . "$D/eduke32_env.sh"
export MISTER_HYBRID_SET="$SET"
export MISTER_HYBRID_JN="R,B,A,L,Y,X,Select,Start"
export MISTER_HYBRID_PND_ANYPAD=1
export MISTER_HYBRID_PND_HIDE=1
# Pinedra's Cheats page (God mode 62, No clipping 61, Give all 60, Infinite ammo 58, Next level 57: pulses) onto the
# hybrid core's cheat bits, which the game reads
# Game Speed and Difficulty (the Cheats page of the collection's core file, O[40:38], O[43:41]) go to the engine's
# fields 55:53 and 60:58; the OSD's
# L. / R. Stick Sensitivity lines to the jfSW core's fields the engine reads (28:26, 31:29). 2026-12-15
export MISTER_HYBRID_PND_STICKS=${MISTER_HYBRID_PND_STICKS:-28:26,31:29}
export MISTER_HYBRID_BITMAP="${MISTER_HYBRID_BITMAP:-0:0t,15:25,16:26t,107:27,108:28,109:29,5:30,6:31,33:62t,34:61t,56:60t,36:58t,57:57t,53:38,54:39,55:40,58:41,59:42,60:43}"
# the game's frame: 320 x 200 over the whole screen
export MISTER_HYBRID_PND_FRAME=320x200
# switches for a test: PND_HUD=1, PND_STATS=60, XN_PND_ARGS (-map N)
[ -f "$B/env.sh" ] && . "$B/env.sh"
exec nice -n ${XN_PND_NICE:-0} taskset 0x03 "$B/xnengine" ${XN_PND_ARGS:-} "$@" "$D/GAMEDATA" > /tmp/xn_pinedra.log 2>&1
