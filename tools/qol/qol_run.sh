#!/bin/sh
# qol_run.sh MGL WAIT "STEPS": one game's menu / start-up test on the SS1, for QOL_Status.xlsx (tools/qol).
#   MGL    the menu entry, e.g. "/media/fat/_Other/dnk-TekWar.mgl"
#   WAIT   seconds from the core load to the first press (logos, intro)
#   STEPS  vpad.py steps (presses, sticks, waits, "shot" = a MiSTer screenshot)
# Only when ss1_busy.sh says the SS1 is free (Jess's in-use file, other sessions' markers, a core other than MENU,
# an updater) and no Update All / Downloader runs. Sets /tmp/ss1_inuse.qol while it runs, then goes back to the menu,
# stops the game's programs under games/dnk and removes the marker (a chain that holds the SS1 sets QOL_HOLD to keep
# it). Every file kept with qol_keep.sh is put back when it ends, also when it is interrupted. Prints the
# screenshots it made. MiSTer_Tools, WindyCityJess 2026-12-14. Developed with the assistance of AI.
MGL="$1"; WAIT="$2"; STEPS="$3"
HERE=$(dirname "$0")
grep -qx MENU /tmp/CORENAME || { echo "busy: $(cat /tmp/CORENAME)"; exit 1; }
if B=$(/media/fat/games/dnk/ss1_busy.sh qol); then echo "busy: $B"; exit 1; fi
if ps | grep -E 'update_all|downloader|ucf.py|pinedra_setup' | grep -v grep >/dev/null; then echo "update running"; exit 1; fi
touch /tmp/ss1_inuse.qol /tmp/qol_run.stamp
back_to_menu() {
    echo "load_core /media/fat/menu.rbf" > /dev/MiSTer_cmd
    sleep 6
    for p in $(ps | grep '/media/fat/games/dnk/' | grep -v grep | awk '{print $1}'); do kill "$p" 2>/dev/null; done
    sleep 2
    # a launcher may have put its core back before it was stopped: once more
    if ! grep -qx MENU /tmp/CORENAME; then
        echo "load_core /media/fat/menu.rbf" > /dev/MiSTer_cmd; sleep 6
        for p in $(ps | grep '/media/fat/games/dnk/' | grep -v grep | awk '{print $1}'); do kill "$p" 2>/dev/null; done
        sleep 2
    fi
    sh "$HERE/qol_keep.sh" restore
    [ -n "$QOL_HOLD" ] || rm -f /tmp/ss1_inuse.qol
}
trap 'back_to_menu; exit 1' INT TERM HUP
echo "load_core $MGL" > /dev/MiSTer_cmd
sleep "$WAIT"
echo "core: $(cat /tmp/CORENAME)"
# shellcheck disable=SC2086
python3 "$HERE/schedkeep.py" $$ </dev/null >/dev/null 2>&1 &
python3 "$HERE/vpad.py" $STEPS
trap - INT TERM HUP
back_to_menu
echo "back: $(cat /tmp/CORENAME)"
find /media/fat/screenshots -name '*.png' -newer /tmp/qol_run.stamp | sort
