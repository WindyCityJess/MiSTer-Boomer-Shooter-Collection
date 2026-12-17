#!/bin/bash
. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"   # EDUKE32, SS1_HOST, SCRATCH, WINHOME
# Build Fate's MiSTer port (WSL). ~/ionfury/tier2/jffate holds a copy of the Skilander
# port's jfbuild (the MiSTer branch with its pad, OSD resolution and text patches applied);
# this copies the sources of build-tools/src in and builds with the hybrid toolchain and the
# MiSTer SDL2 (q_fate.sh), or for the x86 host with the dummy-driver SDL2 (q_fate.sh host).
set -u
export PATH=~/ionfury/bin:$PATH
B="$EDUKE32/games/Fate/build-tools"
T=~/ionfury/tier2/jffate
R=~/ionfury/EDuke32_MiSTer; PREFIX=$R/build/sdl/mister/prefix
HOSTPREFIX=~/ionfury/tier2/sdl2-host-prefix
TARGET=${1:-mister}
mkdir -p $T/src
cp "$B/CMakeLists.txt" $T/
rm -rf $T/src/*.c $T/src/*.h $T/src/data; mkdir -p $T/src/data; cp "$B"/src/data/* $T/src/data/
cp "$B"/src/*.c "$B"/src/*.h $T/src/
# the crash reporter of the jfbuild ports (Witchaven/build-tools, 2026-11-19)
cp "$EDUKE32/shared/jf-mister-tools/mister_crash.c" $T/src/
python3 "$EDUKE32/games/Witchaven/build-tools/misterpad/unpatch_misterpad.py" $T/jfbuild > /dev/null || exit 1
python3 "$B/patch_hostbuild.py" $T/jfbuild || exit 1
python3 "$B/patch_fatepad.py" $T/jfbuild || exit 1
python3 "$EDUKE32/shared/jf-mister-tools/patch_rumble.py" $T || exit 1   # rumble in the engine (2026-12-02)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_stickdpad.py" $T fate || exit 1   # the left stick is not the d-pad in play (2026-12-02)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_padads.py" $T || exit 1   # R3: aim down the barrel (2026-12-04)
python3 "$EDUKE32/shared/jf-mister-tools/patch_sticksens.py" $T/jfbuild || exit 1   # the L. / R. Stick Sensitivity lines (QOL C13, 2026-12-17)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_r3center_jf.py" $T || exit 1   # R3 centers the view, L3 + R3 aim down the barrel (2026-12-14)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_l3run_jf.py" $T || exit 1   # L3 toggles running (2026-12-14)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_padtriggers.py" $T || exit 1   # R2 fires like R (2026-12-04)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_padtriggerl.py" $T || exit 1   # L2 as a pad bit / key (2026-12-04)
if [ "$TARGET" = host ]; then
	BD=$T/build-host
	if [ ! -f $BD/CMakeCache.txt ]; then
		cmake -S $T -B $BD -DCMAKE_BUILD_TYPE=RelWithDebInfo -DMISTER_HYBRID=OFF \
			-DCMAKE_PREFIX_PATH=$HOSTPREFIX > $T/cmake-host.log 2>&1 || { tail -20 $T/cmake-host.log; exit 1; }
	fi
	OUT=jffate-host
else
	BD=$T/build
	if [ ! -f $BD/CMakeCache.txt ]; then
		cmake -S $T -B $BD -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=$R/hybrid/toolchain/mister.cmake \
			-DCMAKE_FIND_ROOT_PATH=$PREFIX -DCMAKE_PREFIX_PATH=$PREFIX -DMISTER_HYBRID=ON \
			"-DCMAKE_EXE_LINKER_FLAGS=-no-pie -static-libgcc" > $T/cmake.log 2>&1 || { tail -20 $T/cmake.log; exit 1; }
	fi
	OUT=jffate
fi
cmake --build $BD -j"$(nproc)" > $T/build-$TARGET.log 2>&1; rc=$?
echo "build $TARGET exit $rc"
grep -n "error:\|undefined reference" $T/build-$TARGET.log | sed 's/.*: //' | sort | uniq -c | sort -rn | head -30
[ $rc -eq 0 ] && ls -la $BD/jffate && cp $BD/jffate "$B/$OUT" && echo "BUILD OK"
