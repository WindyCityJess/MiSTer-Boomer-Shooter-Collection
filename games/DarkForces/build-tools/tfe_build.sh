#!/bin/bash
. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"   # EDUKE32, SS1_HOST, SCRATCH, WINHOME
# Dark Forces (The Force Engine, ItsDanik's MiSTer port) built natively in WSL with the toolchain and the
# static SDL2 prefix of the EDuke32 port (no Docker; the prefix carries the hybrid library, MH_ReadPaddles
# included): the tree is ~/ionfury/third/TFE_MiSTer, a clone of https://github.com/ItsDanik/TheForceEngine_MiSTer
# (74aa7a5) with its submodules hybrid 96756c8 (only its toolchain file is used) and theforceengine ef956c7b
# (https://github.com/ItsDanik/TheForceEngine, branch mister). That engine source, unchanged, is in this
# repository as games/DarkForces/theforceengine (Windows libraries, SoundFonts, PDFs and test replays left out).
# Jess's changes are patch scripts next to this file, applied before the build; a missing tree is cloned.
# usage: tfe_build.sh   -> build/mister/theforceengine (unstripped), theforceengine.house (stripped, to install)
#                          and theforceengine.house.sym (symbols)
set -e
export PATH=~/ionfury/bin:$PATH
R=~/ionfury/third/TFE_MiSTer
PREFIX=~/ionfury/EDuke32_MiSTer/build/sdl/mister/prefix
HERE=$EDUKE32/games/DarkForces/build-tools
if [ ! -d "$R/theforceengine/TheForceEngine" ]; then
    git clone https://github.com/ItsDanik/TheForceEngine_MiSTer "$R"
    git -C "$R" checkout 74aa7a5
    git -C "$R" submodule update --init hybrid theforceengine
fi
[ "$(git -C "$R/theforceengine" rev-parse HEAD)" = ef956c7bdd2277b4624bd1c003b99318c0b6b904 ] || { echo "theforceengine is not at ef956c7b"; exit 1; }
cd "$R"
T=theforceengine/TheForceEngine
python3 "$HERE/patch_tfe_house.py" --strip $T   # out first: patch_tfe_quickdet.py checks its own text whole
python3 "$HERE/patch_tfe_quickdet.py" $T        # the quick thermal detonator (2026-11-24)
python3 "$HERE/patch_tfe_house.py" $T           # house layout, stick dead zone, pad quick save (2026-12-08)
python3 "$HERE/patch_tfe_osdlines.py" $T        # the OSD rumble strength and L. / R. stick lines (2026-12-14)
python3 "$HERE/patch_tfelogos.py" theforceengine   # the LucasArts logo skipped, the crawl kept (QOL.txt, 2026-12-16)
mkdir -p build
[ -f build/mister/CMakeCache.txt ] || cmake -S theforceengine -B build/mister -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE=$R/hybrid/toolchain/mister.cmake -DCMAKE_FIND_ROOT_PATH=$PREFIX \
    "-DCMAKE_EXE_LINKER_FLAGS=-no-pie -static-libstdc++ -static-libgcc" -DCMAKE_PREFIX_PATH=$PREFIX -DMISTER_HYBRID=ON > build/cmake.log 2>&1
cmake --build build/mister -j"$(nproc)" > build/build.log 2>&1 || { grep -n "error" build/build.log | head; exit 1; }
cp build/mister/theforceengine build/mister/theforceengine.house.sym
arm-linux-gnueabihf-strip -o build/mister/theforceengine.house build/mister/theforceengine
# the MiSTer's glibc is 2.31: nothing newer may be needed
echo "newest glibc symbol: $(arm-linux-gnueabihf-objdump -T build/mister/theforceengine.house | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -1)"
ls -la build/mister/theforceengine.house; md5sum build/mister/theforceengine.house
# install: scp build/mister/theforceengine.house root@SS1:/media/fat/games/dnk/TheForceEngine/TheForceEngine.new,
# then on the SS1: cd /media/fat/games/dnk/TheForceEngine && mv TheForceEngine TheForceEngine.prev && mv TheForceEngine.new TheForceEngine
