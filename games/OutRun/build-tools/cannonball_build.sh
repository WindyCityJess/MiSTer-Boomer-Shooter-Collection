#!/bin/bash
. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"   # EDUKE32, SS1_HOST, SCRATCH, WINHOME
# CannonBall for the MiSTer (ReNFS hybrid core): cross-build in WSL from the upstream snapshot in
# Outrun\source, against the hybrid SDL prefix and the Boost headers (~/ionfury/third/dl/boost,
# boost_1_86_0.tar.gz's boost/ folder; header-only use: property_tree, crc, algorithm).
set -e
W=~/ionfury; R=$W/third/cannonball; T=$EDUKE32/games/OutRun
export PATH=$W/bin:$PATH
[ -d $R ] || cp -r "$T/source" $R
python3 $T/build-tools/patch_cannonball_mister.py $R
python3 $T/build-tools/patch_cannonball_logo.py $R   # the data check and the logo on the purple screen (2026-12-08)
cmake -S $R/cmake -B $R/build -DTARGET=mister.cmake -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=$W/ECWolf_MiSTer/hybrid/toolchain/mister.cmake "-DCMAKE_CXX_FLAGS=-O2 -w -include cstdint" > $R/build.log 2>&1
cmake --build $R/build -j8 >> $R/build.log 2>&1 || { grep -n -i " error\|undefined reference" $R/build.log | head -20; exit 1; }
ls -la $R/build/cannonball; md5sum $R/build/cannonball
cp -f $R/build/cannonball "$T/games/dnk/ReNFS_OUTRUN/cannonball"
