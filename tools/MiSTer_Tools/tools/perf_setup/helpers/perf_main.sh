#!/bin/bash
# perf_main.sh [seconds]
#
# On the MiSTer: where the MiSTer main program (it reads the controllers, draws the OSD and talks to the core)
# spends its processor time right now, whatever core is loaded: by object, by function, the callers of the busiest
# kernel paths, and its system calls a second. Default 10 seconds. Loads nothing.
# Needs perf from perf_setup. Writes only its own folder /tmp/perf_helpers.<pid>, which it removes.
# Developed with the assistance of AI.
SECS=${1:-10}
PERF=/media/fat/perf/perf
[ -x "$PERF" ] || { echo "no $PERF: run perf_setup first"; exit 1; }
P=$(pidof MiSTer MiSTer_ConsoleMode | awk '{print $1}')
[ -n "$P" ] || { echo "no MiSTer main program is running"; exit 1; }
W=/tmp/perf_helpers.$$
mkdir -p "$W" || exit 1
export HOME=$W    # perf's build-id cache and config go to the work folder too
trap 'rm -rf "/tmp/perf_helpers.$$"' EXIT       # the work folder goes on every way out,
trap 'exit 1' PIPE INT TERM HUP               # also a closed pipe (| head), Ctrl-C or a timeout
echo "=== core $(cat /tmp/CORENAME): main program pid $P ($(readlink "/proc/$P/exe")), $SECS s"
"$PERF" record -e cpu-clock -F 999 -g -o "$W/perf.data" -p "$P" -- sleep "$SECS" 2>&1 | grep -E 'Captured|rror'
rep() { "$PERF" report -i "$W/perf.data" --stdio --no-children "$@" 2>/dev/null | grep -v -e '^$' -e '^#' | sed 's/[ -]*$//'; }
echo "--- by object"
rep --sort dso -g none | head -n 8
echo "--- by function"
rep --sort dso,symbol -g none | head -n 40
echo "--- callers of the busiest paths"
rep --sort symbol -g caller,0.5,callee --max-stack 12 | head -n 70
echo "--- system calls (5 s)"
"$PERF" stat -e raw_syscalls:sys_enter -p "$P" -- sleep 5 2>&1 | grep -E 'sys_enter|elapsed|rror|not'
