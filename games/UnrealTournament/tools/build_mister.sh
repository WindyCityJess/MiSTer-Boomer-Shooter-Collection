#!/bin/bash
. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"   # EDUKE32, SS1_HOST, SCRATCH, WINHOME
# Cross-build Surreal Engine for the MiSTer in WSL, without Docker (usage: bash tools/build_mister.sh; SRC=<tree> to build another copy):
# zipdir natively for the pk3, then cmake with the hybrid toolchain file and the EDuke32_MiSTer SDL prefix.
set -e
export PATH=$HOME/ionfury/bin:$PATH
# the engine: the collection's copy (UnrealTournament/surrealengine), or a WSL-side clone of it for faster I/O
SRC=${SRC:-$EDUKE32/games/UnrealTournament/surrealengine}
OUT=$HOME/ionfury/third/surreal-build
PREFIX=$HOME/ionfury/EDuke32_MiSTer/build/sdl/mister/prefix
TC=$EDUKE32/games/Turok/hybrid/toolchain/mister.cmake
mkdir -p "$OUT/pk3" "$OUT/mister"
cd "$SRC"

echo "=== zipdir (native) and the pk3"
line=$(grep -o 'add_zip([^)]*)' CMakeLists.txt | head -n1); echo "$line"
zipname=$(echo "$line" | sed 's/add_zip(\([^ ]*\) .*/\1/')
zipdir=$(echo "$line" | sed 's/add_zip([^ ]* \(.*\))/\1/' | sed "s#\${CMAKE_CURRENT_SOURCE_DIR}#$SRC#; s#\${CMAKE_SOURCE_DIR}#$SRC#")
echo "zip=$zipname dir=$zipdir"
if [ ! -x "$OUT/pk3/zipdir" ]; then
    gcc -O2 -c Thirdparty/miniz/miniz.c -o "$OUT/pk3/miniz.o"
    g++ -std=c++20 -O2 -ITools/Zipdir -IThirdparty/miniz Tools/Zipdir/*.cpp "$OUT/pk3/miniz.o" -o "$OUT/pk3/zipdir"
fi
"$OUT/pk3/zipdir" "$OUT/pk3/$zipname" "$zipdir"
ls -la "$OUT/pk3/$zipname"

echo "=== configure (ARM)"
# -shared-libgcc, not -static-libgcc: glibc's backtrace() (Exception::Throw) uses the MiSTer's
# /lib/libgcc_s.so.1; mixed with GCC 14's static unwinder it shifts d8-d15 by one register (PINEDRA.md)
cmake -S "$SRC" -B "$OUT/mister" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$TC" -DCMAKE_FIND_ROOT_PATH="$PREFIX" -DCMAKE_PREFIX_PATH="$PREFIX" \
    "-DCMAKE_EXE_LINKER_FLAGS=-no-pie -static-libstdc++ -shared-libgcc" \
    -DMISTER_HYBRID=ON -DENABLE_SDL3=OFF -DSURREAL_HOST_PK3="$OUT/pk3/$zipname" 2>&1 | tail -n 15

echo "=== build (ARM)"
cmake --build "$OUT/mister" --target SurrealEngine SoftwareRenderTest -j8 2>&1 | grep -v "^\[ *[0-9]*%\] Building" | tail -n 60
ls -la "$OUT/mister/SurrealEngine" "$OUT/mister/SoftwareRenderTest" "$OUT/mister/SurrealEngine.pk3"
file "$OUT/mister/SurrealEngine" | cut -c1-200
arm-linux-gnueabihf-objdump -T "$OUT/mister/SurrealEngine" | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -n 1
echo "=== DONE"
