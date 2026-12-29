#!/bin/bash
# Run the PC build (build_c2.sh host) under Xvfb for a number of seconds and
# take screenshots of the X screen (Xvfb -fbdir: its framebuffer as an xwd
# file, converted by xwd2png.py). Mesa's software GL; no sound device.
#
# usage: run_host.sh <renderer gl|software|sdl3gpu> <seconds> <tag> [shot times in s ...]
#   C2_KEYS="12:Return 16:Return 20:Return"   keys pressed at those times (xkeys.py, XTest);
#                                             three Returns from the main menu start the first race
#   C2_BIN=...                                another binary (or a wrapper, e.g. gdb)
#   W=~/carma2-work                           work folder (build_c2.sh)
# Output: $W/shots/<tag>.<t>.png, <tag>.log. The game runs in $W/run (a copy of DATA).
HERE=$(cd "$(dirname "$0")" && pwd)
W=${W:-$HOME/carma2-work}
BIN=${C2_BIN:-$W/build-host/carpocalypse2}
REND=${1:-gl}
SECS=${2:-34}
TAG=${3:-run}
shift 3 2>/dev/null
TIMES=${*:-"10 20 30"}
RUN=$W/run
OUT=$W/shots; mkdir -p "$OUT"
[ -d "$RUN/DATA" ] || { echo "no $RUN/DATA: build_c2.sh data"; exit 1; }
cd "$RUN"
D=:97
FB=$W/fb; rm -rf "$FB"; mkdir -p "$FB"
Xvfb $D -screen 0 640x480x24 -fbdir "$FB" > "$OUT/$TAG.xvfb.log" 2>&1 &
XP=$!
sleep 1
export DISPLAY=$D SDL_AUDIODRIVER=dummy CARPOCALYPSE2_NO_DIALOG=1 C2_RENDERER=$REND LIBGL_ALWAYS_SOFTWARE=1
"$BIN" -NOCUTSCENES > "$OUT/$TAG.log" 2>&1 &
GP=$!
[ -n "$C2_KEYS" ] && python3 -I "$HERE/xkeys.py" $C2_KEYS > "$OUT/$TAG.keys.log" 2>&1 &
T0=$SECONDS
for t in $TIMES; do
    while [ $((SECONDS - T0)) -lt "$t" ] && kill -0 $GP 2>/dev/null; do sleep 0.5; done
    kill -0 $GP 2>/dev/null || { echo "the game ended before t=$t"; break; }
    cp "$FB/Xvfb_screen0" "$OUT/$TAG.$t.xwd" && python3 -I "$HERE/xwd2png.py" "$OUT/$TAG.$t.xwd" "$OUT/$TAG.$t.png"
    rm -f "$OUT/$TAG.$t.xwd"
done
while [ $((SECONDS - T0)) -lt "$SECS" ] && kill -0 $GP 2>/dev/null; do sleep 0.5; done
# the game's SIGTERM handler only asks its menus to quit: SIGKILL ends a run
if kill -0 $GP 2>/dev/null; then echo "running at ${SECS}s: stopped"; kill -9 $GP; else wait $GP; echo "exit code: $?"; fi
pkill -9 -x carpocalypse2 2>/dev/null
kill $XP 2>/dev/null
grep -v TIFFReadDirectory "$OUT/$TAG.log" | tail -15
ls -la "$OUT" | grep " $TAG\."
