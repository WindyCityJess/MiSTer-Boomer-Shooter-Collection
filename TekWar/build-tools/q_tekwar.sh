S=/mnt/c/Users/Jess/AppData/Local/Temp/claude/d3c88340bd34ded3/877f9e48-85c9-4030-aad6-fabad4d7e72d/scratchpad
E=/mnt/c/Users/Jess/Desktop/EDUKE32   # the repo: the tier-2 files live in each game's build-tools (the scratchpad of a session is gone, 2026-12-04)
export PATH=~/ionfury/bin:$PATH
T=~/ionfury/tier2/jftekwar
cp "$E/TekWar/build-tools/CMakeLists.txt" $T/; cp "$E/TekWar/build-tools/mister_port.c" "$E/TekWar/build-tools/mister_port.h" $T/src/
grep -n "^#include \"tekwar.h\"" $T/src/tekgame.c | head -2
python3 "$E/TekWar/build-tools/patch_tekwar.py" $T || exit 1
python3 "$E/TekWar/build-tools/patch_nointro.py" $T jftekwar || exit 1
python3 "$E/TekWar/build-tools/patch_teksmk.py" $T || exit 1
python3 "/mnt/c/Users/Jess/Desktop/EDUKE32/Witchaven/build-tools/misterpad/unpatch_misterpad.py" $T/jfbuild || exit 1
python3 "/mnt/c/Users/Jess/Desktop/EDUKE32/Witchaven/build-tools/misterpad/unpatch_padnames.py" $T src/tekgame.c || exit 1
ls $T/libsmacker/
echo "== MH_GameFound"; grep -n -A14 "^int MH_GameFound" ~/ionfury/EDuke32_MiSTer/hybrid/hps/mister_games.c | head -24
python3 "/mnt/c/Users/Jess/Desktop/EDUKE32/Witchaven/build-tools/patch_dpadstrafe.py" $T/jfbuild || exit 1
python3 "/mnt/c/Users/Jess/Desktop/EDUKE32/Witchaven/build-tools/patch_dpadstrafe_game.py" $T tekwar || exit 1
python3 "/mnt/c/Users/Jess/Desktop/EDUKE32/Witchaven/build-tools/patch_stickdpad.py" $T tekwar || exit 1   # the left stick is not the d-pad in play (2026-12-02)
python3 "/mnt/c/Users/Jess/Desktop/EDUKE32/Witchaven/build-tools/patch_padads.py" $T || exit 1   # R3: aim down the barrel (2026-12-04)
python3 "/mnt/c/Users/Jess/Desktop/EDUKE32/Witchaven/build-tools/patch_padtriggers.py" $T || exit 1   # R2 fires like R (2026-12-04)
python3 "/mnt/c/Users/Jess/Desktop/EDUKE32/Witchaven/build-tools/patch_padtriggerl.py" $T || exit 1   # L2 as a pad bit / key (2026-12-04)
python3 "/mnt/c/Users/Jess/Desktop/EDUKE32/TekWar/build-tools/patch_tektriggerl.py" $T || exit 1   # L2 crouches (2026-12-04)
python3 "/mnt/c/Users/Jess/Desktop/EDUKE32/Witchaven/build-tools/patch_tier2crosshair.py" $T tekwar || exit 1   # the cross where the shot lands (2026-12-04)
# the crash reporter (mister_crash.c, 2026-11-19)
cp "/mnt/c/Users/Jess/Desktop/EDUKE32/Witchaven/build-tools/mister_crash.c" $T/src/; grep -q mister_crash.c $T/CMakeLists.txt || sed -i "s|\tsrc/mister_port.c|\tsrc/mister_port.c\n\tsrc/mister_crash.c|" $T/CMakeLists.txt
R=~/ionfury/EDuke32_MiSTer; PREFIX=$R/build/sdl/mister/prefix
rm -rf $T/build && cmake -S $T -B $T/build -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=$R/hybrid/toolchain/mister.cmake -DCMAKE_FIND_ROOT_PATH=$PREFIX -DCMAKE_PREFIX_PATH=$PREFIX -DMISTER_HYBRID=ON "-DCMAKE_EXE_LINKER_FLAGS=-no-pie -static-libgcc" > $T/cmake.log 2>&1 || { tail -20 $T/cmake.log; exit 1; }
cmake --build $T/build -j"$(nproc)" > $T/build.log 2>&1; echo "build exit $?"; grep -n "error" $T/build.log | head -30; ls -la $T/build/jftekwar 2>/dev/null
