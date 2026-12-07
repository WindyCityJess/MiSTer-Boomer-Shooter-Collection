#!/bin/bash
# Profile-guided build of Ion Fury for MiSTer (same setup as wsl_build.sh).
# usage: wsl_pgo.sh gen            instrumented build (writes .gcda to /tmp/pgo on the MiSTer)
#        wsl_pgo.sh use profile    PGO build with the MISTER_PROFILE timings (for measuring)
#        wsl_pgo.sh use release    PGO build to ship
# LTO=1 in the environment adds link-time optimization to "use".
# All three share one obj dir: the .gcda names come from the object paths.
set -e
STEP=$1; KIND=${2:-profile}
W=~/ionfury; R=$W/EDuke32_MiSTer
export PATH=$W/bin:$PATH
OBJ=$R/build/fury-pgo/obj
DATA=$W/pgo-data
cd "$R"
PREFIX=$R/build/sdl/mister/prefix
OPTS=(MISTER_HYBRID=1 FURY=1 PRETTY_OUTPUT=0 "LTO=${LTO:-0}" "obj=$OBJ" "SDLCONFIG=$PREFIX/bin/sdl2-config"
      RELEASE=1 CROSS=arm-linux-gnueabihf- ARCH=armv7l
      "OPTOPT=-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -fno-pie")
CUST="-static-libstdc++ -static-libgcc -funwind-tables"
case $STEP in
gen) CUST="$CUST -fprofile-generate=/tmp/pgo -fprofile-update=single -DMISTER_PGO_GEN"; OPTS+=(MISTER_PROFILE=1 STRIP=) ;;
use) [ -d "$DATA" ] || { echo "no $DATA"; exit 1; }
     CUST="$CUST -fprofile-use=$DATA -fprofile-partial-training -fprofile-correction -Wno-missing-profile -Wno-coverage-mismatch -Wno-error=coverage-mismatch"
     [ "$KIND" = profile ] && { OPTS+=(MISTER_PROFILE=1 STRIP=); CUST="$CUST -g"; }
     [ "$KIND" = debug ] && { OPTS+=(STRIP=); CUST="$CUST -g"; } ;;
*) echo "usage: $0 gen | use profile|release"; exit 1 ;;
esac
OPTS+=("CUSTOMOPT=$CUST")
rm -rf "$OBJ"; mkdir -p "$OBJ"
LOG=$R/build/fury-pgo-$STEP-$KIND.log
make -C eduke32 -j"$(nproc)" fury "${OPTS[@]}" > "$LOG" 2>&1 || { tail -40 "$LOG"; exit 1; }
OUT=$R/build/fury-pgo/fury.$STEP-$KIND
mv -f eduke32/fury "$OUT"
grep -c 'coverage mismatch\|profile count data' "$LOG" || true
ls -la "$OUT"
