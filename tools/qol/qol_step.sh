#!/bin/sh
# qol_step.sh: a game held on the SS1 for step-by-step menu checks (look at each screenshot, then choose the next
# presses), where one fixed press script misses because a menu's timing varies from start to start.
#   qol_step.sh start MGL WAIT    load the menu entry (only at MENU, nobody's marker, no update), keep the marker
#   qol_step.sh step "STEPS"      vpad.py steps (e.g. "down a wait:2 shot"); prints the new screenshots
#   qol_step.sh keep FILE...      a setting the test is about to change (an OSD .CFG, a game's cfg): put back at stop
#   qol_step.sh stop              back to the menu core, the game's programs stopped, kept files restored, marker removed
# The marker /tmp/ss1_inuse.qol stays up between steps; stop always removes it. MiSTer_Tools, WindyCityJess
# 2026-12-16. Developed with the assistance of AI.
HERE=$(dirname "$0")
case "$1" in
start)
    grep -qx MENU /tmp/CORENAME || { echo "busy: $(cat /tmp/CORENAME)"; exit 1; }
    if B=$(/media/fat/games/dnk/ss1_busy.sh qol); then echo "busy: $B"; exit 1; fi
    if ps | grep -E 'update_all|downloader|ucf.py|pinedra_setup' | grep -v grep >/dev/null; then echo "update running"; exit 1; fi
    # marker first, then look again (agreed with MiSTer Session 1, 2026-12-17): two sessions that checked and then
    # raised their markers both got through within the same few seconds (05:02, 05:11). Raise ours, wait 5 s, and if
    # another marker or another core is there now, drop ours and back off
    touch /tmp/ss1_inuse.qol /tmp/qol_step.stamp
    sleep 5
    if B=$(/media/fat/games/dnk/ss1_busy.sh qol) || ! grep -qx MENU /tmp/CORENAME; then
        rm -f /tmp/ss1_inuse.qol; echo "busy after marker: ${B:-$(cat /tmp/CORENAME)}"; exit 1
    fi
    echo "load_core $2" > /dev/MiSTer_cmd
    sleep "${3:-30}"
    cat /tmp/CORENAME > /tmp/qol_step.core   # the core this test loaded, for stop
    echo "core: $(cat /tmp/CORENAME)" ;;
step)
    [ -f /tmp/ss1_inuse.qol ] || { echo "not started"; exit 1; }
    touch /tmp/qol_step.last
    # vpad.py's throwaway R3 tap (Main drops a new pad's first press) is Back in some menus (PowerSlave, ECWolf's
    # main menu): STEPS starting "noprime" skip it and spend the first press on L3 instead (2026-12-16)
    case "$2" in
    noprime*) # shellcheck disable=SC2086
              VPAD_NO_PRIME=1 python3 "$HERE/vpad.py" l3*80 wait:0.5 ${2#noprime} ;;
    *)        # shellcheck disable=SC2086
              python3 "$HERE/vpad.py" $2 ;;
    esac
    find /media/fat/screenshots -name '*.png' -newer /tmp/qol_step.last | sort ;;
stop)
    # never without our own marker: a refused start must not load the menu under someone else's run (2026-12-16)
    [ -f /tmp/ss1_inuse.qol ] || { echo "not started: nothing to stop"; exit 1; }
    # another session's marker up now: the core on screen may be its run, so no menu load and no kills (2026-12-17)
    # (markers only: ss1_busy.sh counts any loaded core as busy, and ours is loaded). But when the core on screen is
    # still the one this test loaded, it is ours: stopped as usual, else it is left running with no marker at all and
    # Main_MiSTer writes its OSD settings back over the restored file at the next core change (07:34, 2026-12-17)
    if ! { [ -s /tmp/qol_step.core ] && cmp -s /tmp/qol_step.core /tmp/CORENAME; }; then
        for f in /tmp/ss1_inuse.*; do
            case "$f" in */ss1_inuse.qol|*/ss1_inuse.jess) continue ;; esac
            [ -e "$f" ] || continue
            sh "$HERE/qol_keep.sh" restore; rm -f /tmp/ss1_inuse.qol /tmp/qol_step.core; echo "left alone, marker $f"; exit 0
        done
    fi
    echo "load_core /media/fat/menu.rbf" > /dev/MiSTer_cmd
    sleep 6
    for p in $(ps | grep '/media/fat/games/dnk/' | grep -v grep | awk '{print $1}'); do kill "$p" 2>/dev/null; done
    sleep 2
    grep -qx MENU /tmp/CORENAME || { echo "load_core /media/fat/menu.rbf" > /dev/MiSTer_cmd; sleep 6; }
    sh "$HERE/qol_keep.sh" restore   # every setting kept for the test, back as it was
    rm -f /tmp/ss1_inuse.qol /tmp/qol_step.core
    echo "back: $(cat /tmp/CORENAME)" ;;
keep)
    shift; sh "$HERE/qol_keep.sh" keep "$@" ;;
*) echo "usage: qol_step.sh start MGL [WAIT] | step \"STEPS\" | keep FILE... | stop"; exit 2 ;;
esac
