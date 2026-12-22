#!/bin/sh
# hyb_sweep.sh [seconds per port]: every hybrid port's menu entry (/media/fat/_Other/dnk-*.mgl, not Unreal Tournament)
# started for a while at its title / attract mode, then back to the menu; the pace lines its log got ("mister: 300
# frames to the core: ... later N") are summed. Result lines in /tmp/hyb_sweep.txt:
#   entry | set | started 1/0 | pace lines | frames | late | worst late of 300 | clock kHz
# Runs only when the SS1 is at the menu and free; own marker /tmp/ss1_inuse.asbench; stops if another session's
# marker or Jess's file shows up between two ports.
SECS=${1:-45}
OUT=/tmp/hyb_sweep.txt
M=/tmp/ss1_inuse.asbench
grep -qx MENU /tmp/CORENAME || { echo "NOT RUN: not at MENU"; exit 2; }
/media/fat/games/dnk/ss1_busy.sh asbench; [ $? -eq 1 ] || { echo "NOT RUN: busy"; exit 3; }
if ps | grep -E 'update_all|downloader|ucf\.py|pinedra_setup' | grep -v grep; then echo "NOT RUN: updater"; exit 4; fi
touch $M; sleep 4
PAD_SECONDS=0 /media/fat/games/dnk/ss1_busy.sh asbench; [ $? -eq 1 ] || { rm -f $M; echo "NOT RUN: taken"; exit 3; }
trap 'echo "load_core /media/fat/menu.rbf" > /dev/MiSTer_cmd; sleep 6; rm -f $M' EXIT INT TERM
: > $OUT
for f in /media/fat/_Other/dnk-*.mgl; do
    name=$(basename "$f" .mgl | sed 's/^dnk-//')
    case "$name" in "Unreal Tournament"|"MIDI Player") continue;; esac
    set=$(grep -o '<setname[^<]*<' "$f" | sed 's/<setname[^>]*>//; s/<//')
    PAD_SECONDS=0 /media/fat/games/dnk/ss1_busy.sh asbench; [ $? -eq 1 ] || { echo "STOPPED before $name: the SS1 is wanted" >> $OUT; break; }
    if ps | grep -E 'update_all|downloader|ucf\.py|pinedra_setup' | grep -v grep > /dev/null; then echo "STOPPED before $name: updater" >> $OUT; break; fi
    touch /tmp/hyb_mark
    echo "load_core $f" > /dev/MiSTer_cmd
    sleep 12
    core=$(cat /tmp/CORENAME)
    sleep $SECS
    khz=$(cat /sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_cur_freq)
    procs=$(ps | grep -c '/media/fat/games/dnk/' )
    echo "load_core /media/fat/menu.rbf" > /dev/MiSTer_cmd
    sleep 9
    log=$(find /media/fat/logs/dnk -name '*.log' -newer /tmp/hyb_mark 2>/dev/null | grep -v prev | head -3 | tr '\n' ' ')
    started=0; [ -n "$log" ] && started=1
    stats=$(cat $log 2>/dev/null | grep 'frames to the core' | sed 's/.*later \([0-9]*\).*/\1/' | awk '{n++; s+=$1; if ($1>m) m=$1} END {printf "%d | %d | %d | %d", n, n*300, s, m}')
    echo "$name | ${set:-none} | core $core | $started | ${stats:-0 | 0 | 0 | 0} | $khz | $(echo $log | sed 's#/media/fat/logs/dnk/##g')" >> $OUT
done
echo "DONE $(date)" >> $OUT
