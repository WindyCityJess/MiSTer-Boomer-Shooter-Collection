#!/bin/bash
. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"   # EDUKE32, SS1_HOST, SCRATCH, WINHOME
# ECWolf (Wolfenstein 3D, Spear of Destiny sets) for the MiSTer, built here with the
# Game Controller Setup menu (patch_ecpadmenu.py), after ~/ionfury/build_ec7.sh: a plain
# SDL2 build against the hybrid core SDL2 drivers, software renderer only.
# -> ~/ionfury/ECWolf_MiSTer/build/mister/ecwolf + ecwolf.pk3
set -e
W=~/ionfury; R=$W/ECWolf_MiSTer/ecwolf; B=$W/ECWolf_MiSTer/build; H=$W/ECWolf_MiSTer/hybrid; PREFIX=$W/EDuke32_MiSTer/build/sdl/mister/prefix
export PATH=$W/bin:$PATH
mkdir -p $B
cmake -S $R -B $B/tools -DCMAKE_BUILD_TYPE=Release -DTOOLS_ONLY=ON -DINTERNAL_ZLIB=ON -DINTERNAL_BZIP2=ON > $B/tools.log 2>&1
cmake --build $B/tools -j"$(nproc)" >> $B/tools.log 2>&1
python3 $EDUKE32/tools/patch_paddle_quicksave.py --strip ecwolf $R || exit 1   # out first: the older patches below check their own text whole (2026-12-08)
python3 $EDUKE32/games/Wolf3D/build-tools/patch_ecdpad.py $R
python3 $EDUKE32/games/Wolf3D/build-tools/patch_ecmenuquit.py $R   # End Game / Quit greyed out in a running game (2026-12-02)
python3 $EDUKE32/games/Wolf3D/build-tools/patch_ecwolfquicksave.py $R   # Start + L3 / R3 quick save and load (2026-12-04)
python3 $EDUKE32/tools/patch_paddle_quicksave.py ecwolf $R || exit 1   # L4 / R4 quick save and load (2026-12-08)
python3 $EDUKE32/games/Wolf3D/build-tools/patch_eccrosshair.py $R   # the center cross: where a shot lands (2026-12-04)
python3 $EDUKE32/games/Wolf3D/build-tools/patch_ectriggers.py $R 0 2   # R2 attacks, L2 runs (2026-12-04)
python3 $EDUKE32/games/Wolf3D/build-tools/patch_ecrumble.py $R || exit 1   # rumble on hits, shots, projectiles (2026-12-14)
python3 $EDUKE32/games/Wolf3D/build-tools/patch_ecpadmenu.py $R || exit 1   # Options > Game Controller Setup (the README had it; never run)
python3 $EDUKE32/games/Wolf3D/build-tools/patch_ecsticks.py $R || exit 1   # L. / R. Stick Sensitivity, the collection's lines (2026-12-14)
python3 $EDUKE32/games/Wolf3D/build-tools/patch_ecspeed.py $R || exit 1   # Game Speed line on the OSD Cheats page (2026-12-15)
python3 $EDUKE32/games/Wolf3D/build-tools/patch_ecautodoor.py $R || exit 1   # walking into a closed door opens it (2026-12-16)
python3 $EDUKE32/games/Wolf3D/build-tools/patch_ecdisplay.py $R || exit 1   # Options > Display: FOV and View Bob (2026-12-16)
python3 $EDUKE32/games/Wolf3D/build-tools/patch_ecflashes.py $R || exit 1   # Options > Display: Screen Flashes (2026-12-16)
python3 $EDUKE32/games/Wolf3D/build-tools/patch_eclogos.py $R || exit 1   # publisher screens skipped (2026-12-16)
mkdir -p $B/mister/deps/gdtoa
printf "#define IEEE_8087\n#define Arith_Kind_ASL 1\n" > $B/mister/deps/gdtoa/arith.h
printf "#define f_QNAN 0x7fc00000\n#define d_QNAN0 0x0\n#define d_QNAN1 0x7ff80000\n" > $B/mister/deps/gdtoa/gd_qnan.h
cmake -S $R -B $B/mister -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=$H/toolchain/mister.cmake -DCMAKE_FIND_ROOT_PATH=$PREFIX -DCMAKE_PREFIX_PATH=$PREFIX \
  -DIMPORT_EXECUTABLES=$B/tools/ImportExecutables.cmake -DFORCE_CROSSCOMPILE=ON \
  "-DCMAKE_EXE_LINKER_FLAGS=-no-pie -static-libstdc++ -static-libgcc" \
  "-DCMAKE_CXX_STANDARD_LIBRARIES=$PREFIX/lib/libSDL2_mixer.a $PREFIX/lib/libSDL2_net.a $PREFIX/lib/libSDL2.a -lpthread -ldl -lm" \
  "-DCMAKE_CXX_FLAGS=-DMISTER_HYBRID=1" "-DCMAKE_C_FLAGS=-DMISTER_HYBRID=1" \
  -DMISTER_HYBRID=ON -DNO_GTK=ON -DINTERNAL_ZLIB=ON -DINTERNAL_BZIP2=ON -DINTERNAL_JPEG=ON -DECWOLF_RENDERER_OPENGL=OFF > $B/mister.log 2>&1
cmake --build $B/mister -j"$(nproc)" >> $B/mister.log 2>&1 || { grep -n "error" $B/mister.log | head -20; exit 1; }
ls -la $B/mister/ecwolf $B/mister/ecwolf.pk3
# the sources as built go into the repository folder (2026-12-16: the forks are gone, this repository is the only copy on GitHub)
bash "$EDUKE32/shared/jf-mister-tools/sync_engine_source.sh" $R games/Wolf3D/ecwolf || echo "sync_engine_source failed: copy the changed sources into games/Wolf3D/ecwolf by hand"
