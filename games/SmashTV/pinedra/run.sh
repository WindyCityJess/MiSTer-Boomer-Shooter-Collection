#!/bin/sh
# Smash T.V. on the Pinedra GPU core: the hybrid port's program built by build.sh (its frames in the arcade's own
# pixels as a texture the GPU scales; the library on its Pinedra bridge: pads, rumble, sound). Started by Pinedra
# Collection's daemon through pinedra/cores.d/boomer_shooter_collection.txt. Installed as
# games/dnk/SmashTV_PND/run.sh next to the program. The game runs with the hybrid set's folder
# (games/dnk/jfSW_SMASHTV): the player's ROM set, the settings, high scores and saved games in data/, and the Xbox
# 360 version's recordings in sounds/ when the player has them (build-tools/x360_sounds.py).
# WindyCityJess, 2026-12-18.
B=/media/fat/games/dnk/SmashTV_PND
G=/media/fat/games/dnk/jfSW_SMASHTV
[ -x "$B/smashtv_pnd" ] && [ -f "$G/smashtv.zip" ] || exit 1
# never two of them: a copy left from an earlier start would play its own sound and rumble beside this one
# (2026-12-18). This script runs as the program after its exec, so its own process is not among them yet.
for old in $(pidof smashtv_pnd); do kill -9 "$old" 2> /dev/null; done
cd "$G" || exit 1
mkdir -p "$G/data"
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
export HOME="$G"
# the entry's own settings (pinedra/settings/<slug>.cfg, written by the launcher's page for it: res, vsync, lstick,
# rstick, rumble): the slug is the menu entry's name without " (Pinedra)", lower case, other characters as _
PND_SLUG=$(sed -e 's/ (Pinedra)$//' /tmp/CORENAME 2> /dev/null | tr 'A-Z' 'a-z' | sed -e 's/[^a-z0-9][^a-z0-9]*/_/g' -e 's/^_//' -e 's/_$//')
[ -f /media/fat/pinedra/settings.sh ] && PND_DIR=doom . /media/fat/pinedra/settings.sh "${PND_SLUG:-smash_tv}" 2> /dev/null
export PND_MODE=${PND_MODE:-${pnd_w:-640}x${pnd_h:-480}}
# 1000 MHz as the collection's other Pinedra entries (stable on the SS1; the driver restores 800 at exit): the
# translated game is about a third slower beside the GPU core than on the hybrid core at the same clock
export PND_CPU_MHZ=${PND_CPU_MHZ:-1000}
# the game shows 54.7 frames a second from a thread of its own: the wait for the field costs it nothing
export PND_VSYNC=${PND_VSYNC:-1}
# the hybrid set's own switches (STV_ARGS, STV_COVERAGE, STV_SOUND=chips ...), then the library on its Pinedra bridge
STV_ARGS=
[ -f "$G/smashtv_env.sh" ] && . "$G/smashtv_env.sh"
export MISTER_HYBRID_SET=jfSW_SMASHTV
export MISTER_HYBRID_JN="R,B,A,L,Y,X,Select,Start"
export MISTER_HYBRID_PND_ANYPAD=1
export MISTER_HYBRID_PND_HIDE=1
export MISTER_HYBRID_PND_STICKS=${MISTER_HYBRID_PND_STICKS:-28:26,31:29}
# The Cheats page of the collection's core file onto the game's bits (the jfSW core's): God mode 33, Infinite ammo
# 36 (pulses that flip them), Give all = trigger 56. The game's own pause menu has all of them too.
export MISTER_HYBRID_BITMAP="${MISTER_HYBRID_BITMAP:-0:0t,15:25,16:26t,107:27,108:28,109:29,5:30,6:31,33:62t,34:61t,56:60t,36:58t}"
# switches for a test: STV_PERF=1, STV_PROF=<file>, PND_HUD=1, PND_STATS=60
[ -f "$B/env.sh" ] && . "$B/env.sh"
exec nice -n ${STV_PND_NICE:-0} taskset 0x03 "$B/smashtv_pnd" --rom="$G/smashtv.zip" --data="$G/data" $STV_ARGS "$@" > /tmp/smashtv_pinedra.log 2>&1
