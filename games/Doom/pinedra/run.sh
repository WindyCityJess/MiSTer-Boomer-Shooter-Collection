#!/bin/sh
# The Doom sets Pinedra Collection has no entry for, on its own Doom port (PrBoom+, /media/fat/pinedra/doom/run.sh):
# Freedoom Phase 1 and 2, SIGIL, SIGIL II, No Rest for the Living, with the hybrid set's files (games/dnk/CrispyDoom,
# or a USB drive's copy); and Strife on a program of ours (crispy-strife, build_strife.sh). Started by Pinedra's daemon through pinedra/cores.d/boomer_shooter_collection.txt and a
# one-line script per game. Installed as games/dnk/Doom_PND/run.sh.   run.sh <key> [engine arguments]
# Settings and saved games: Pinedra's Doom's own (games/pinedra/doom/home), a save folder per key.
# WindyCityJess, 2026-12-14.
KEY=${1:-freedoom1}; shift
G=/media/fat/games/dnk/CrispyDoom
D=$(for d in /media/usb[0-7]/games/dnk/CrispyDoom "$G"; do [ -d "$d" ] && { echo "$d"; break; }; done)
[ -n "$D" ] || exit 1
if [ "$KEY" = strife ]; then
    # Strife: Crispy Strife (build_strife.sh), its own SDL2 picture on the GPU. The plain engine reads no pad by
    # itself: the runtime's SDL presses keys and moves the mouse for it (PND_PAD_KEYS, PND_PAD_MOUSE, as in Pinedra
    # Collection's Doom):
    #   left stick  move, strafe      right stick  turn             d-pad  move, turn; through the menus
    #   A  use, in a menu Enter       B  next weapon, in a menu back   X  use the inventory item   Y  jump
    #   L, R  inventory left, right   R2  fire     L2  run          Select  the map             Start  the menu
    # The inventory's keys are moved off Enter and Backspace for that, in a first configuration of this build.
    B=/media/fat/games/dnk/Doom_PND
    [ -f "$D/STRIFE1.WAD" ] || exit 1
    mkdir -p "$D/pinedra/saves-strife" && cd "$D" || exit 1
    export LD_LIBRARY_PATH=/media/fat/pinedra/lib
    export HOME="$D/pinedra"
    [ -f /media/fat/pinedra/settings.sh ] && PND_DIR=doom . /media/fat/pinedra/settings.sh strife 2> /dev/null
    export PND_MODE=${PND_MODE:-640x480}
    CFG="$D/pinedra/strife.cfg"
    [ -f "$CFG" ] || printf 'key_invLeft                   16\nkey_invRight                  18\nkey_invUse                    22\nkey_invDrop                   32\nkey_jump                      30\n' > "$CFG"
    export PND_PAD_KEYS="${PND_PAD_KEYS-a=space+return,b=wheelup+backspace,x=u,y=a,l=q,r=e,r2=rctrl,l2=rshift,select=tab,start=escape,up=up,down=down,left=left,right=right,lsup=up,lsdown=down,lsleft=comma,lsright=period}"
    export PND_PAD_MOUSE="${PND_PAD_MOUSE-${PND_STRIFE_TURN:-1200},0}"
    [ -f "$B/env.sh" ] && . "$B/env.sh"
    exec nice -n ${DOOM_PND_NICE:-0} taskset 0x03 "$B/crispy-strife" -iwad "$D/STRIFE1.WAD" -config "$CFG" \
        -extraconfig "$D/pinedra/crispy-strife.cfg" -savedir "$D/pinedra/saves-strife/" -fullscreen ${DOOM_PND_ARGS:-} "$@" > /tmp/doom_pnd.log 2>&1
fi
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
