#!/bin/sh
# Half-Life, Opposing Force and Blue Shift on the Pinedra GPU core: Xash3D FWGS with its OpenGL renderer (ref_gl,
# build.sh), started by Pinedra Collection's daemon through pinedra/cores.d/boomer_shooter_collection.txt and a
# one-line script per game (sets/<game>.sh). Installed as games/dnk/Xash3D_PND/run.sh next to the program (xash3d).
#   run.sh <valve|gearbox|bshift> [engine arguments]
# The games' data and libraries are the hybrid set's (games/dnk/Xash3D, or a USB drive's copy), read-only through
# XASH3D_RODIR; this build's own settings and saved games are in games/dnk/Xash3D_PND/data/<game>.
# WindyCityJess, 2026-12-13.
GAME=${1:-valve}; shift
B=/media/fat/games/dnk/Xash3D_PND
G=/media/fat/games/dnk/Xash3D
D=$(for d in /media/usb[0-7]/games/dnk/Xash3D "$G"; do [ -d "$d/$GAME" ] && { echo "$d"; break; }; done)
[ -n "$D" ] || exit 1
mkdir -p "$B/data" && cd "$B/data" || exit 1
# the game's libraries beside this build's own files: the engine did not load them through XASH3D_RODIR
# ("can't initialize client", 2026-12-14); copied when missing or changed in size. A library of this build's own
# (gamelibs/<game>/<sub>/, build_gamelibs.sh: the node graph's guards, 2026-12-23) takes the place of the set's and is
# compared by content (the guarded build can have the same size as the set's)
for sub in cl_dlls dlls; do
    mkdir -p "$B/data/$GAME/$sub"
    for f in "$D/$GAME/$sub"/*.so; do
        [ -f "$f" ] || continue
        t="$B/data/$GAME/$sub/$(basename "$f")"
        o="$B/gamelibs/$GAME/$sub/$(basename "$f")"
        if [ -f "$o" ]; then
            cmp -s "$o" "$t" || cp -f "$o" "$t"
        else
            [ -f "$t" ] && [ "$(stat -c %s "$f")" = "$(stat -c %s "$t")" ] || cp -f "$f" "$t"
        fi
    done
done
export LD_LIBRARY_PATH=$B:/media/fat/pinedra/lib
# the entry's own settings (pinedra/settings/<slug>.cfg, written by the launcher's page for it: res, vsync, lstick,
# rstick, rumble): the slug is the menu entry's name without " (Pinedra)", lower case, other characters as _
PND_SLUG=$(sed -e 's/ (Pinedra)$//' /tmp/CORENAME 2> /dev/null | tr 'A-Z' 'a-z' | sed -e 's/[^a-z0-9][^a-z0-9]*/_/g' -e 's/^_//' -e 's/_$//')
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_SLUG:-xash3d}" 2> /dev/null
W=${pnd_w:-640}; H=${pnd_h:-480}
export PND_MODE=${PND_MODE:-${W}x$H}
# the ARM at 1000 MHz while the game runs (the driver sets it back at the end; 1200 was not stable on the SS1)
export PND_CPU_MHZ=${PND_CPU_MHZ:-1000}
# the hybrid library on its Pinedra bridge (the pad's house layout, rumble, the OSD cheats): the game is this entry's
# (no list), the engine's own SDL sound stays, a pad Main_MiSTer made player 2 to 6 plays too
export XASH3D_GAME=$GAME
export MISTER_HYBRID_PND_AUDIO=off
export MISTER_HYBRID_PND_ANYPAD=1
# Pinedra Collection's Cheats page (shown with mask bit 0) onto the bits MiSTer_Cheats() reads: God mode 27,
# No clipping 28 (each press flips them), Give all 56 (all weapons)
export MISTER_HYBRID_PND_HIDE=1
# L. / R. Stick Sensitivity of the hybrid Xash3D core since 2026-12-14 (status 35:33 and 38:36): from the OSD's lines
# of the collection's core text, or the entry's settings file
export MISTER_HYBRID_PND_STICKS=${MISTER_HYBRID_PND_STICKS:-35:33,38:36}
export MISTER_HYBRID_BITMAP="0:0t,15:25,16:26t,107:27,108:28,109:29,5:30,6:31,27:62t,28:61t,56:60t"
# switches for a test: PND_HUD=1, PND_STATS=60, XASH_PND_ARGS (+map c1a0 ...)
[ -f "$B/env.sh" ] && . "$B/env.sh"
XASH3D_BASEDIR="$B/data" XASH3D_RODIR="$D" exec nice -n ${XASH_PND_NICE:-0} taskset 0x03 "$B/xash3d" -ref gl -game "$GAME" \
    -fullscreen -width "$W" -height "$H" ${XASH_PND_ARGS:-} "$@" > /tmp/xash3d_pinedra.log 2>&1
