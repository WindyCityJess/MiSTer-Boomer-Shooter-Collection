#!/bin/bash
. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"   # EDUKE32, SS1_HOST, SCRATCH
# ss1_race_bench.sh's measured race for the Pinedra build (PINEDRA.md): Carmageddon's GL 1.x path on Pinedra
# Collection's core, loaded under the unknown set name p_CarmaTest so that pinedrad starts nothing, and the program
# run by hand. Nothing is installed: an ARM build goes to /tmp/carma-pnd on the MiSTer, or "installed" runs
# /media/fat/games/dnk/Dethrace/pinedra/Dethrace. The MiSTer menu comes back at the end.
#
# usage: games/Carmageddon/build-tools/ss1_pinedra_bench.sh <binary|installed> <label> [fixed|live] [CARMA|SPLAT] [VAR=value ...]
#   fixed     (default) bench.txt, 33 ms of game time a frame, options_full.txt: compare with ss1_race_bench.sh's
#             fixed runs (in this data the car stays on the grid)
#   live      drive.txt in real time with the player's options: the car drives
#   VAR=value e.g. DETHRACE_GL1_FOG=linear, PND_CPU_MHZ=800, DETHRACE_GL1_STATS=0
# Results in $SCRATCH/ss1-pnd-bench/<label>/ (log.txt, pnd_shot.png).
# Only while nobody plays and Update All is not running (WindyCityJess, 2026-12-09): it refuses otherwise.
set -e
BIN=$1; LABEL=${2:?usage: $0 <binary|installed> <label> [fixed|live] [CARMA|SPLAT] [VAR=value ...]}
MODE=${3:-fixed}; GAME=${4:-CARMA}
shift 2; [ $# -gt 0 ] && shift; [ $# -gt 0 ] && shift
HERE="$(cd "$(dirname "$0")/.." && pwd)"   # games/Carmageddon
HOST=root@$SS1_HOST
GAMEDIR=/media/fat/games/dnk/Dethrace
OUT="$SCRATCH/ss1-pnd-bench/$LABEL"
mkdir -p "$OUT"
BUSY='update_all|downloader|ucf\.py|update_all_check_first|pinedra_setup|pinedra_install'
free() { ssh "$HOST" "grep -qx MENU /tmp/CORENAME && ! ls /tmp/ss1_inuse.* >/dev/null 2>&1 && ! ps w | grep -E '$BUSY' | grep -qv grep"; }
free || { echo "the SS1 is busy (not at its menu, an ss1_inuse marker, or Update All running): not now"; exit 1; }
if [ "$MODE" = live ]; then
    SCRIPT=drive.txt; ENV="DETHRACE_OPTIONS_FILE=/tmp/carma-pnd/options.txt"
else
    SCRIPT=bench.txt; ENV="DETHRACE_MISTER_FIXED_STEP=33 DETHRACE_PND_VSYNC=0 DETHRACE_OPTIONS_FILE=/tmp/carma-pnd/options_full.txt"
fi
ssh "$HOST" "rm -rf /tmp/carma-pnd && mkdir -p /tmp/carma-pnd/out"
if [ "$BIN" = installed ]; then
    ssh "$HOST" "cp $GAMEDIR/pinedra/Dethrace /tmp/carma-pnd/bench-bin"
else
    scp -q "$BIN" "$HOST:/tmp/carma-pnd/bench-bin"
fi
scp -q "$HERE/dethrace/bench/$SCRIPT" "$HERE/dethrace/bench/options_full.txt" "$HOST:/tmp/carma-pnd/"
OPT=$GAMEDIR/DATA/OPTIONS.TXT
[ "$GAME" = SPLAT ] && OPT=$GAMEDIR/SPLATPAK/DATA/OPTIONS.TXT
ssh "$HOST" "cp $OPT /tmp/carma-pnd/options.txt"
free || { echo "the SS1 became busy: not now"; exit 1; }   # again, just before loading a core
ssh "$HOST" "touch /tmp/ss1_inuse.carma-bench; chmod +x /tmp/carma-pnd/bench-bin
  echo '<mistergamedescription><rbf>pinedra/config/Pinedra Collection</rbf><setname same_dir=\"1\">p_CarmaTest</setname></mistergamedescription>' > /tmp/carma_test.mgl
  echo load_core /tmp/carma_test.mgl > /dev/MiSTer_cmd; sleep 8
  cd $GAMEDIR && env LD_LIBRARY_PATH=/media/fat/pinedra/lib PND_CPU_MHZ=1000 DETHRACE_PND_GAME=$GAME \
    MISTER_HYBRID_JN='B,Y,A,X,L,Select,R,Start' DETHRACE_MISTER_OUT=/tmp/carma-pnd/out \
    DETHRACE_MISTER_SCRIPT=/tmp/carma-pnd/$SCRIPT PND_STATS=1 DETHRACE_GL1_STATS=300 $ENV $* \
    nice -n -20 taskset 0x03 env -u HOME -u XDG_DATA_HOME timeout 300 /tmp/carma-pnd/bench-bin --dir $GAMEDIR --opengl \
    > /tmp/carma-pnd/out/log.txt 2>&1 &
  P=\$!; sleep 75
  python3 /media/fat/pinedra/pinedra_shot.py - /tmp/carma-pnd/out/pnd_shot.png > /dev/null 2>&1
  wait \$P; echo \"exit \$?\"
  echo load_core /media/fat/menu.rbf > /dev/MiSTer_cmd; sleep 3
  rm -f /tmp/ss1_inuse.carma-bench /tmp/carma_test.mgl"
scp -q "$HOST:/tmp/carma-pnd/out/*" "$OUT/" 2>/dev/null || true
ssh "$HOST" "rm -rf /tmp/carma-pnd"
grep -E "SUMMARY|GLREND|fps \(worst" "$OUT/log.txt" | tail -n 40
echo "results: $OUT"
