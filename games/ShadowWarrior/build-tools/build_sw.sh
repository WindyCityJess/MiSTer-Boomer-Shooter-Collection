#!/bin/bash
. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"   # EDUKE32, SS1_HOST, SCRATCH, WINHOME
# Build Shadow Warrior (Danik's jfSW_MiSTer, the clone at ~/ionfury/jfSW_MiSTer) for the MiSTer in WSL without
# Docker, the way the other jfbuild ports are built: the hybrid toolchain of ~/ionfury/bin, the MiSTer SDL2 prefix
# of the EDuke32 tree, the game's own CMakeLists.txt. The game's CD music needs static libogg/libvorbis in the
# prefix: tools/vorbis.sh fetches and builds them once (a download from xiph.org; it is skipped when
# lib/libvorbisfile.a is there). Then the MiSTer patches: TekWar's patch_rumble.py (misterrumble in the engine)
# and patch_swrumble.py (the game's weapons and hits), both idempotent. (WindyCityJess, written with AI assistance,
# 2026-12-02)
#   usage: build_sw.sh            -> ~/ionfury/jfSW_MiSTer/build/mister/jfsw, copied to ShadowWarrior/build-tools/jfSW
set -u
export PATH=~/ionfury/bin:$PATH
E=$EDUKE32
T=~/ionfury/jfSW_MiSTer
R=~/ionfury/EDuke32_MiSTer; PREFIX=$R/build/sdl/mister/prefix
cd $T || exit 1
if [ ! -f $PREFIX/lib/libvorbisfile.a ]; then
	echo "libvorbisfile.a is not in $PREFIX: run  tools/vorbis.sh mister build/vorbis $PREFIX  first (it downloads libogg and libvorbis)"
	exit 3
fi
python3 $EDUKE32/tools/patch_paddle_quicksave.py --strip jfbuild jfsw || exit 1   # out first: the older patches below check their own text whole (2026-12-08)
python3 "$E/shared/jf-mister-tools/patch_rumble.py" jfsw || exit 1
python3 "$E/games/ShadowWarrior/build-tools/patch_swrumble.py" jfsw || exit 1
python3 "$E/games/ShadowWarrior/build-tools/patch_swmenu.py" jfsw || exit 1   # Quit greyed out in a running game's menu (2026-12-02)
python3 "$E/games/Witchaven/build-tools/patch_padquicksave.py" jfsw || exit 1   # Start + L3 / R3 in the engine layer (2026-12-03)
python3 "$E/games/ShadowWarrior/build-tools/patch_swquicksave.py" jfsw || exit 1   # ... taken as F6 / F9 (2026-12-03)
python3 $EDUKE32/tools/patch_paddle_quicksave.py jfbuild jfsw || exit 1   # L4 / R4 quick save and load (2026-12-08)
python3 "$E/games/ShadowWarrior/build-tools/patch_swcrosshair.py" jfsw || exit 1   # the crosshair where the shot lands (2026-12-04)
python3 "$E/games/Witchaven/build-tools/patch_padads.py" jfsw || exit 1   # R3: aim down the barrel (2026-12-04)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_padtriggers.py" jfsw || exit 1   # R2 fires like R (2026-12-04)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_padtriggerl.py" jfsw || exit 1   # L2 as a pad bit / key (2026-12-04)
python3 "$EDUKE32/games/ShadowWarrior/build-tools/patch_swtriggerl.py" jfsw || exit 1   # L2 = Previous Weapon (2026-12-04)
python3 "$EDUKE32/games/ShadowWarrior/build-tools/patch_swcheatsextra.py" jfsw || exit 1   # the core's Full Map line (2026-12-04)
python3 "$E/games/ShadowWarrior/build-tools/patch_swhelp.py" jfsw || exit 1   # the RTCM help pages among the Cool Stuff screens (2026-12-04)
python3 "$EDUKE32/games/ShadowWarrior/build-tools/patch_swspeed.py" jfsw || exit 1   # Game Speed and Difficulty lines of the jfSW core (2026-12-16)
python3 "$EDUKE32/games/ShadowWarrior/build-tools/patch_swbob.py" jfsw || exit 1   # View Bob line of the jfSW core (2026-12-16)
python3 "$EDUKE32/games/ShadowWarrior/build-tools/patch_swfov.py" jfsw || exit 1   # Options > Screen > Field of View (2026-12-16)
python3 "$EDUKE32/games/ShadowWarrior/build-tools/patch_swlogos.py" jfsw || exit 1   # the 3D Realms logo skipped (2026-12-16)
BD=$T/build/mister
if [ ! -f $BD/CMakeCache.txt ]; then
	cmake -S jfsw -B $BD -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=$R/hybrid/toolchain/mister.cmake \
		-DCMAKE_FIND_ROOT_PATH=$PREFIX -DCMAKE_PREFIX_PATH=$PREFIX -DMISTER_HYBRID=ON \
		"-DCMAKE_EXE_LINKER_FLAGS=-no-pie -static-libstdc++ -static-libgcc" > $T/build/cmake.log 2>&1 || { tail -20 $T/build/cmake.log; exit 1; }
fi
cmake --build $BD -j"$(nproc)" > $T/build/build-mister.log 2>&1; rc=$?
echo "build exit $rc"
grep -n "error:\|undefined reference" $T/build/build-mister.log | sed 's/.*: //' | sort | uniq -c | sort -rn | head -20
[ $rc -eq 0 ] && ls -la $BD/jfsw && cp $BD/jfsw "$E/games/ShadowWarrior/build-tools/jfSW" && echo "BUILD OK $(md5sum $BD/jfsw | cut -c1-8)"
