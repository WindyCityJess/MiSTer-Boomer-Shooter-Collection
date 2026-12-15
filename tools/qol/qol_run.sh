#!/bin/sh
# qol_run.sh MGL WAIT "STEPS": one game's menu / start-up test on the SS1, for QOL_Status.xlsx (tools/qol).
#   MGL    the menu entry, e.g. "/media/fat/_Other/dnk-TekWar.mgl"
#   WAIT   seconds from the core load to the first press (logos, intro)
#   STEPS  vpad.py steps (presses, sticks, waits, "shot" = a MiSTer screenshot)
# Only at MENU with no /tmp/ss1_inuse.* marker of anyone (other sessions have priority: ask them first) and no
# Update All / Downloader running. Sets /tmp/ss1_inuse.qol while it runs, then goes back to the menu, stops the
# game's programs under games/dnk and removes the marker. Prints the screenshots it made.
# MiSTer_Tools, WindyCityJess 2026-12-14. Developed with the assistance of AI.
MGL="$1"; WAIT="$2"; STEPS="$3"
HERE=$(dirname "$0")
grep -qx MENU /tmp/CORENAME || { echo "busy: $(cat /tmp/CORENAME)"; exit 1; }
if ls /tmp/ss1_inuse.* >/dev/null 2>&1; then echo "marker: $(ls /tmp/ss1_inuse.*)"; exit 1; fi
if ps | grep -E 'update_all|downloader|ucf.py|pinedra_setup' | grep -v grep >/dev/null; then echo "update running"; exit 1; fi
touch /tmp/ss1_inuse.qol /tmp/qol_run.stamp
echo "load_core $MGL" > /dev/MiSTer_cmd
sleep "$WAIT"
echo "core: $(cat /tmp/CORENAME)"
# shellcheck disable=SC2086
python3 "$HERE/vpad.py" $STEPS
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
rm -f /tmp/ss1_inuse.qol
echo "back: $(cat /tmp/CORENAME)"
find /media/fat/screenshots -name '*.png' -newer /tmp/qol_run.stamp | sort
