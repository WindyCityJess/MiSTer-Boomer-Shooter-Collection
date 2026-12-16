# (KSTEP: the milliseconds between the downs of the walk, default 2000; a game that loads slowly drops faster keys)
# pnd_osd_line_test.sh <env dir> <entry number> <log> <downs to the Game Speed line> : starts the entry, gets into a level with A,
# walks the OSD to Cheats > Game Speed with a virtual keyboard and presses Enter (150 %), then one line down
# (Difficulty) and Enter; prints the bridge's "game status" lines. Test tool.
jess_yes() { for f in ${JESS_FILES:-/tmp/ss1_inuse.jess /media/fat/ss1_inuse.jess}; do [ -f "$f" ] || continue; case "$(head -c 16 "$f" | tr -d ' \t\r\n' | tr 'A-Z' 'a-z')" in yes*) return 0 ;; esac; done; return 1; }
grep -qx MENU /tmp/CORENAME || exit 1; { jess_yes || ls /tmp/ss1_inuse.* 2> /dev/null | grep -v -e pndprof -e 'ss1_inuse.jess$' | grep -q .; } && exit 3   # (pndprof: the caller's own marker; Jess's file by its text)
python3 /tmp/padwatch.py 15 | awk '/ real events /{n += $NF} END{exit n > 4}' || exit 4
E=$1/env.sh; [ -e $E ] && exit 2
echo "export MISTER_HYBRID_PND_LOG=1" > $E; rm -rf /tmp/atourC
n=$4; K='"82000 f12" "85500 down" "88500 enter"'; t=92000; i=0
while [ $i -lt $n ]; do K="$K \"$t down\""; t=$((t + ${KSTEP:-2000})); i=$((i + 1)); done
K="$K \"$t enter\" \"$((t + 2500)) down\" \"$((t + 4000)) enter\" \"$((t + 6500)) f12\""
(eval "python3 /tmp/kbd_test.py $K" > /tmp/kbd.log 2>&1 &)
(i=0; while [ $i -lt 140 ]; do for p in $(ps w | grep kbd_test | grep -v grep | awk '{print $1}'); do python3 -c "import os,sys; os.sched_setscheduler(int(sys.argv[1]), os.SCHED_OTHER, os.sched_param(0))" $p 2> /dev/null; done; sleep 1; i=$((i + 1)); done) &
ATOUR_OUT=/tmp/atourC T1=50 T2=56 T3=118 TEND=122 ATOUR_STEPS='"26000 k133 250" "34000 k130 250" "38000 k130 250" "42000 k130 250" "46000 k130 250"' sh /tmp/pass.sh $2 $2 > /dev/null 2>&1
rm -f $E; grep -a "game status" $3 | uniq | cut -c1-80 | tail -8; cat /tmp/kbd.log | tail -4
