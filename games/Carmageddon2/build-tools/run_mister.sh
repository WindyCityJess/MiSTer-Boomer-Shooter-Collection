#!/bin/bash
# Run a PC build of the MiSTer platform (build_c2.sh mister-host or mister-gl1) under Xvfb with Mesa's software
# OpenGL, driven by an input script (carpocalypse2/src/carma2/platform/mister/mister_input.c, load_script), and
# turn its screenshots (PPM, by glReadPixels) into PNG.
#
# usage: run_mister.sh <build folder name> <seconds at most> <tag> <script file>
#   e.g. run_mister.sh build-mister-gl1 70 gl1 games/Carmageddon2/build-tools/tests/race.txt
# Output: $W/shots/<tag>/shot_NNNN.png and log.txt. The game runs in $W/run (a copy of DATA; build_c2.sh data).
# C2_RUN_ENV="NAME=value ..." adds to the game's environment; C2_WRAP=gdb runs it in gdb (a backtrace on a crash).
HERE=$(cd "$(dirname "$0")" && pwd)
W=${W:-$HOME/carma2-work}
BIN=$W/${1:-build-mister-gl1}/carpocalypse2
SECS=${2:-60}
TAG=${3:-run}
SCRIPT=${4:-$HERE/tests/race.txt}
OUT=$W/shots/$TAG
[ -x "$BIN" ] || { echo "no $BIN"; exit 1; }
[ -d "$W/run/DATA" ] || { echo "no $W/run/DATA: build_c2.sh data"; exit 1; }
rm -rf "$OUT"; mkdir -p "$OUT"
cp "$SCRIPT" "$OUT/script.txt"
cd "$W/run"
D=:98
Xvfb $D -screen 0 640x480x24 > "$OUT/xvfb.log" 2>&1 &
XP=$!
sleep 1
export DISPLAY=$D LIBGL_ALWAYS_SOFTWARE=1 SDL_AUDIODRIVER=dummy
export C2_MISTER_SCRIPT=$OUT/script.txt C2_MISTER_OUT=$OUT C2_MISTER_STATS=1 C2_MISTER_VSYNC=0
[ -n "$C2_RUN_ENV" ] && export $C2_RUN_ENV
if [ "$C2_WRAP" = gdb ]; then
    gdb -q -batch -ex "handle SIGPIPE nostop noprint" -ex "handle SIGTERM nostop print pass" -ex "handle SIGALRM nostop print pass" \
        -ex run -ex "bt 20" --args "$BIN" -NOCUTSCENES > "$OUT/log.txt" 2>&1 &
else
    "$BIN" -NOCUTSCENES > "$OUT/log.txt" 2>&1 &
fi
GP=$!
T0=$SECONDS
while [ $((SECONDS - T0)) -lt "$SECS" ] && kill -0 $GP 2>/dev/null; do sleep 0.5; done
# in gdb: SIGINT stops the game there, and gdb goes on to print where it was (a hang's backtrace)
if [ "$C2_WRAP" = gdb ] && kill -0 $GP 2>/dev/null; then pkill -INT -x carpocalypse2; sleep 4; fi
if kill -0 $GP 2>/dev/null; then echo "running at ${SECS}s: stopped (SIGKILL)"; kill -9 $GP; pkill -9 -x carpocalypse2; else wait $GP; echo "the game ended by itself after $((SECONDS - T0)) s, exit code $?"; fi
kill $XP 2>/dev/null
for f in "$OUT"/shot_*.ppm; do
    [ -f "$f" ] && python3 -I "$HERE/ppm2png.py" "$f" "${f%.ppm}.png" && rm -f "$f"
done
grep -vE "TIFFReadDirectory|^\[(New )?Thread|^\[Thread" "$OUT/log.txt" | grep -E "^mister:|GLREND|glrend|NOT_IMPLEMENTED|rror|SIG|#[0-9]+ |Fatal|FATAL" | head -${LOG_LINES:-40}
ls "$OUT" | tr '\n' ' '; echo
