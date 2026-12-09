#!/bin/bash
# The scripted benchmark race (bench/bench.txt: Carmageddon's first race from the menus, a fixed
# 33 ms of game time per frame, full detail, so every run draws the same frames) on the PC, headless.
# In WSL. usage: host_bench.sh <host binary> <outdir> [cg] [VAR=value ...]
#   cg        under callgrind, counting only the race (the script's prof_on / prof_off)
#   DATA      the folder with the game's DATA (default ~/dethrace-data; never in the repository);
#             DATA=~/dethrace-data/SPLATPAK for the Splat Pack
#   CRC=1     a checksum of every frame to <outdir>/framecrc.txt, its MD5 printed
#   PENTPRIM_SIM=1  instruction counts of the race (one thread, or how two would share it)
#   DETHRACE_MISTER_RENDER_THREAD=0  one thread, as the 20261028 release
# The game writes its options into the data folder: give it a copy, not the only one.
SRC=${SRC:-$HOME/dethrace-mister}
BIN=$1; OUT=$2; MODE=$3
shift $(( $# < 3 ? $# : 3 ))
DATA=${DATA:-$HOME/dethrace-data}
mkdir -p "$OUT"
PRE=()
[ "$MODE" = cg ] && PRE=(valgrind --tool=callgrind --instr-atstart=no --dump-instr=yes --callgrind-out-file="$OUT/cg.out")
cd "$DATA" || exit 1
env DETHRACE_MISTER_HEADLESS=1 DETHRACE_MISTER_OUT="$OUT" DETHRACE_MISTER_SCRIPT="$SRC/bench/bench.txt" \
    DETHRACE_OPTIONS_FILE="$SRC/bench/options_full.txt" DETHRACE_MISTER_FIXED_STEP=33 ${CRC:+DETHRACE_MISTER_FRAMECRC=1} "$@" \
    "${PRE[@]}" "$BIN" --dir "$DATA" > "$OUT/log.txt" 2>&1
grep -E "^sim|SUMMARY|drawing on" "$OUT/log.txt"
[ -n "$CRC" ] && echo "frames $(grep -c . "$OUT/framecrc.txt"), checksum $(md5sum < "$OUT/framecrc.txt" | cut -c1-32)"
[ "$MODE" = cg ] && callgrind_annotate "$OUT/cg.out" | sed -n 21,45p
exit 0
