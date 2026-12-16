#!/bin/bash
. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"   # EDUKE32, SS1_HOST, SCRATCH, WINHOME
# Taradino (fabiangreffrath's fork of rottexpr: CMake, SDL2_mixer) for the MiSTer's jfSW hybrid core, the set
# jfSW_ROTTTARA "Rise of the Triad (Taradino)" (2026-11-25). Cross-build in WSL against the hybrid SDL prefix with
# the ECWolf_MiSTer toolchain file; jfaudiolib's music objects (from the Corridor 8 build, MUSIC_* renamed JFA_*)
# give it the core's MIDI synthesizer through mister_music_tara.c. The tree: ~/ionfury/third/taradino.
set -e
W=~/ionfury; R=$W/third/taradino; P=$W/EDuke32_MiSTer/build/sdl/mister/prefix; H=$W/ECWolf_MiSTer/hybrid
JA=$W/tier2/jfcorr8/build/CMakeFiles/jfcorr8.dir/jfaudiolib/src
T=$EDUKE32/games/RiseoftheTriad
export PATH=$W/bin:$PATH
[ -d $R ] || git clone -q --depth 50 https://github.com/fabiangreffrath/taradino.git $R
python3 $EDUKE32/tools/patch_paddle_quicksave.py --strip rott $R || exit 1   # out first: the older patches below check their own text whole (2026-12-08)
python3 $T/build-tools/patch_taradino_mister.py $R $T/build-tools
python3 $T/build-tools/patch_rottrumble.py $R rott || exit 1   # gamepad rumble (2026-12-02)
python3 $T/build-tools/patch_rottmenu.py $R rott || exit 1   # no END GAME / QUIT in a running game's menu (2026-12-02)
python3 $T/build-tools/patch_rottquicksave.py $R rott || exit 1   # Start + L3 / R3 quick save and load (2026-12-03)
python3 $T/build-tools/patch_rottautodoor.py $R/rott/rt_playr.c || exit 1   # walking into a closed door opens it (2026-12-16)
python3 $T/build-tools/patch_rottskiplogo.py $R/rott/rt_main.c || exit 1   # the Apogee logo skipped (2026-12-16)
python3 $EDUKE32/tools/patch_paddle_quicksave.py rott $R || exit 1   # L4 / R4 quick save and load (2026-12-08)
python3 $T/build-tools/patch_rottcrosshair.py $R rott || exit 1   # the aim cross on, at 320 wide too (2026-12-04)
python3 $T/build-tools/patch_rottads.py $R rott || exit 1   # R3: aim down the barrel (2026-12-04)
n=$(sed -n '/typedef enum/,/}/p' $W/tier2/jfcorr8/jfaudiolib/include/sndcards.h | grep -o '^ *ASS_[A-Za-z0-9]*' | grep -n ASS_MisterFM | cut -d: -f1)
[ "$((n-1))" = 8 ] || { echo "ASS_MisterFM is $((n-1)), mister_music_tara.c says 8"; exit 1; }
mkdir -p $R/build/jfa
arm-linux-gnueabihf-nm --defined-only $JA/music.c.o | awk '$3 ~ /^MUSIC_/ {print $3, "JFA_" $3}' > $R/build/jfa/rename.txt
arm-linux-gnueabihf-objcopy --redefine-syms=$R/build/jfa/rename.txt $JA/music.c.o $R/build/jfa/music.o
OBJS=$R/build/jfa/music.o
for o in midi drivers driver_misterfm driver_nosound driver_sdl asssys gmtimbre; do cp $JA/$o.c.o $R/build/jfa/$o.o; OBJS="$OBJS;$R/build/jfa/$o.o"; done
cmake -S $R -B $R/build/mister -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=$H/toolchain/mister.cmake -DCMAKE_FIND_ROOT_PATH=$P -DCMAKE_PREFIX_PATH=$P \
  "-DCMAKE_EXE_LINKER_FLAGS=-no-pie -static-libgcc" "-DCMAKE_C_FLAGS=-O2 -g" \
  "-DMISTER_EXTRA_OBJS=$OBJS" > $R/build/cmake.log 2>&1 || { tail -20 $R/build/cmake.log; exit 1; }
cmake --build $R/build/mister -j8 > $R/build/make.log 2>&1 || { grep -n -i " error\|undefined reference" $R/build/make.log | head -20; exit 1; }
ls -la $R/build/mister/taradino; md5sum $R/build/mister/taradino
mkdir -p $T/games/dnk/jfSW_ROTTTARA
cp -f $R/build/mister/taradino $T/games/dnk/jfSW_ROTTTARA/taradino
