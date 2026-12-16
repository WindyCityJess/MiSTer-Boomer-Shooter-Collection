#!/bin/bash
. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"   # EDUKE32, SS1_HOST, SCRATCH, WINHOME
# EC7Wolf (Corridor 7 on ECWolf) for the MiSTer: a plain SDL2 build of the game
# against the hybrid core SDL2 drivers (the static SDL2/mixer/net built for
# EDuke32_MiSTer), software renderer only. -> build/mister/ec7wolf + ec7wolf.pk3
set -e
W=~/ionfury; R=$W/EC7Wolf; H=$W/ECWolf_MiSTer/hybrid; PREFIX=$W/EDuke32_MiSTer/build/sdl/mister/prefix
export PATH=$W/bin:$PATH
mkdir -p $R/build
# the build tools (zipdir for the pk3) for this PC
cmake -S $R -B $R/build/tools -DCMAKE_BUILD_TYPE=Release -DTOOLS_ONLY=ON -DINTERNAL_ZLIB=ON -DINTERNAL_BZIP2=ON > $R/build/tools.log 2>&1
cmake --build $R/build/tools -j"$(nproc)" >> $R/build/tools.log 2>&1
python3 $EDUKE32/tools/patch_paddle_quicksave.py --strip ec7wolf $R || exit 1   # out first: the older patches below check their own text whole (2026-12-08)
python3 $EDUKE32/games/Corridor7AlienInvasion/build-tools/patch_ec7mister.py $R
python3 $EDUKE32/games/Corridor7AlienInvasion/build-tools/patch_ec7module.py $R
python3 $EDUKE32/games/Corridor7AlienInvasion/build-tools/patch_ec7text.py $R
python3 $EDUKE32/games/Corridor7AlienInvasion/build-tools/patch_ec7menutext.py $R   # hard-edged larger menu text, brighter dim lines (2026-12-07)
python3 $EDUKE32/games/Corridor7AlienInvasion/build-tools/patch_ec7cheats.py $R
python3 $EDUKE32/games/Corridor7AlienInvasion/build-tools/patch_ec7aim.py $R
python3 $EDUKE32/games/Corridor7AlienInvasion/build-tools/patch_ec7filtercache.py $R   # the Corridor 7 check without a name lookup per texel: 64-158 -> 23-27 ms a frame on Pinedra (2026-12-14)
python3 $EDUKE32/games/Wolf3D/build-tools/patch_ecmenuquit.py $R   # Abort / Exit greyed out in a running mission (2026-12-02)
python3 $EDUKE32/games/Wolf3D/build-tools/patch_ecquicksave.py $R   # Start + L3 / R3 quick save and load (2026-12-03)
python3 $EDUKE32/games/Wolf3D/build-tools/patch_ecautodoor.py $R || exit 1   # walking into a closed door opens it (2026-12-16)
python3 $EDUKE32/games/Corridor7AlienInvasion/build-tools/patch_ec7viewbob.py $R || exit 1   # Options > Display: View Bob (2026-12-16)
python3 $EDUKE32/games/Corridor7AlienInvasion/build-tools/patch_ec7logos.py $R || exit 1   # publisher notices and the Capstone logo skipped (2026-12-16)
python3 $EDUKE32/tools/patch_paddle_quicksave.py ec7wolf $R || exit 1   # L4 / R4 quick save and load (2026-12-08)
python3 $EDUKE32/games/Wolf3D/build-tools/patch_eccrosshair.py $R   # the center cross: where a shot lands (2026-12-04)
python3 $EDUKE32/games/Wolf3D/build-tools/patch_ectriggers.py $R 0 5   # R2 attacks, L2 runs (2026-12-04)
# gdtoa asks the target about its floating point: ARMv7 hard-float answers
mkdir -p $R/build/mister/deps/gdtoa
printf "#define IEEE_8087\n#define Arith_Kind_ASL 1\n" > $R/build/mister/deps/gdtoa/arith.h
printf "#define f_QNAN 0x7fc00000\n#define d_QNAN0 0x0\n#define d_QNAN1 0x7ff80000\n" > $R/build/mister/deps/gdtoa/gd_qnan.h
cmake -S $R -B $R/build/mister -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=$H/toolchain/mister.cmake -DCMAKE_FIND_ROOT_PATH=$PREFIX -DCMAKE_PREFIX_PATH=$PREFIX \
  -DIMPORT_EXECUTABLES=$R/build/tools/ImportExecutables.cmake -DFORCE_CROSSCOMPILE=ON \
  "-DCMAKE_EXE_LINKER_FLAGS=-no-pie -static-libstdc++ -static-libgcc" \
  "-DCMAKE_CXX_STANDARD_LIBRARIES=$PREFIX/lib/libSDL2_mixer.a $PREFIX/lib/libSDL2_net.a $PREFIX/lib/libSDL2.a -lpthread -ldl -lm" \
  "-DCMAKE_CXX_FLAGS=-DMISTER_HYBRID=1" "-DCMAKE_C_FLAGS=-DMISTER_HYBRID=1" \
  -DNO_GTK=ON -DINTERNAL_ZLIB=ON -DINTERNAL_BZIP2=ON -DINTERNAL_JPEG=ON -DECWOLF_RENDERER_OPENGL=OFF > $R/build/mister.log 2>&1
cmake --build $R/build/mister -j"$(nproc)" >> $R/build/mister.log 2>&1
ls -la $R/build/mister/ec7wolf $R/build/mister/ec7wolf.pk3
file $R/build/mister/ec7wolf
