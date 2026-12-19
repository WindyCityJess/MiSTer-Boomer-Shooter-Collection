#!/bin/sh
# gc_test.sh TAG "SHOT TIMES" [engine arguments]: Gunman Chronicles (Pinedra) once, on the SS1, through its menu entry:
# screenshots at the given seconds after the load (pinedra_shot.py), the frame statistics of the Pinedra runtime
# (PND_STATS=60) and the engine's log, then back to the menu. Results in /tmp/gc/TAG. Engine arguments go to the
# game through a temporary games/dnk/Xash3D_PND/env.sh (e.g. "+map city1a"); an env.sh already there is kept aside and
# put back. Waits while the SS1 is taken (ss1_busy.sh, /tmp or beside this script), up to 20 min.
# Test tool, WindyCityJess, 2026-12-18.
python3 -c "import os,sys; os.sched_setscheduler(int(sys.argv[1]), os.SCHED_OTHER, os.sched_param(0))" $$ 2> /dev/null
TAG=${1:-run}; TIMES=${2:-"20 40 60"}; shift 2 2> /dev/null
ARGS="$*"
O=/tmp/gc/$TAG; rm -rf "$O"; mkdir -p "$O"
B=/media/fat/games/dnk/Xash3D_PND
BUSY=$(dirname "$0")/ss1_busy.sh; [ -f "$BUSY" ] || BUSY=/tmp/ss1_busy.sh
i=0; while PAD_SECONDS=0 sh "$BUSY" gunman > "$O/busy.txt"; do
    i=$((i + 1)); [ $i -lt 120 ] || { echo "the SS1 stayed busy: $(cat "$O/busy.txt")"; exit 1; }; sleep 10; done
touch /tmp/ss1_inuse.gunman
[ -f "$B/env.sh" ] && mv "$B/env.sh" "$B/env.sh.gc_kept"
{ echo "export PND_STATS=60"; [ -n "$ARGS" ] && echo "export XASH_PND_ARGS=\"$ARGS\""; } > "$B/env.sh"
restore() { rm -f "$B/env.sh"; [ -f "$B/env.sh.gc_kept" ] && mv "$B/env.sh.gc_kept" "$B/env.sh"; rm -f /tmp/ss1_inuse.gunman; }
trap 'restore; exit 1' INT TERM
echo "load_core /media/fat/_Other/Gunman Chronicles (Pinedra).mgl" > /dev/MiSTer_cmd
t0=$(date +%s)
# where the game libraries are loaded (a crash prints frames without the base): the last seen is kept
(while [ ! -f "$O/t.txt" ] || ! grep -q "NOT running\|running at the end" "$O/t.txt"; do
    p=$(pgrep -f "$B/xash3d" | head -1)
    [ -n "$p" ] && grep -e gunman_armv7hf -e client_armv7hf -e libxash "/proc/$p/maps" 2> /dev/null | grep "r-xp" > "$O/maps.new" && [ -s "$O/maps.new" ] && mv "$O/maps.new" "$O/maps.txt"
    sleep 2; done) &
for t in $TIMES; do
    d=$((t - $(date +%s) + t0)); [ $d -le 0 ] || sleep $d
    python3 /media/fat/pinedra/pinedra_shot.py - "$O/shot_$t.png" > /dev/null 2>&1
    echo "shot $t at $(($(date +%s) - t0)) s, core $(cat /tmp/CORENAME)" >> "$O/t.txt"
done
cp /tmp/xash3d_pinedra.log "$O/xash3d_pinedra.log" 2> /dev/null
cp "$B/data/engine.log" "$O/engine.log" 2> /dev/null
pgrep -f "$B/xash3d" > /dev/null && echo "running at the end" >> "$O/t.txt" || echo "NOT running at the end" >> "$O/t.txt"
# back to the menu only from our own entry: another session may have loaded its game meanwhile (2026-12-18, 21:33)
if grep -qx "Gunman Chronicles (Pinedra)" /tmp/CORENAME; then
    echo "load_core /media/fat/menu.rbf" > /dev/MiSTer_cmd
    j=0; while [ $j -lt 25 ] && ! grep -qx MENU /tmp/CORENAME; do sleep 1; j=$((j + 1)); done
else
    echo "core at the end: $(cat /tmp/CORENAME) (not ours: left as it is)" >> "$O/t.txt"
fi
restore
echo done >> "$O/t.txt"; cat "$O/t.txt"
