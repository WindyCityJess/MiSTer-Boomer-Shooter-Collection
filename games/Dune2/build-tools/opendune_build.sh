#!/bin/bash
. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"   # EDUKE32, SS1_HOST, SCRATCH, WINHOME
# OpenDUNE for the MiSTer (ECWolf hybrid core): cross-build in WSL against the hybrid SDL prefix.
# The tree: ~/ionfury/third/opendune (git clone of OpenDUNE master). configure wants a gcc named after
# the compiler's own machine string, so ~/ionfury/bin has armv7-neon-linux-gnueabihf-* links to the
# arm-linux-gnueabihf-* tools. Every sound/MIDI library is switched off: the game's sound effects go
# through SDL (dsp_sdl), its music needs munt/FluidSynth and has none here.
set -e
W=~/ionfury; R=$W/third/opendune; P=$W/EDuke32_MiSTer/build/sdl/mister/prefix
T=$EDUKE32/games/Dune2
export PATH=$W/bin:$PATH
[ -d $R ] || git clone -q --depth 50 https://github.com/OpenDUNE/OpenDUNE.git $R
for t in gcc g++ strip ar ranlib ld objdump nm; do [ -e $W/bin/armv7-neon-linux-gnueabihf-$t ] || ln -s arm-linux-gnueabihf-$t $W/bin/armv7-neon-linux-gnueabihf-$t; done
python3 $T/build-tools/patch_opendune_mister.py $R
python3 $T/build-tools/patch_opendune_perf.py $R
python3 $T/build-tools/patch_opendune_perf2.py $R   # the stats line and the 2026-12-22 speed work
python3 $T/build-tools/patch_opendune_cheats.py $R
python3 $T/build-tools/patch_opendune_logo.py $R   # the data check and the logo on the purple screen (2026-12-08)
python3 $T/build-tools/patch_dunelogos.py $R   # the Westwood logo skipped, story intro kept (QOL.txt, 2026-12-16)
cp -f $W/EDuke32_MiSTer/hybrid/hps/mister_hybrid.h $R/include/mister_hybrid.h   # the OSD cheats (the prefix copy lacks the OSD calls)
cd $R
[ -f Makefile ] || CFLAGS="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -fno-pie" LDFLAGS="-no-pie -static-libgcc" ./configure \
  --host=armv7-neon-linux-gnueabihf --os=UNIX --with-sdl2=$P/bin/sdl2-config --without-sdl --without-asound --without-pulse \
  --without-oss --without-munt --without-fluid --without-kai --enable-static > configure.log 2>&1
make -j8 > make.log 2>&1 || { grep -n -i " error\|undefined reference" make.log | head -15; exit 1; }
ls -la bin/opendune; md5sum bin/opendune
cp -f bin/opendune "$T/games/dnk/ECWolf_DUNE2/opendune"
