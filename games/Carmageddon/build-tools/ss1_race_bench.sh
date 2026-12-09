#!/bin/bash
. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"   # EDUKE32, SS1_HOST, SCRATCH, WINHOME
# A measured race of Carmageddon (or the Splat Pack) on the SS1, with no hands
# on the controller: the game plays a scripted race (DETHRACE_MISTER_SCRIPT)
# on the loaded Dethrace core, both CPUs as the launcher gives them, and prints
# its frame times. Nothing is installed: the program goes to /tmp/dethrace-bench
# on the MiSTer, the game's data stays where it is, and the MiSTer menu comes
# back at the end. Danik's tools/hwbench.sh, for the SS1's folders.
#
# usage: games/Carmageddon/build-tools/ss1_race_bench.sh <binary> <label> [fixed|live] [CARMA|SPLAT] [VAR=value ...]
#   <binary>  an ARM build (build/mister-wsl/Dethrace), or "installed" for the
#             one in /media/fat/games/dnk/Dethrace/
#   fixed     (default) 33 ms of game time per frame, full detail, sound off:
#             the same frames every run, comparable to about 1% (ms per frame)
#   live      a race in real time with sound and the 60 fps limiter, frames
#             per second every 2 seconds (bench/drive.txt)
#   VAR=value e.g. DETHRACE_MISTER_RENDER_THREAD=0 (draw on CPU0 only, as the
#             20261028 release), DETHRACE_MISTER_240=1, PENTPRIM_FPGA_STATS=1
# Results in $SCRATCH/ss1-bench/<label>/ (log.txt, framecrc.txt, screenshots).
# Only while nobody plays: it refuses unless the MiSTer is at its menu.
set -e
BIN=$1; LABEL=${2:?usage: $0 <binary|installed> <label> [fixed|live] [CARMA|SPLAT] [VAR=value ...]}
MODE=${3:-fixed}; GAME=${4:-CARMA}
shift 2; [ $# -gt 0 ] && shift; [ $# -gt 0 ] && shift
HERE="$(cd "$(dirname "$0")/.." && pwd)"   # games/Carmageddon
SRC="$HERE/dethrace"
HOST=root@$SS1_HOST
GAMEDIR=/media/fat/games/dnk/Dethrace
RBF=$(ssh "$HOST" "ls /media/fat/_Other/dnk/dnk-Dethrace_*.rbf | tail -n 1")
OUT="$SCRATCH/ss1-bench/$LABEL"
mkdir -p "$OUT"
# the game picks Carmageddon or the Splat Pack (its SPLATPAK/ folder) by the set name, as from its menu entry
DIR=$GAMEDIR
if [ "$MODE" = live ]; then
    SCRIPT=drive.txt
    # the player's own settings, as a copy (what the game writes stays in /tmp)
    ENV="MISTER_HYBRID_PACE=1 DETHRACE_OPTIONS_FILE=/tmp/dethrace-bench/options.txt"
else
    SCRIPT=bench.txt
    ENV="DETHRACE_MISTER_FIXED_STEP=33 DETHRACE_OPTIONS_FILE=/tmp/dethrace-bench/options_full.txt DETHRACE_MISTER_FRAMECRC=1"
fi
ssh "$HOST" "grep -qx MENU /tmp/CORENAME" || { echo "the SS1 is not at its menu (someone is playing?): not now"; exit 1; }
ssh "$HOST" "rm -rf /tmp/dethrace-bench && mkdir -p /tmp/dethrace-bench/out"
if [ "$BIN" = installed ]; then
    ssh "$HOST" "cp $GAMEDIR/Dethrace /tmp/dethrace-bench/bench-bin"
else
    scp -q "$BIN" "$HOST:/tmp/dethrace-bench/bench-bin"
fi
scp -q "$SRC/bench/$SCRIPT" "$SRC/bench/options_full.txt" "$HOST:/tmp/dethrace-bench/"
OPT=$GAMEDIR/DATA/OPTIONS.TXT
[ "$GAME" = SPLAT ] && OPT=$GAMEDIR/SPLATPAK/DATA/OPTIONS.TXT
ssh "$HOST" "cp $OPT /tmp/dethrace-bench/options.txt"
ssh "$HOST" "chmod +x /tmp/dethrace-bench/bench-bin; touch /tmp/dethrace_nolaunch
  echo load_core $RBF > /dev/MiSTer_cmd; sleep 6
  cd $DIR && (env -u HOME -u XDG_DATA_HOME MISTER_HYBRID_CORE=Dethrace MISTER_HYBRID_SET=Dethrace_$GAME DETHRACE_MISTER_OUT=/tmp/dethrace-bench/out \
    DETHRACE_MISTER_SCRIPT=/tmp/dethrace-bench/$SCRIPT $ENV $* \
    nice -n -20 taskset 0x03 /tmp/dethrace-bench/bench-bin --dir $DIR > /tmp/dethrace-bench/out/log.txt 2>&1 &)
  sleep 2; P=\$(pidof bench-bin)
  while [ -n \"\$P\" ] && [ -d /proc/\$P ]; do
    for t in /proc/\$P/task/*; do awk '{print \$2, \$14, \$15, \$39}' \$t/stat; done > /tmp/dethrace-bench/out/threads.new 2>/dev/null && mv /tmp/dethrace-bench/out/threads.new /tmp/dethrace-bench/out/threads.txt
    sleep 1
  done
  rm -f /tmp/dethrace_nolaunch; echo load_core /media/fat/menu.rbf > /dev/MiSTer_cmd"
scp -q "$HOST:/tmp/dethrace-bench/out/*" "$OUT/" 2>/dev/null || true
ssh "$HOST" "rm -rf /tmp/dethrace-bench"
grep -E "SUMMARY|drawing on|frames to the core|fps \(worst" "$OUT/log.txt" | tail -n 40
[ -f "$OUT/framecrc.txt" ] && echo "picture checksum of the run: $(md5sum < "$OUT/framecrc.txt" | cut -c1-32)"
echo "threads (name, user ticks, system ticks, cpu):"; cat "$OUT/threads.txt" 2>/dev/null
