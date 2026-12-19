#!/bin/sh
# Sample where alienres spends its time on the SS1 (gdb against the unstripped binary): N stacks, one a second.
#   ss1_sample.sh [samples] [symbols] [thread]   (run on the SS1 while the game runs; thread 1 = the emulation,
#                                                 "all" = every thread)
N=${1:-20}
SYM=${2:-/tmp/alienres.sym}
T=${3:-1}
PID=$(pidof alienres) || { echo "alienres is not running"; exit 1; }
i=0
while [ $i -lt "$N" ]; do
    if [ "$T" = all ]; then
        gdb -batch -nx -ex "thread apply all bt 3" "$SYM" "$PID" 2>/dev/null | grep "^#0" | sed 's/ (.*) at / at /' | tr '\n' '|'
    else
        gdb -batch -nx -ex "thread $T" -ex "bt 4" "$SYM" "$PID" 2>/dev/null | grep "^#" | head -4 | sed 's/ (.*) at / at /' | tr '\n' '|'
    fi
    echo
    i=$((i + 1))
    sleep 1
done
