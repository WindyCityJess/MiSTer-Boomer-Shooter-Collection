#!/bin/bash
# perf_sched.sh [seconds] [more names]
#
# On the MiSTer: how long processes wait for a processor right now. perf records the scheduler on the whole machine
# for [seconds] (default 12) and prints perf sched latency's lines, longest wait first: runtime, number of
# switches, average and longest wait before running again. Printed: the ten worst, then the MiSTer main program
# (a long wait there is a late controller) and every name matching [more names] (a grep -E pattern, for example
# 'turok|SDLAudio'). Loads nothing: start the game first.
# Needs perf from perf_setup. Writes only its own folder /tmp/perf_helpers.<pid>, which it removes.
# Developed with the assistance of AI.
SECS=${1:-12}; NAMES=${2:-MiSTer}
PERF=/media/fat/perf/perf
[ -x "$PERF" ] || { echo "no $PERF: run perf_setup first"; exit 1; }
W=/tmp/perf_helpers.$$
mkdir -p "$W" || exit 1
export HOME=$W    # perf's build-id cache and config go to the work folder too
trap 'rm -rf "/tmp/perf_helpers.$$"' EXIT       # the work folder goes on every way out,
trap 'exit 1' PIPE INT TERM HUP               # also a closed pipe (| head), Ctrl-C or a timeout
"$PERF" sched record -a -o "$W/sched.data" -- sleep "$SECS" > /dev/null 2>&1
echo "=== core $(cat /tmp/CORENAME), $SECS s"
"$PERF" sched latency -i "$W/sched.data" --sort max 2>/dev/null | cut -c1-150 > "$W/lat.txt"
grep -m 1 'Task' "$W/lat.txt"
echo "--- the ten longest waits"
grep -E '^ +[^ ].*\|.*ms' "$W/lat.txt" | grep -v 'Task' | head -n 10
echo "--- the main program and '$NAMES'"
grep -E "MiSTer|$NAMES" "$W/lat.txt" | head -n 12
