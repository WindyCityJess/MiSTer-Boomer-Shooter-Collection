#!/bin/bash
# L4 / R4 quick save and quick load, tested on the MiSTer without a person at the pad (WindyCityJess, written with
# AI assistance, 2026-12-08). For each game, twice (once for L4, once for R4): its launch line gets "start in level
# 1" arguments for this run only (the launcher is copied back afterwards), the game is loaded through its menu
# entry, fakepad.py presses the button, and a screenshot is taken 1.5 s later. The first quick save or load of a
# session opens the game's save / load menu (no slot picked yet), so the screenshot is the evidence: a save or load
# menu, or the game's "saved" / "loaded" message. No slot is confirmed. The set folder's small files are backed up
# first and any the run changed are put back, so a quick save can't overwrite a real one.
#   usage (on the MiSTer, at the menu): bash test_paddles.sh [game ...]     games: see TESTS below
# Needs fakepad.py next to this script. Prints the screenshot of each step; leaves the MiSTer at its menu.
cd "$(dirname "$0")"
D=/media/fat/games/dnk
# name | .mgl in /media/fat/_Other | set folder | program | extra arguments (start in a level)
TESTS=(
  "doom|dnk-Freedoom - Phase 1.mgl|CrispyDoom|CrispyDoom|-warp 1 1 -skill 2"
  "wolf3d|dnk-Wolfenstein 3D.mgl|ECWolf|ECWolf|--tedlevel MAP01 --skill 1"
  "corridor7|dnk-Corridor 7.mgl|ECWolf_CORR7|ec7wolf|--tedlevel MAP01 --skill 1"
  "duke|dnk-Duke Nukem 3D.mgl|EDuke32|EDuke32|-map E1L1.MAP -s2"
  "sw|dnk-Shadow Warrior.mgl|jfSW|jfSW|-map '\$BULLET.MAP' -s0"
)
grep -qx MENU /tmp/CORENAME || { echo "the MiSTer is not at its menu: $(cat /tmp/CORENAME)"; exit 1; }
touch /tmp/ss1_inuse.paddletest
L=; SET=
restore() {
  [ -n "$L" ] && [ -f /tmp/paddletest_launch.bak ] && cp -f /tmp/paddletest_launch.bak "$L"
  if [ -n "$SET" ] && [ -f /tmp/paddletest_set.tar ]; then   # files the run changed or added: back as they were
    find "$D/$SET" -newer /tmp/paddletest.mark -type f ! -name '*.log' | while read -r f; do
      if tar -tf /tmp/paddletest_set.tar "${f#/}" > /dev/null 2>&1; then tar -xf /tmp/paddletest_set.tar -C / "${f#/}"; echo "  put back ${f#$D/}"
      else rm -f "$f"; echo "  removed new ${f#$D/}"; fi
    done
  fi
  rm -f /tmp/paddletest_launch.bak /tmp/paddletest_set.tar
}
trap 'restore; echo "load_core /media/fat/menu.rbf" > /dev/MiSTer_cmd; rm -f /tmp/ss1_inuse.paddletest' EXIT
shot() {   # take a screenshot, print its path
  local before; before=$(ls -t /media/fat/screenshots/*/*.png 2>/dev/null | head -1)
  echo screenshot > /dev/MiSTer_cmd; sleep 3
  local after; after=$(ls -t /media/fat/screenshots/*/*.png 2>/dev/null | head -1)
  [ "$after" != "$before" ] && echo "$after" || echo "(no screenshot)"
}
for row in "${TESTS[@]}"; do
  IFS='|' read -r name mgl set prog args <<< "$row"
  [ $# -gt 0 ] && [[ " $* " != *" $name "* ]] && continue
  for button in ${BUTTONS:-l4 r4}; do   # BUTTONS="l4+r4": L4, then R4 in the same run (a game that saves at once)
    L=$D/$set/danik_hybrid_launch.sh; SET=$set
    if [ ! -f "/media/fat/_Other/$mgl" ] || [ ! -f "$L" ]; then echo "SKIP $name: no '$mgl' or launcher"; L=; SET=; break; fi
    cp -p "$L" /tmp/paddletest_launch.bak
    (cd / && find "${D#/}/$set" -type f -size -4096k ! -name '*.log' | tar -cf /tmp/paddletest_set.tar -T - 2>/dev/null)
    touch /tmp/paddletest.mark
    sed -i "s#\"\$GAMEDIR/$prog\"\\( [^>]*\\)\\? >> \"\$RUNLOG\"#\"\$GAMEDIR/$prog\"\\1 $args >> \"\$RUNLOG\"#" "$L"
    grep -q -- "$args" "$L" || { echo "SKIP $name: launch line not found"; restore; L=; SET=; break; }
    echo "load_core /media/fat/_Other/$mgl" > /dev/MiSTer_cmd
    sleep ${START_WAIT:-30}   # START_WAIT: seconds from loading to the press (a level with enemies close by: less)
    if ! pidof "$prog" > /dev/null; then echo "FAIL $name $button: $prog not running after ${START_WAIT:-30} s"
    else
      steps="$button:400"; [ "$button" = "l4+r4" ] && steps="l4:400 wait:3000 r4:400"
      python3 fakepad.py wait:4000 $steps wait:1500 > /dev/null &
      sleep $( [ "$button" = "l4+r4" ] && echo 9.3 || echo 5.9 ); s=$(shot); wait
      echo "$name $button: $(pidof "$prog" > /dev/null && echo running || echo STOPPED); screenshot $s"
    fi
    echo "load_core /media/fat/menu.rbf" > /dev/MiSTer_cmd; sleep 10
    restore; L=; SET=
  done
done
