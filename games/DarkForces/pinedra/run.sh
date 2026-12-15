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
# the entry's own settings (pinedra/settings/<slug>.cfg, written by the launcher's page for it: res, vsync, lstick,
# rstick, rumble): the slug is the menu entry's name without " (Pinedra)", lower case, other characters as _
PND_SLUG=$(sed -e 's/ (Pinedra)$//' /tmp/CORENAME 2> /dev/null | tr 'A-Z' 'a-z' | sed -e 's/[^a-z0-9][^a-z0-9]*/_/g' -e 's/^_//' -e 's/_$//')
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_SLUG:-tfe}" 2> /dev/null
export PND_MODE=${PND_MODE:-${pnd_w:-640}x${pnd_h:-480}}
export PND_CPU_MHZ=${PND_CPU_MHZ:-1000}
# the hybrid library on its Pinedra bridge (the pad, rumble, the OSD): the hybrid core's default buttons by name
export MISTER_HYBRID_JN="R,L,A,B,Y,X,Select,Start"
export MISTER_HYBRID_PND_ANYPAD=1
export MISTER_HYBRID_PND_HIDE=1
# the core's stick sensitivity fields (the OSD's L. / R. Stick Sensitivity lines, or the launcher's values, go there)
export MISTER_HYBRID_PND_STICKS=${MISTER_HYBRID_PND_STICKS:-49:47,27:25}
# Pinedra's Cheats page (God mode 62, No clipping 61, Give all 60, Next level 57: pulses) onto the hybrid core's
# cheat bits, which the game reads
export MISTER_HYBRID_BITMAP="${MISTER_HYBRID_BITMAP:-0:0t,15:25,16:26t,107:27,108:28,109:29,5:30,6:31,32:62t,38:61t,58:60t}"
# Give all: the hybrid core's "Use Cheat" (trigger 58) with its choice (bits 44:42) held at 2, LAMAXOUT (2026-12-15)
export MISTER_HYBRID_PND_FIXED="${MISTER_HYBRID_PND_FIXED:-44:42=2}"
# switches for a test: PND_HUD=1, PND_STATS=60, TFE_PND_ARGS
[ -f "$B/env.sh" ] && . "$B/env.sh"
# the program lies in the hybrid set's folder: the engine looks for its support files (UI_Text, Fonts, Mods) beside itself
TFE_DATA_HOME="$D/pinedra/config" exec nice -n ${TFE_PND_NICE:-0} taskset 0x03 "$G/theforceengine_pnd" ${TFE_PND_ARGS:-} "$@" > /tmp/tfe_pinedra.log 2>&1
