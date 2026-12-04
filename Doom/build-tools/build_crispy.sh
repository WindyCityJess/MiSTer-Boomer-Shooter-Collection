#!/bin/bash
# Crispy Doom (Doom, Heretic, Hexen, Strife) for the MiSTer, in WSL: the MiSTer patches on Danik's tree, then
# the cmake build tree made from CrispyDoom_MiSTer/build.sh's settings (hybrid/toolchain/mister.cmake, the
# static SDL2 with the hybrid drivers). -> ~/ionfury/third/CrispyDoom_MiSTer/build/mister/src/crispy-{doom,heretic,hexen,strife}
set -e
W=~/ionfury; R=$W/third/CrispyDoom_MiSTer/crispydoom; B=$W/third/CrispyDoom_MiSTer/build/mister
export PATH=$W/bin:$PATH
P=/mnt/c/Users/Jess/Desktop/EDUKE32/Doom/build-tools
python3 $P/patch_doomdpad.py $R
python3 $P/patch_menuquit.py $R          # End Game / Quit gone from the menu of a running game (2026-12-02)
python3 $P/patch_quicksave_pad.py $R     # Start + L3 / R3 quick save and load (2026-12-03)
python3 $P/patch_doomjump.py $R          # L3 jumps in Doom (2026-12-04)
# the games only: the tools (mus2mid, midiread, crispy-server) do not link against the MiSTer code
cmake --build $B -j"$(nproc)" --target crispy-doom crispy-heretic crispy-hexen crispy-strife > ~/build_crispy.log 2>&1 || { grep -n "error" ~/build_crispy.log | head -20; exit 1; }
ls -la $B/src/crispy-doom $B/src/crispy-heretic $B/src/crispy-hexen $B/src/crispy-strife
