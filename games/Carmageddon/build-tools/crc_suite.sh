#!/bin/bash
# Picture checksums of the benchmark race, the render thread against one thread: Carmageddon
# (320x200 and 320x240) and the Splat Pack. Every pair must be the same.
# usage: crc_suite.sh <host binary> <outdir>        (WSL; DATA as in host_bench.sh)
HERE="$(cd "$(dirname "$0")" && pwd)"
BIN=$1; OUT=$2
DATA0=${DATA:-$HOME/dethrace-data}
mkdir -p "$OUT"
run() { # name data env...
    local name=$1 data=$2; shift 2
    DATA=$data CRC=1 "$HERE/host_bench.sh" "$BIN" "$OUT/$name" "" "$@" > /dev/null
    printf "%-20s %s %s\n" "$name" "$(md5sum < "$OUT/$name/framecrc.txt" | cut -c1-32)" "$(grep -c . "$OUT/$name/framecrc.txt")"
}
run carma-1thread "$DATA0" DETHRACE_MISTER_RENDER_THREAD=0
run carma-2threads "$DATA0"
run carma-240-1thread "$DATA0" DETHRACE_MISTER_RENDER_THREAD=0 DETHRACE_MISTER_240=1
run carma-240-2threads "$DATA0" DETHRACE_MISTER_240=1
run splat-1thread "$DATA0/SPLATPAK" DETHRACE_MISTER_RENDER_THREAD=0
run splat-2threads "$DATA0/SPLATPAK"
