#!/bin/sh
# Descent and Descent II on the Pinedra GPU core, the hybrid build (the installed one: build_hybrid.sh): ItsDanik's
# DXXRebirth_MiSTer game programs on the hybrid SDL shim and the library's Pinedra bridge: the pad's layout, the
# OSD's options and cheats and the music of the hybrid core, its pilots, settings and saved games (the game runs
# in the hybrid set's folder, games/dnk/DXXRebirth or a USB drive's copy). Started by Pinedra Collection's daemon
# through pinedra/cores.d/boomer_shooter_collection.txt. Installed as games/dnk/DXX_PND/run.sh next to the programs.
# WindyCityJess, 2026-12-14.
# usage: run.sh d1|d2 [the game's arguments]
GAME=${1:-d1}; shift
B=/media/fat/games/dnk/DXX_PND
G=/media/fat/games/dnk/DXXRebirth
D=$(for d in /media/usb[0-7]/games/dnk/DXXRebirth "$G"; do [ -d "$d" ] && { echo "$d"; break; }; done)
[ -n "$D" ] || exit 1
case "$GAME" in d2) PROG=d2x-rebirth; NEED=DESCENT2.HOG ;; *) GAME=d1; PROG=d1x-rebirth; NEED=DESCENT.HOG ;; esac
[ -f "$D/$NEED" ] || [ -f "$D/$(echo $NEED | tr A-Z a-z)" ] || exit 1
cd "$D" || exit 1
export LD_LIBRARY_PATH=/media/fat/pinedra/lib:$D   # the set's libADLMIDI.so (the music), loaded by the game at run time
# everything the game writes stays in the hybrid set's folder, as its launcher has it
export HOME="$D" XDG_CONFIG_HOME="$D/config" XDG_DATA_HOME="$D/config"
export D1X_REBIRTH_HOME="$D/descent" D2X_REBIRTH_HOME="$D/descent2"
# the entry's own settings (pinedra/settings/<slug>.cfg, written by the launcher's page for it: res, vsync, lstick,
# rstick, rumble): the slug is the menu entry's name without " (Pinedra)", lower case, other characters as _
PND_SLUG=$(sed -e 's/ (Pinedra)$//' /tmp/CORENAME 2> /dev/null | tr 'A-Z' 'a-z' | sed -e 's/[^a-z0-9][^a-z0-9]*/_/g' -e 's/^_//' -e 's/_$//')
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_SLUG:-dxx}" 2> /dev/null
export PND_MODE=${PND_MODE:-${pnd_w:-640}x${pnd_h:-480}}
export PND_CPU_MHZ=${PND_CPU_MHZ:-1000}
# the library on its Pinedra bridge: the game is this entry's (no list), the hybrid core's button order
export MISTER_HYBRID_SET=DXXRebirth
export MISTER_HYBRID_GAME="$GAME"
export MISTER_HYBRID_JN="Y,X,B,A,L,R,Select,Start"
export MISTER_HYBRID_PND_ANYPAD=1
export MISTER_HYBRID_PND_HIDE=1
# the core's stick sensitivity fields (the OSD's L. / R. Stick Sensitivity lines, or the launcher's values, go there)
export MISTER_HYBRID_PND_STICKS=${MISTER_HYBRID_PND_STICKS:-36:34,39:37}
# Pinedra's Cheats page (God mode 62, No clipping 61, Give all 60, Next level 57: pulses) onto the hybrid core's
# cheat bits, which the game reads
export MISTER_HYBRID_BITMAP="${MISTER_HYBRID_BITMAP:-0:0t,15:25,16:26t,107:27,108:28,109:29,5:30,6:31,29:61t,56:60t,58:57t}"
# switches for a test: PND_HUD=1, PND_STATS=60, DXX_PND_ARGS
[ -f "$B/env.sh" ] && . "$B/env.sh"
exec nice -n ${DXX_PND_NICE:-0} taskset 0x03 "$B/$PROG" -hogdir "$D" ${DXX_PND_ARGS:-} "$@" > /tmp/dxx_pinedra.log 2>&1
