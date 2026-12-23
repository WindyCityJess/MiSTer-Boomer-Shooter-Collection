#!/bin/bash
# perf_forks.sh [seconds]
#
# On the MiSTer, read only: which background scripts start programs, and what that costs. A shell script that
# starts `cat`, `grep` or `find` in a loop can take a quarter of a processor without showing in `top`, because each
# of those programs lives for a few milliseconds. perf records every new process (fork) and every program start
# (exec) on the whole machine for [seconds] (default 120), with clock samples for the processor time;
# perf_forks.py (next to this script) sums them by the long-lived process they come from.
# Needs perf from perf_setup and python3. Writes only its own folder /tmp/perf_helpers.<pid>, which it removes.
# Developed with the assistance of AI.
SECS=${1:-120}
PERF=/media/fat/perf/perf
HERE=$(dirname "$(readlink -f "$0")")
[ -x "$PERF" ] || { echo "no $PERF: run perf_setup first"; exit 1; }
[ -f "$HERE/perf_forks.py" ] || { echo "perf_forks.py is not next to this script"; exit 1; }
W=/tmp/perf_helpers.$$
mkdir -p "$W" || exit 1
export HOME=$W    # perf's build-id cache and config go to the work folder too
trap 'rm -rf "/tmp/perf_helpers.$$"' EXIT       # the work folder goes on every way out,
trap 'exit 1' PIPE INT TERM HUP               # also a closed pipe (| head), Ctrl-C or a timeout
ps -eo pid,ppid,args > "$W/ps_before.txt"
"$PERF" record -e sched:sched_process_fork -e sched:sched_process_exec -e cpu-clock -F 499 -a -o "$W/perf.data" -- sleep "$SECS" 2>&1 | grep -E 'Captured|rror'
ps -eo pid,ppid,args > "$W/ps_after.txt"
"$PERF" script -i "$W/perf.data" -F comm,pid,tid,time,event,trace 2>/dev/null > "$W/script.txt"
echo "events: $(wc -l < "$W/script.txt")"
python3 -B "$HERE/perf_forks.py" "$W/script.txt" "$W/ps_before.txt" "$W/ps_after.txt" "$SECS"
