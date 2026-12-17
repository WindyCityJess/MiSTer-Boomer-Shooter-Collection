#!/bin/bash
. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"   # EDUKE32, SS1_HOST, SCRATCH, WINHOME
# Build Skilander's MiSTer host (WSL). The tree ~/ionfury/tier2/jfskilander holds a copy of
# the Witchaven port's jfbuild (the MiSTer branch with its pad, OSD resolution and text
# patches applied); this copies the sources of build-tools/src in, applies the pad and
# sound patches and builds with the hybrid toolchain and the MiSTer SDL2.
set -u
export PATH=~/ionfury/bin:$PATH
B="$EDUKE32/games/Skilander/build-tools"
T=~/ionfury/tier2/jfskilander
# the crash reporter (mister_crash.c, 2026-11-19)
cp "$EDUKE32/shared/jf-mister-tools/mister_crash.c" $T/src/; grep -q mister_crash.c $T/CMakeLists.txt || sed -i "s|\tsrc/mister_port.c|\tsrc/mister_port.c\n\tsrc/mister_crash.c|" $T/CMakeLists.txt
R=~/ionfury/EDuke32_MiSTer; PREFIX=$R/build/sdl/mister/prefix
mkdir -p $T/src
cp "$B/CMakeLists.txt" $T/
cp "$B/src/skilander.c" "$B/src/luabind.c" "$B/src/luabind.h" "$B/src/mister_port.c" $T/src/
cp "$EDUKE32/games/Witchaven/build-tools/mister_port.h" $T/src/
[ -f $T/src/kdmsound.c ] || cp $T/jfbuild/kenbuild/src/kdmsound.c $T/jfbuild/kenbuild/src/kdmsound.h $T/jfbuild/kenbuild/src/kdmsound_sdl2.c $T/src/
python3 "$B/patch_kdmvol.py" $T/src || exit 1
python3 "$B/patch_skipad.py" $T/jfbuild || exit 1
python3 "$EDUKE32/games/Witchaven/build-tools/misterpad/unpatch_misterpad.py" $T/jfbuild || exit 1
python3 "$EDUKE32/games/Witchaven/build-tools/misterpad/unpatch_padnames.py" $T/src skilander.c || exit 1
python3 "$EDUKE32/shared/jf-mister-tools/patch_rumble.py" $T || exit 1   # rumble in the engine (2026-12-02)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_padads.py" $T || exit 1   # R3: aim down the barrel (2026-12-04)
python3 "$EDUKE32/shared/jf-mister-tools/patch_sticksens.py" $T/jfbuild || exit 1   # the L. / R. Stick Sensitivity lines (QOL C13, 2026-12-17)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_r3center_jf.py" $T || exit 1   # R3 centers the view, L3 + R3 aim down the barrel (2026-12-14)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_l3run_jf.py" $T || exit 1   # L3 toggles running (2026-12-14)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_padtriggers.py" $T || exit 1   # R2 fires like R (2026-12-04)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_padtriggerl.py" $T || exit 1   # L2 as a pad bit / key (2026-12-04)
if [ ! -f $T/build/CMakeCache.txt ]; then
	cmake -S $T -B $T/build -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=$R/hybrid/toolchain/mister.cmake \
		-DCMAKE_FIND_ROOT_PATH=$PREFIX -DCMAKE_PREFIX_PATH=$PREFIX -DMISTER_HYBRID=ON \
		"-DCMAKE_EXE_LINKER_FLAGS=-no-pie -static-libgcc" > $T/cmake.log 2>&1 || { tail -20 $T/cmake.log; exit 1; }
fi
cmake --build $T/build -j"$(nproc)" > $T/build.log 2>&1; rc=$?
echo "build exit $rc"
grep -n "error:\|undefined reference" $T/build.log | sed 's/.*: //' | sort | uniq -c | sort -rn | head -30
[ $rc -eq 0 ] && ls -la $T/build/jfskilander && cp $T/build/jfskilander "$B/jfskilander" && echo "BUILD OK"
