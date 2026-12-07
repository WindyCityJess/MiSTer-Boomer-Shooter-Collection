#!/bin/bash
. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"   # EDUKE32, SS1_HOST, SCRATCH, WINHOME
# Dark Forces (The Force Engine, ItsDanik's MiSTer port) built natively in WSL with the toolchain and the
# static SDL2 prefix of the EDuke32 port (no Docker): the tree is ~/ionfury/third/TFE_MiSTer (clone of
# https://github.com/ItsDanik/TheForceEngine_MiSTer with its submodules hybrid 96756c8 and theforceengine
# ef956c7b, branch mister). Jess's changes are patch scripts next to this file, applied before the build.
# usage: tfe_build.sh            -> build/mister/theforceengine (unstripped) and theforceengine.quickdet (stripped)
set -e
export PATH=~/ionfury/bin:$PATH
R=~/ionfury/third/TFE_MiSTer
PREFIX=~/ionfury/EDuke32_MiSTer/build/sdl/mister/prefix
HERE=$EDUKE32/games/DarkForces/build-tools
cd "$R"
python3 "$HERE/patch_tfe_quickdet.py" theforceengine/TheForceEngine
mkdir -p build
[ -f build/mister/CMakeCache.txt ] || cmake -S theforceengine -B build/mister -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE=$R/hybrid/toolchain/mister.cmake -DCMAKE_FIND_ROOT_PATH=$PREFIX \
    "-DCMAKE_EXE_LINKER_FLAGS=-no-pie -static-libstdc++ -static-libgcc" -DCMAKE_PREFIX_PATH=$PREFIX -DMISTER_HYBRID=ON > build/cmake.log 2>&1
cmake --build build/mister -j"$(nproc)" > build/build.log 2>&1 || { grep -n "error" build/build.log | head; exit 1; }
cp build/mister/theforceengine build/mister/theforceengine.quickdet.sym
arm-linux-gnueabihf-strip -o build/mister/theforceengine.quickdet build/mister/theforceengine
ls -la build/mister/theforceengine.quickdet; md5sum build/mister/theforceengine.quickdet | cut -c1-8
# install: scp build/mister/theforceengine.quickdet root@SS1:/media/fat/games/dnk/TheForceEngine/TheForceEngine.new, then mv
