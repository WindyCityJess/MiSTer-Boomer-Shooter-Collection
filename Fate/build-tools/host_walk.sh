#!/bin/bash
# Fate on the PC host build: walk forward from the START level's spawn and capture frames on the way (the first door
# question, Jess 2026-12-04). Each run captures one frame (FATE_CAPTURE_FRAME) and exits. usage: fate_host_walk.sh
# <capture frame> <out.ppm> [extra FATE_KEYS entries]. Keys: 0xc8 forward, 0x39 use, 0x1d fire, 0x2a run.
F=$1; OUT=$2; EXTRA=${3:-}
cd /mnt/c/Users/Jess/Desktop/EDUKE32/Fate || exit 1
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
export FATE_KEYS="30:0xc8:1,2000:0xc8:0${EXTRA:+,$EXTRA}"
export FATE_CAPTURE_FRAME=$F FATE_CAPTURE_PATH=$OUT FATE_CAPTURE_EXIT=1
timeout 90 ./build-tools/jffate-host > /tmp/fate_host_$F.log 2>&1
echo "rc=$? frame $F -> $OUT ($(stat -c %s $OUT 2>/dev/null) bytes)"
grep -a "fate: hit\|fate: .*loaded\|rror" /tmp/fate_host_$F.log | head -5
