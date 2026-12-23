. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"   # EDUKE32, SS1_HOST, SCRATCH, WINHOME
S=$SCRATCH
E=$EDUKE32   # the repo: the tier-2 files live in each game's build-tools (the scratchpad of a session is gone, 2026-12-04)
export PATH=~/ionfury/bin:$PATH
T=~/ionfury/tier2/jftekwar
cp "$E/games/TekWar/build-tools/CMakeLists.txt" $T/; cp "$E/games/TekWar/build-tools/mister_port.c" "$E/games/TekWar/build-tools/mister_port.h" $T/src/
grep -n "^#include \"tekwar.h\"" $T/src/tekgame.c | head -2
python3 "$E/games/TekWar/build-tools/patch_tekwar.py" $T || exit 1
python3 "$E/shared/jf-mister-tools/patch_nointro.py" $T jftekwar || exit 1
python3 "$E/games/TekWar/build-tools/patch_teksmk.py" $T || exit 1
python3 "$E/games/TekWar/build-tools/patch_tekhelp.py" $T || exit 1   # Options > HELP + the RTCM help pages (2026-12-04)
python3 "$EDUKE32/games/Witchaven/build-tools/misterpad/unpatch_misterpad.py" $T/jfbuild || exit 1
python3 "$EDUKE32/games/Witchaven/build-tools/misterpad/unpatch_padnames.py" $T src/tekgame.c || exit 1
ls $T/libsmacker/
echo "== MH_GameFound"; grep -n -A14 "^int MH_GameFound" ~/ionfury/EDuke32_MiSTer/hybrid/hps/mister_games.c | head -24
python3 "$EDUKE32/games/Witchaven/build-tools/patch_dpadstrafe.py" $T/jfbuild || exit 1
python3 "$EDUKE32/games/Witchaven/build-tools/patch_dpadstrafe_game.py" $T tekwar || exit 1
python3 "$EDUKE32/games/Witchaven/build-tools/patch_stickdpad.py" $T tekwar || exit 1   # the left stick is not the d-pad in play (2026-12-02)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_padads.py" $T || exit 1   # R3: aim down the barrel (2026-12-04)
python3 "$EDUKE32/shared/jf-mister-tools/patch_sticksens.py" $T/jfbuild || exit 1   # the L. / R. Stick Sensitivity lines (QOL C13, 2026-12-17)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_r3center_jf.py" $T || exit 1   # R3 centers the view, L3 + R3 aim down the barrel (2026-12-14)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_l3run_jf.py" $T || exit 1   # L3 toggles running (2026-12-14)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_padtriggers.py" $T || exit 1   # R2 fires like R (2026-12-04)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_padtriggerl.py" $T || exit 1   # L2 as a pad bit / key (2026-12-04)
python3 "$EDUKE32/games/TekWar/build-tools/patch_tektriggerl.py" $T || exit 1   # L2 crouches (2026-12-04)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_tier2crosshair.py" $T tekwar || exit 1   # the cross where the shot lands (2026-12-04)
python3 "$EDUKE32/games/TekWar/build-tools/patch_tekquicksave.py" $T || exit 1   # L4 quick save, R4 quick load (2026-12-16)
python3 "$EDUKE32/games/TekWar/build-tools/patch_tekstats.py" $T || exit 1   # the level's kills on the map (QOL.txt, 2026-12-16)
python3 "$EDUKE32/games/TekWar/build-tools/patch_tektest.py" $T || exit 1   # kills in the log, TEKWAR_TEST_NEAR test switch (2026-12-17)
python3 "$EDUKE32/games/TekWar/build-tools/patch_tekcdmusic.py" $T || exit 1   # the manual's CD music keys, tracks as music/trackNN.ogg (2026-12-17)
python3 "$EDUKE32/games/TekWar/build-tools/patch_teklogos.py" $T || exit 1   # the publisher logo film skipped, the title and Shatner intro kept (QOL.txt, 2026-12-17)
python3 "$EDUKE32/games/TekWar/build-tools/patch_tekexit.py" $T || exit 1   # the game leaves on SIGTERM: tekwar.ini and the run log are kept (2026-12-23)
# the crash reporter (mister_crash.c, 2026-11-19)
cp "$EDUKE32/shared/jf-mister-tools/mister_crash.c" $T/src/; grep -q mister_crash.c $T/CMakeLists.txt || sed -i "s|\tsrc/mister_port.c|\tsrc/mister_port.c\n\tsrc/mister_crash.c|" $T/CMakeLists.txt
R=~/ionfury/EDuke32_MiSTer; PREFIX=$R/build/sdl/mister/prefix
rm -rf $T/build && cmake -S $T -B $T/build -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=$R/hybrid/toolchain/mister.cmake -DCMAKE_FIND_ROOT_PATH=$PREFIX -DCMAKE_PREFIX_PATH=$PREFIX -DMISTER_HYBRID=ON "-DCMAKE_EXE_LINKER_FLAGS=-no-pie -static-libgcc" > $T/cmake.log 2>&1 || { tail -20 $T/cmake.log; exit 1; }
cmake --build $T/build -j"$(nproc)" > $T/build.log 2>&1; echo "build exit $?"; grep -n "error" $T/build.log | head -30; ls -la $T/build/jftekwar 2>/dev/null
