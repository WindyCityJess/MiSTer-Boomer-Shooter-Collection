#!/bin/bash
# Release build of EDuke32 (Duke Nukem 3D, NAM, World War II GI) for the MiSTer
# from the patched tree: the same flags as the Ion Fury build (wsl_pgo.sh)
# without FURY=1 and without the profile data (which is Ion Fury's).
# usage: wsl_duke.sh [release|debug]      -> build/duke/eduke32.<kind>
set -e
KIND=${1:-release}
W=~/ionfury; R=$W/EDuke32_MiSTer
export PATH=$W/bin:$PATH
OBJ=$R/build/duke/obj
cd "$R"
PREFIX=$R/build/sdl/mister/prefix
OPTS=(MISTER_HYBRID=1 PRETTY_OUTPUT=0 LTO=0 "obj=$OBJ" "SDLCONFIG=$PREFIX/bin/sdl2-config"
      RELEASE=1 CROSS=arm-linux-gnueabihf- ARCH=armv7l
      "OPTOPT=-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -fno-pie")
CUST="-static-libstdc++ -static-libgcc -funwind-tables"
[ "$KIND" = debug ] && { OPTS+=(STRIP=); CUST="$CUST -g"; }
OPTS+=("CUSTOMOPT=$CUST")
mkdir -p "$OBJ"
LOG=$R/build/duke-$KIND.log
make -C eduke32 -j"$(nproc)" eduke32 "${OPTS[@]}" > "$LOG" 2>&1 || { tail -40 "$LOG"; exit 1; }
OUT=$R/build/duke/eduke32.$KIND
mv -f eduke32/eduke32 "$OUT"
ls -la "$OUT"
