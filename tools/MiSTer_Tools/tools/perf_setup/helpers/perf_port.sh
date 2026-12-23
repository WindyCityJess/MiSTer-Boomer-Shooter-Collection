#!/bin/bash
# perf_port.sh <program> [seconds] [menu entry .mgl] [seconds to wait after loading]
#
# On the MiSTer: where a program of the ARM side (a hybrid port, a daemon) and the whole machine spend their
# processor time. Samples all processors with perf for [seconds] (default 20) and prints the time by process, then
# the program by processor, by object and by function.
#   - With a menu entry (.mgl or .rbf) the entry is loaded first, the script waits (default 30 s) and loads the
#     menu again afterwards. That is done only when the menu is the loaded core.
#   - Without one, the program must be running already; nothing is loaded.
# Environment:
#   PERF_SYM=<file>   the same build of the program with its symbol table (same GNU build id): perf takes the
#                     function names from it when the installed program is stripped
#   PERF_IPS=<file>   also write "count address" lines of the program's samples there, for perf_lines.py on a PC
# Needs perf from perf_setup (/media/fat/perf/perf). Writes only its own folder /tmp/perf_helpers.<pid>, which it
# removes, and PERF_IPS. Developed with the assistance of AI.
PROG=$1; SECS=${2:-20}; ENTRY=$3; WAIT=${4:-30}
PERF=/media/fat/perf/perf
[ -n "$PROG" ] || { sed -n '2,17p' "$0"; exit 1; }
[ -x "$PERF" ] || { echo "no $PERF: run perf_setup first"; exit 1; }
W=/tmp/perf_helpers.$$
mkdir -p "$W" || exit 1
export HOME=$W    # perf's build-id cache and config go to the work folder too
LOADED=0
# on every way out (also a closed pipe such as | head, Ctrl-C or a timeout): the work folder goes, and the menu is
# loaded again if this script loaded an entry
trap '[ "$LOADED" = 1 ] && echo "load_core /media/fat/menu.rbf" > /dev/MiSTer_cmd; rm -rf "/tmp/perf_helpers.$$"' EXIT
trap 'exit 1' PIPE INT TERM HUP
menu() { echo "load_core /media/fat/menu.rbf" > /dev/MiSTer_cmd; LOADED=0; sleep 8; }
if [ -n "$ENTRY" ]; then
    [ -f "$ENTRY" ] || { echo "no menu entry $ENTRY"; exit 1; }
    grep -qx MENU /tmp/CORENAME || { echo "the menu is not the loaded core ($(cat /tmp/CORENAME)): nothing loaded"; exit 1; }
    echo "load_core $ENTRY" > /dev/MiSTer_cmd
    LOADED=1
    sleep "$WAIT"
fi
pid=$(pidof "$PROG" | awk '{print $1}')
if [ -z "$pid" ]; then
    echo "$PROG is not running"
    [ -n "$ENTRY" ] && menu
    exit 1
fi
exe=$(readlink "/proc/$pid/exe")
echo "core $(cat /tmp/CORENAME); $PROG pid $pid, $exe ($(md5sum < "$exe" | cut -c1-8)), threads: $(ls "/proc/$pid/task" | wc -l)"
for t in /proc/$pid/task/*; do
    echo "  thread ${t##*/} $(cat "$t/comm") on CPU $(awk '/Cpus_allowed_list/ {print $2}' "$t/status")"
done
# -e cpu-clock: the board's processor counter raises no interrupt, so perf's default event records nothing
"$PERF" record -e cpu-clock -F 999 -a -o "$W/perf.data" -- sleep "$SECS" 2>&1 | grep -E 'Captured|rror'
[ -n "$ENTRY" ] && menu
SYM=
if [ -n "$PERF_SYM" ] && [ -f "$PERF_SYM" ]; then
    # perf looks under --symfs for the program at its own path
    mkdir -p "$W/symfs$(dirname "$exe")" && ln -s "$(readlink -f "$PERF_SYM")" "$W/symfs$exe" && SYM="--symfs $W/symfs"
    echo "function names from $PERF_SYM"
fi
rep() { "$PERF" report -i "$W/perf.data" --stdio "$@" 2>/dev/null | grep -v -e '^$' -e '^#' | cut -c1-120; }
echo "=== whole machine, by process ($SECS s; with two processors 50 % is one processor)"
rep --sort comm | head -n 10
echo "=== $PROG by processor"
# counted from perf script: this perf's report prints nothing for --sort cpu; perf cuts a process name to 15 characters
"$PERF" script -i "$W/perf.data" -F comm,cpu 2>/dev/null |
    awk -v p="${PROG:0:15}" '{n++} $1 == p {c[$2]++} END {for (k in c) printf "  CPU %s %6.2f%%\n", k, 100 * c[k] / n}' | sort
echo "=== $PROG by object"
rep --pid "$pid" --sort dso | head -n 8
echo "=== $PROG by function (share of the whole machine's samples)"
rep --pid "$pid" $SYM --sort dso,symbol | head -n 50
if [ -n "$PERF_IPS" ]; then
    # perf cuts a process name to 15 characters
    "$PERF" script -i "$W/perf.data" -F comm,ip 2>/dev/null |
        awk -v p="${PROG:0:15}" '$1 == p {c[$2]++} END {for (a in c) print c[a], a}' | sort -rn > "$PERF_IPS"
    echo "addresses: $(wc -l < "$PERF_IPS") distinct, $(awk '{s += $1} END {print s + 0}' "$PERF_IPS") samples -> $PERF_IPS"
fi
