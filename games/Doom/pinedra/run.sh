#!/bin/sh
# The Doom sets Pinedra Collection has no entry for, on its own Doom port (PrBoom+, /media/fat/pinedra/doom/run.sh):
# Freedoom Phase 1 and 2, SIGIL, SIGIL II, No Rest for the Living, with the hybrid set's files (games/dnk/CrispyDoom,
# or a USB drive's copy). Started by Pinedra's daemon through pinedra/cores.d/boomer_shooter_collection.txt and a
# one-line script per game. Installed as games/dnk/Doom_PND/run.sh.   run.sh <key> [engine arguments]
# Settings and saved games: Pinedra's Doom's own (games/pinedra/doom/home), a save folder per key.
# WindyCityJess, 2026-12-14.
KEY=${1:-freedoom1}; shift
G=/media/fat/games/dnk/CrispyDoom
D=$(for d in /media/usb[0-7]/games/dnk/CrispyDoom "$G"; do [ -d "$d" ] && { echo "$d"; break; }; done)
[ -n "$D" ] || exit 1
P=/media/fat/pinedra/doom
[ -x "$P/run.sh" ] || exit 1
# a file of the set in either case
f() { for n in "$1" "$(echo "$1" | tr a-z A-Z)" "$(echo "$1" | tr A-Z a-z)"; do [ -f "$D/$n" ] && { echo "$D/$n"; return; }; done; }
case "$KEY" in
freedoom1) IWAD=$(f freedoom1.wad) ;;
freedoom2) IWAD=$(f freedoom2.wad) ;;
sigil)     IWAD=$(f DOOM.WAD); PWAD=$(f SIGIL_v1_21.wad) ;;
sigil2)    IWAD=$(f DOOM.WAD); PWAD=$(f SIGIL_II_V1_0.WAD) ;;
nerve)     IWAD=$(f DOOM2.WAD); PWAD=$(f NERVE.WAD) ;;
*) exit 1 ;;
esac
[ -n "$IWAD" ] || exit 1
case "$KEY" in sigil|sigil2|nerve) [ -n "$PWAD" ] || exit 1; set -- -file "$PWAD" "$@" ;; esac
export PND_GAME="$KEY" PND_IWAD="$IWAD"
# switches for a test: PND_HUD=1, PND_STATS=60, DOOM_PND_ARGS
[ -f /media/fat/games/dnk/Doom_PND/env.sh ] && . /media/fat/games/dnk/Doom_PND/env.sh
exec "$P/run.sh" ${DOOM_PND_ARGS:-} "$@" > /tmp/doom_pnd.log 2>&1
