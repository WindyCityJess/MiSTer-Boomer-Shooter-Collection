#!/bin/bash
. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"   # EDUKE32, SS1_HOST, SCRATCH, WINHOME
# Build Rock'n Shaolin's MiSTer host (WSL). The tree ~/ionfury/tier2/jfshaolin holds a copy of the
# Witchaven port's jfbuild and jfaudiolib (the MiSTer branches with the pad, OSD resolution, cheats
# and text patches applied); this copies the sources of build-tools/src in, applies the second-ART
# patch and builds with the hybrid toolchain and the MiSTer SDL2 (ARM), and, with "host", an x86
# build on the desktop SDL2 of ~/ionfury/tier2/sdl2-host-prefix for quick checks.
#   usage: q_shaolin.sh [arm|host|both]        (default both)
set -u
export PATH=~/ionfury/bin:$PATH
B="$EDUKE32/games/RocknRollShaolin/build-tools"
WH="$EDUKE32/games/Witchaven/build-tools"
T=~/ionfury/tier2/jfshaolin
R=~/ionfury/EDuke32_MiSTer; PREFIX=$R/build/sdl/mister/prefix
HOSTPREFIX=~/ionfury/tier2/sdl2-host-prefix
what=${1:-both}

mkdir -p $T/src
cp "$B/CMakeLists.txt" $T/
cp "$B"/src/*.c "$B"/src/*.h $T/src/
cp "$WH/mister_port.h" "$EDUKE32/shared/jf-mister-tools/mister_crash.c" $T/src/
python3 $EDUKE32/tools/patch_paddle_quicksave.py --strip jfbuild $T || exit 1   # out first: the older patches below check their own text whole (2026-12-08)
python3 "$B/patch_lspart.py" $T/jfbuild || exit 1
python3 "$B/patch_lsphost.py" $T/jfbuild || exit 1
python3 "$EDUKE32/shared/jf-mister-tools/patch_rumble.py" $T || exit 1   # rumble in the engine (2026-12-02)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_stickdpad.py" $T shaolin || exit 1   # the left stick is not the d-pad in play (2026-12-02)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_padads.py" $T || exit 1   # R3: aim down the barrel (2026-12-04)
python3 "$EDUKE32/shared/jf-mister-tools/patch_sticksens.py" $T/jfbuild || exit 1   # the L. / R. Stick Sensitivity lines (QOL C13, 2026-12-17)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_r3center_jf.py" $T || exit 1   # R3 centers the view, L3 + R3 aim down the barrel (2026-12-14)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_l3run_jf.py" $T || exit 1   # L3 toggles running (2026-12-14)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_padtriggers.py" $T || exit 1   # R2 fires like R (2026-12-04)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_padtriggerl.py" $T || exit 1   # L2 as a pad bit / key (2026-12-04)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_padquicksave.py" $T || exit 1   # Start + L3 / R3 quick save and load (2026-12-03)
python3 $EDUKE32/tools/patch_paddle_quicksave.py jfbuild $T || exit 1   # L4 / R4 quick save and load (2026-12-08)

build() {   # build <dir> <cmake args...>
	local D=$1; shift
	if [ ! -f $D/CMakeCache.txt ]; then
		cmake -S $T -B $D "$@" > $D.cmake.log 2>&1 || { tail -20 $D.cmake.log; return 1; }
	fi
	cmake --build $D -j"$(nproc)" > $D.log 2>&1; local rc=$?
	echo "build $D exit $rc"
	grep -n "error:\|undefined reference" $D.log | sed 's/^[0-9]*://' | head -40
	return $rc
}

ok=0
if [ "$what" = arm ] || [ "$what" = both ]; then
	build $T/build -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=$R/hybrid/toolchain/mister.cmake \
		-DCMAKE_FIND_ROOT_PATH=$PREFIX -DCMAKE_PREFIX_PATH=$PREFIX -DMISTER_HYBRID=ON \
		"-DCMAKE_EXE_LINKER_FLAGS=-no-pie -static-libgcc" && { cp $T/build/jfshaolin "$B/jfshaolin"; echo "ARM BUILD OK $(md5sum $T/build/jfshaolin | cut -c1-8)"; } || ok=1
fi
if [ "$what" = host ] || [ "$what" = both ]; then
	build $T/build-host -DCMAKE_BUILD_TYPE=RelWithDebInfo -DMISTER_HYBRID=OFF -DCMAKE_PREFIX_PATH=$HOSTPREFIX \
		&& { cp $T/build-host/jfshaolin "$B/jfshaolin-host"; echo "HOST BUILD OK"; } || ok=1
fi
exit $ok
