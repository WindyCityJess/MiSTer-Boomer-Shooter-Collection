#!/bin/bash
# run_pc.sh [seconds] [RT_LOG level]: WSL, runs the translated Xbox 360 program on the PC against the unpacked
# package (data/x360) for some seconds and shows the end of its report.
# MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
HERE=$(cd "$(dirname "$0")" && pwd)
GAME=$(cd "$HERE/../.." && pwd)
W=${X360_W:-~/x360recomp}       # X360_W: another work folder (a study build beside the main one)
mkdir -p $W/save
RT_SECONDS=${1:-10} RT_LOG=${2:-0} $W/out/rt "$GAME/data/x360/xex/image.bin" "$GAME/data/x360" $W/save > $W/run.log 2>&1
echo "exit $?; $(wc -l < $W/run.log) lines in ~/x360recomp/run.log"
grep -v "^rt: \[" $W/run.log | tail -${LINES_SHOWN:-40} | cut -c1-200
