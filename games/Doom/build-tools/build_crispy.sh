#!/bin/bash
. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"   # EDUKE32, SS1_HOST, SCRATCH, WINHOME
# Crispy Doom (Doom, Heretic, Hexen, Strife) for the MiSTer, in WSL: the MiSTer patches on Danik's tree, then
# the cmake build tree made from CrispyDoom_MiSTer/build.sh's settings (hybrid/toolchain/mister.cmake, the
# static SDL2 with the hybrid drivers). -> ~/ionfury/third/CrispyDoom_MiSTer/build/mister/src/crispy-{doom,heretic,hexen,strife}
set -e
W=~/ionfury; R=$W/third/CrispyDoom_MiSTer/crispydoom; B=$W/third/CrispyDoom_MiSTer/build/mister
export PATH=$W/bin:$PATH
P=$EDUKE32/games/Doom/build-tools
python3 $EDUKE32/tools/patch_paddle_quicksave.py --strip crispy $R || exit 1   # out first: the older patches below check their own text whole (2026-12-08)
python3 $P/patch_crispy_port.py $R || exit 1   # Freedoom in the game list, the library's Rumble line (hand edits until 2026-12-16)
python3 $P/patch_doomdpad.py $R
python3 $P/patch_menuquit.py $R          # End Game / Quit gone from the menu of a running game (2026-12-02)
python3 $P/patch_quicksave_pad.py $R     # Start + L3 / R3 quick save and load (2026-12-03)
python3 $P/patch_doomjump.py $R          # L3 jumps in Doom (2026-12-04)
python3 $P/patch_doompad_house.py $R     # Doom: the ports' house layout, A jumps, L2 runs, L3 always-run (2026-12-08)
python3 $P/patch_doomrumble.py $R        # stronger rumble (2026-12-08)
python3 $P/patch_doomr3.py $R            # Doom: R3 alone centers the view (2026-12-08)
python3 $P/patch_doomsticks.py $R        # R. / L. Stick Sensitivity, the collection's lines (2026-12-14)
python3 $P/patch_doomspeed.py $R         # Game Speed line on the OSD Cheats page (2026-12-15)
python3 $P/patch_crispy_heretic.py $R || exit 1   # Crispy Doom's Crispness features Heretic lacked (2026-12-16)
python3 $P/patch_crispy_hexen.py $R || exit 1     # ... and Hexen lacked (2026-12-16)
python3 $P/patch_crispy_strife.py $R || exit 1    # ... and Strife lacked (2026-12-16)
python3 $EDUKE32/tools/patch_paddle_quicksave.py crispy $R || exit 1   # L4 / R4 quick save and load (2026-12-08)
# the games only: the tools (mus2mid, midiread, crispy-server) do not link against the MiSTer code
cmake --build $B -j"$(nproc)" --target crispy-doom crispy-heretic crispy-hexen crispy-strife > ~/build_crispy.log 2>&1 || { grep -n "error" ~/build_crispy.log | head -20; exit 1; }
ls -la $B/src/crispy-doom $B/src/crispy-heretic $B/src/crispy-hexen $B/src/crispy-strife
