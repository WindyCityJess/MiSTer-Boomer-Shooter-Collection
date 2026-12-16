#!/bin/sh
# The Doom sets Pinedra Collection has no entry for: Freedoom Phase 1 and 2, SIGIL, SIGIL II, No Rest for the Living
# and the Master Levels on Crispy Doom (crispy-doom, since 2026-12-16; before, all but the Master Levels ran on
# Pinedra's own Doom port, PrBoom+, /media/fat/pinedra/doom/run.sh, still there for PND_PRBOOM), with the hybrid
# set's files (games/dnk/CrispyDoom, or a USB drive's copy); and Strife on a program of ours (crispy-strife,
# build_strife.sh). Started by Pinedra's daemon through pinedra/cores.d/boomer_shooter_collection.txt and a
# one-line script per game. Installed as games/dnk/Doom_PND/run.sh.   run.sh <key> [engine arguments]
# Settings and saved games: Pinedra's Doom's own (games/pinedra/doom/home), a save folder per key.
# WindyCityJess, 2026-12-14.
KEY=${1:-freedoom1}; shift
G=/media/fat/games/dnk/CrispyDoom
D=$(for d in /media/usb[0-7]/games/dnk/CrispyDoom "$G"; do [ -d "$d" ] && { echo "$d"; break; }; done)
[ -n "$D" ] || exit 1
if [ "$KEY" = strife ]; then
    # Strife: Crispy Strife (build_strife.sh: the hybrid build on the hybrid SDL shim and the library's Pinedra
    # bridge: its pad layout, rumble, quick save on L4 / R4, the OSD). It runs in the hybrid set's folder with that
    # set's settings and saved games: the same game code.
    B=/media/fat/games/dnk/Doom_PND
    [ -f "$D/STRIFE1.WAD" ] || exit 1
    cd "$D" || exit 1
    export LD_LIBRARY_PATH=/media/fat/pinedra/lib
    export HOME="$D" XDG_CONFIG_HOME="$D/config" XDG_DATA_HOME="$D/config"
    # the entry's own settings (pinedra/settings/<slug>.cfg, written by the launcher's page for it: res, vsync, lstick,
    # rstick, rumble): the slug is the menu entry's name without " (Pinedra)", lower case, other characters as _
    PND_SLUG=$(sed -e 's/ (Pinedra)$//' /tmp/CORENAME 2> /dev/null | tr 'A-Z' 'a-z' | sed -e 's/[^a-z0-9][^a-z0-9]*/_/g' -e 's/^_//' -e 's/_$//')
    [ -f /media/fat/pinedra/settings.sh ] && PND_DIR=doom . /media/fat/pinedra/settings.sh "${PND_SLUG:-strife}" 2> /dev/null
    export PND_MODE=${PND_MODE:-${pnd_w:-640}x${pnd_h:-480}}
    export PND_CPU_MHZ=${PND_CPU_MHZ:-1000}
    export MISTER_HYBRID_GAME=strife
    export MISTER_HYBRID_JN="R,B,A,Y,X,L,Select,Start"
    export MISTER_HYBRID_PND_ANYPAD=1
    export MISTER_HYBRID_PND_HIDE=1
    export MISTER_HYBRID_PND_STICKS=${MISTER_HYBRID_PND_STICKS:-42:40,39:37}   # the core's L. / R. Stick Sensitivity fields
    # Pinedra's Cheats page (God mode 62, No clipping 61, Give all 60, Infinite ammo 58, Next level 57: pulses) onto the
    # hybrid core's cheat bits, which the game reads
# Game Speed and Difficulty (the Cheats page of the collection's core file, O[40:38] and O[43:41], 2026-12-15) go to
# the game's own bits of those lines: Game Speed 45:43 (these games have no Difficulty line)
    export MISTER_HYBRID_BITMAP="${MISTER_HYBRID_BITMAP:-0:0t,15:25,16:26t,107:27,108:28,109:29,5:30,6:31,32:62t,33:61t,56:60t,34:58t,58:57t,43:38,44:39,45:40}"
    [ -f "$B/env.sh" ] && . "$B/env.sh"
    exec nice -n ${DOOM_PND_NICE:-0} taskset 0x03 "$B/crispy-strife" -iwad "$D/STRIFE1.WAD" ${DOOM_PND_ARGS:-} "$@" > /tmp/doom_pnd.log 2>&1
fi
# Since 2026-12-16 Freedoom 1/2, SIGIL, SIGIL II and No Rest for the Living run on Crispy Doom too, like the Master
# Levels (Jess's goal: Crispy Doom's enhancements, its Crispness menu, wherever they can run). They then use the
# hybrid set's settings and saved games; Pinedra's Doom (PrBoom+) keeps its own untouched. PND_PRBOOM="sigil nerve"
# in Doom_PND/env.sh (keys, space-separated) puts those entries back on PrBoom+.
[ -f /media/fat/games/dnk/Doom_PND/env.sh ] && . /media/fat/games/dnk/Doom_PND/env.sh
case " ${PND_PRBOOM:-} " in *" $KEY "*) CRISPY=0 ;; *) CRISPY=1 ;; esac
# per entry: a line engine=prboom (or engine=crispy) in the entry's own settings file, pinedra/settings/<slug>.cfg
# (Pinedra Collection's Config page has no row for it, but keeps lines it does not know: written by hand)
PND_SLUG0=$(sed -e 's/ (Pinedra)$//' /tmp/CORENAME 2> /dev/null | tr 'A-Z' 'a-z' | sed -e 's/[^a-z0-9][^a-z0-9]*/_/g' -e 's/^_//' -e 's/_$//')
case "$(sed -n 's/^engine=//p' "/media/fat/pinedra/settings/${PND_SLUG0:-$KEY}.cfg" 2> /dev/null | tr -d '\r ' | tail -1)" in
prboom) CRISPY=0 ;;
crispy) CRISPY=1 ;;
esac
case "$KEY" in master|freedoom1|freedoom2|sigil|sigil2|nerve) ;; *) CRISPY=0 ;; esac
if [ "$CRISPY" = 1 ]; then
    # Crispy Doom (build_strife.sh builds it too: the hybrid build on the hybrid SDL shim and the library's Pinedra
    # bridge). MISTER_HYBRID_GAME picks the game as the hybrid set does: the IWAD, SIGIL as a PWAD, the expansion's
    # own save folder; the Master Levels become an episode of the 20 WADs next to DOOM2.WAD. In the hybrid set's
    # folder, with its settings and saved games.
    B=/media/fat/games/dnk/Doom_PND
    [ -x "$B/crispy-doom" ] || exit 1
    case "$KEY" in
    master)    [ -f "$D/DOOM2.WAD" ] && [ -f "$D/ATTACK.WAD" ] || exit 1 ;;
    nerve)     [ -f "$D/DOOM2.WAD" ] || exit 1 ;;
    sigil|sigil2) [ -f "$D/DOOM.WAD" ] || exit 1 ;;
    esac
    cd "$D" || exit 1
    export LD_LIBRARY_PATH=/media/fat/pinedra/lib
    export HOME="$D" XDG_CONFIG_HOME="$D/config" XDG_DATA_HOME="$D/config"
    # the entry's own settings (pinedra/settings/<slug>.cfg, written by the launcher's page for it: res, vsync, lstick,
    # rstick, rumble): the slug is the menu entry's name without " (Pinedra)", lower case, other characters as _
    PND_SLUG=$(sed -e 's/ (Pinedra)$//' /tmp/CORENAME 2> /dev/null | tr 'A-Z' 'a-z' | sed -e 's/[^a-z0-9][^a-z0-9]*/_/g' -e 's/^_//' -e 's/_$//')
    [ -f /media/fat/pinedra/settings.sh ] && PND_DIR=doom . /media/fat/pinedra/settings.sh "${PND_SLUG:-$KEY}" 2> /dev/null
    export PND_MODE=${PND_MODE:-${pnd_w:-640}x${pnd_h:-480}}
    export PND_CPU_MHZ=${PND_CPU_MHZ:-1000}
    export MISTER_HYBRID_GAME=$KEY
    export MISTER_HYBRID_JN="R,B,A,Y,X,L,Select,Start"
    export MISTER_HYBRID_PND_ANYPAD=1
    export MISTER_HYBRID_PND_HIDE=1
    export MISTER_HYBRID_PND_STICKS=${MISTER_HYBRID_PND_STICKS:-42:40,39:37}   # the core's L. / R. Stick Sensitivity fields
    # Pinedra's Cheats page (God mode 62, No clipping 61, Give all 60, Infinite ammo 58, Next level 57: pulses) onto the
    # hybrid core's cheat bits, which the game reads
    export MISTER_HYBRID_BITMAP="${MISTER_HYBRID_BITMAP:-0:0t,15:25,16:26t,107:27,108:28,109:29,5:30,6:31,32:62t,33:61t,56:60t,34:58t,58:57t,43:38,44:39,45:40}"
    [ -f "$B/env.sh" ] && . "$B/env.sh"
    # the Master Levels name their IWAD (their game has no file list); the others get theirs from MISTER_HYBRID_GAME
    [ "$KEY" = master ] && set -- -iwad "$D/DOOM2.WAD" "$@"
    exec nice -n ${DOOM_PND_NICE:-0} taskset 0x03 "$B/crispy-doom" ${DOOM_PND_ARGS:-} "$@" > /tmp/doom_pnd.log 2>&1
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
