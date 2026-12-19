#!/bin/sh
# pnd_confirm_pass.sh [first] [last]: every Pinedra entry of the collection once (entries first..last of the list):
# a screenshot 20 s after the load, the pad's A at 28 s and 33 s, a screenshot at 38 s, the pad's Start at 46 s, a
# screenshot at 51 s. Shows where A does not confirm and Start does. Main_MiSTer takes a new pad's first press for
# itself, so the second A is the one that counts. Results in $ATOUR_OUT (default /tmp/atour): NN_1/2/3.png, the pad
# tool's log pad_NN.txt, t.txt. ATOUR_STEPS replaces the pad steps (pad_8bitdo_test.py arguments, times from 6 s
# before the load); T1, T2, T3 and TEND the three screenshots' and the end's seconds after the load (a set that loads
# for a minute). Needs padwatch.py as /tmp/padwatch.py.
# A person at the SS1 comes first: nothing starts while WindyCityJess's file says Yes, another marker (/tmp/ss1_inuse.*)
# exists or the real pad sent an event in the last 20 s, and when a real pad or keyboard sends
# events during an entry the pass ends there and leaves that game running. Test tool, WindyCityJess.
# a shell started over ssh on the SS1 is SCHED_IDLE: the pad tool then slept seconds too long and sent a press and
# its release at the same instant (the "lost" presses of the first two passes), and a screenshot took 25 s
python3 -c "import os,sys; os.sched_setscheduler(int(sys.argv[1]), os.SCHED_OTHER, os.sched_param(0))" $$
first=${1:-1}; last=${2:-999}
# ... and while a game runs the SS1 puts other processes back to SCHED_IDLE (ss1_trim): this loop keeps the script
# and its tools at the normal policy for as long as the script lives
(while kill -0 $$ 2> /dev/null; do for p in $$ $(ps w | grep -e pad_8bitdo_test -e pinedra_shot -e padwatch -e pnd_confirm_pass -e atour2 | grep -v grep | awk '{print $1}'); do
    python3 -c "import os,sys; os.sched_setscheduler(int(sys.argv[1]), os.SCHED_OTHER, os.sched_param(0))" $p 2> /dev/null; done; sleep 1; done) &
O=${ATOUR_OUT:-/tmp/atour}; mkdir -p $O
real() { python3 /tmp/padwatch.py "$1" | awk '/ real events /{n += $NF} END{print n + 0}'; }
# WindyCityJess's file (/tmp/ss1_inuse.jess or /media/fat/ss1_inuse.jess) may always be there: its text says it, "Yes" = WindyCityJess
# is using the SS1, "No" or no file = not (WindyCityJess, 2026-12-16); any other /tmp/ss1_inuse.* file is a session's marker
jess_yes() { for f in ${JESS_FILES:-/tmp/ss1_inuse.jess /media/fat/ss1_inuse.jess}; do [ -f "$f" ] || continue; case "$(head -c 16 "$f" | tr -d ' \t\r\n' | tr 'A-Z' 'a-z')" in yes*) return 0 ;; esac; done; return 1; }
others() { jess_yes && return 0; ls /tmp/ss1_inuse.* 2> /dev/null | grep -v -e pndprof -e "ss1_inuse.jess$" | grep -q .; }
n=0
grep -v "^#" /media/fat/pinedra/cores.d/boomer_shooter_collection.txt | cut -d"|" -f1 > $O/list.txt
while read -r name; do
    [ -n "$name" ] || continue
    n=$((n + 1)); nn=$(printf %02d $n)
    [ $n -ge $first ] && [ $n -le $last ] || continue
    i=0; while [ $i -lt 120 ]; do
        if grep -qx MENU /tmp/CORENAME && ! others && [ "$(real 20)" -le 4 ]; then break; fi
        rm -f /tmp/ss1_inuse.pndprof; sleep 10; i=$((i + 1)); done
    [ $i -lt 120 ] || { echo "stopped at $nn: the SS1 stayed busy" >> $O/t.txt; break; }
    ps | grep -v grep | grep -q -e update_all -e downloader -e ucf.py -e pinedra_setup && { echo "stopped at $nn: an update is running" >> $O/t.txt; break; }
    touch /tmp/ss1_inuse.pndprof
    (python3 /tmp/padwatch.py $((${TEND:-57} + 3)) > $O/watch.txt 2>&1 &)
    (cd /media/fat/games/dnk/jfSW_UT/pinedra && eval "python3 pad_8bitdo_test.py ${ATOUR_STEPS:-\"32500 k130 250\" \"37500 k130 250\" \"50500 start 250\"}" > $O/pad_$nn.txt 2>&1 < /dev/null &)
    sleep 6
    m=$(ls "/media/fat/_Pinedra Collection/_Boomer Shooter Collection/$name.mgl" "/media/fat/_Other/_Pinedra Collection/_Boomer Shooter Collection/$name.mgl" "/media/fat/_Pinedra Collection/$name.mgl" "/media/fat/_Other/_Pinedra Collection/$name.mgl" "/media/fat/_Other/$name.mgl" 2> /dev/null | head -1)
    echo "load_core $m" > /dev/MiSTer_cmd
    # a screenshot stalls the SS1 for a second or two (a press sent meanwhile arrived with no length): the presses
    # are 8 s after a screenshot starts and 5 s before the next one. Times after the load: shots at 20, 38 and 51 s,
    # A at 28 and 33 s, Start at 46 s.
    t0=$(date +%s); at() { d=$(($1 - $(date +%s) + t0)); [ $d -le 0 ] || sleep $d; }
    at ${T1:-20}; python3 /media/fat/pinedra/pinedra_shot.py - $O/${nn}_1.png > /dev/null 2>&1; echo "shot1 $(($(date +%s) - t0))" >> $O/pad_$nn.txt
    at ${T2:-38}; python3 /media/fat/pinedra/pinedra_shot.py - $O/${nn}_2.png > /dev/null 2>&1; echo "shot2 $(($(date +%s) - t0))" >> $O/pad_$nn.txt
    at ${T3:-51}; python3 /media/fat/pinedra/pinedra_shot.py - $O/${nn}_3.png > /dev/null 2>&1; echo "shot3 $(($(date +%s) - t0))" >> $O/pad_$nn.txt
    at ${TEND:-57}
    r=$(awk '/ real events /{n += $NF} END{print n + 0}' $O/watch.txt)
    echo "$nn|$name|$(cat /tmp/CORENAME)|real $r" >> $O/t.txt
    if [ "$r" -gt 20 ]; then   # one or two events are a resting stick moving a step
        echo "stopped at $nn: a person is at the pad ($r events): the game is left running" >> $O/t.txt
        rm -f /tmp/ss1_inuse.pndprof; echo done >> $O/t.txt; exit 0
    fi
    echo "load_core /media/fat/menu.rbf" > /dev/MiSTer_cmd
    j=0; while [ $j -lt 25 ] && ! grep -qx MENU /tmp/CORENAME; do sleep 1; j=$((j + 1)); done; sleep 5
done < $O/list.txt
rm -f /tmp/ss1_inuse.pndprof
echo done >> $O/t.txt
