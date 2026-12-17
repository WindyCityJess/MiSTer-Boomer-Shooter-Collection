#!/bin/sh
# The tier-2 games on JonoF's Build on the Pinedra GPU core (build_tier2.sh): Witchaven II, Corridor 8, Rock'n
# Shaolin, Skilander, Fate, TekWar, Witchaven, Shadow Warrior. Started by Pinedra Collection's daemon through
# pinedra/cores.d/boomer_shooter_collection.txt and a one-line script per game (sets/<program>.sh). Installed as
# games/dnk/Tier2_PND/run.sh next to the programs.   run.sh <program> [arguments]
# A game runs in its hybrid set's folder (games/dnk/jfSW_<SET>, or a USB drive's copy) with that set's settings and
# saved games: the same game code, another picture path. WindyCityJess, 2026-12-14.
PROG=$1; shift
B=/media/fat/games/dnk/Tier2_PND
case "$PROG" in
jfwhaven2)   SET=jfSW_WHAVEN2 ;;
jfcorr8)     SET=jfSW_CORR8 ;;
jfshaolin)   SET=jfSW_SHAOLIN ;;
jfskilander) SET=jfSW_SKILANDER; set -- -e engine/ top.lua "$@" ;;
jffate)      SET=jfSW_FATE ;;
jftekwar)    SET=jfSW_TEKWAR ;;
jfwhaven)    SET=jfSW_WHAVEN ;;
# Shadow Warrior and its two add-ons: one program, the game by its id (MISTER_HYBRID_GAME, the library's MH_PickGame())
jfsw)        SET=jfSW; GAME=SW ;;
jfsw-wt)     SET=jfSW; GAME=WT; PROG=jfsw ;;
jfsw-td)     SET=jfSW; GAME=TD; PROG=jfsw ;;
*) exit 1 ;;
esac
D=$(for d in /media/usb[0-7]/games/dnk/$SET /media/fat/games/dnk/$SET; do [ -d "$d" ] && { echo "$d"; break; }; done)
[ -n "$D" ] && [ -x "$B/$PROG" ] || exit 1
cd "$D" || exit 1
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
export HOME="$D" XDG_CONFIG_HOME="$D/config" XDG_DATA_HOME="$D/config"
# the entry's own settings (pinedra/settings/<slug>.cfg, written by the launcher's page for it: res, vsync, lstick,
# rstick, rumble): the slug is the menu entry's name without " (Pinedra)", lower case, other characters as _
PND_SLUG=$(sed -e 's/ (Pinedra)$//' /tmp/CORENAME 2> /dev/null | tr 'A-Z' 'a-z' | sed -e 's/[^a-z0-9][^a-z0-9]*/_/g' -e 's/^_//' -e 's/_$//')
[ -f /media/fat/pinedra/settings.sh ] && PND_DIR=doom . /media/fat/pinedra/settings.sh "${PND_SLUG:-tier2}" 2> /dev/null
export PND_MODE=${PND_MODE:-${pnd_w:-640}x${pnd_h:-480}}
export PND_CPU_MHZ=${PND_CPU_MHZ:-1000}
# the hybrid set's own switches (its eduke32_env.sh), then the library on its Pinedra bridge: the hybrid core's
# buttons by name, any pad, the game's audio callback takes the library's sound (the FM music), the OSD's pages
[ -f "$D/eduke32_env.sh" ] && . "$D/eduke32_env.sh"
export MISTER_HYBRID_SET="$SET"
[ -z "$GAME" ] || export MISTER_HYBRID_GAME="$GAME"
export MISTER_HYBRID_JN="R,B,A,L,Y,X,Select,Start"
export MISTER_HYBRID_PND_ANYPAD=1
export MISTER_HYBRID_PND_AUDIO=pull
export MISTER_HYBRID_PND_HIDE=1
# Pinedra's Cheats page (God mode 62, No clipping 61, Give all 60, Infinite ammo 58, Next level 57: pulses) onto the
# hybrid core's cheat bits, which the game reads
# Game Speed, Difficulty and View Bob (the collection's core file: O[40:38], O[43:41], O[44]) go to the jfSW core's
# fields of those lines, 55:53, 60:58 and 61, for the games that read them (Shadow Warrior, Corridor 8). 2026-12-16
export MISTER_HYBRID_BITMAP="${MISTER_HYBRID_BITMAP:-0:0t,15:25,16:26t,107:27,108:28,109:29,5:30,6:31,33:62t,34:61t,56:60t,36:58t,57:57t,53:38,54:39,55:40,58:41,59:42,60:43,61:44,113:45,114:46,115:47}"   # (113..115: the Field of View line, 2026-12-17)
# L. / R. Stick Sensitivity of the hybrid core (status 28:26 and 31:29), which Pinedra's OSD cannot show: from the
# entry's settings file (pinedra/settings/<entry>.cfg: lstick=, rstick=, rumble=; without a line the OSD's own lines count)
export MISTER_HYBRID_PND_STICKS=${MISTER_HYBRID_PND_STICKS:-28:26,31:29}
# switches for a test: PND_HUD=1, PND_STATS=60, TIER2_PND_ARGS
[ -f "$B/env.sh" ] && . "$B/env.sh"
exec nice -n ${TIER2_PND_NICE:-0} taskset 0x03 "$B/$PROG" ${TIER2_PND_ARGS:-} "$@" > /tmp/tier2_pinedra.log 2>&1
