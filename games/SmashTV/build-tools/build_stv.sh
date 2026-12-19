#!/bin/bash
# Smash T.V. for the MiSTer hybrid core (set jfSW_SMASHTV), from smashport's ROM-free Linux kit (meathax/smashport
# v1.0.31) and the player's own retail L8 smashtv.zip. Translates the ROM's programs to C++ with the kit's tools
# (once, kept in ~/smashtv/gen) and builds them with the MiSTer front end (mister_main.cpp, kept out of the repo in
# _local/SmashTV/mister because it follows smashport's unlicensed SDL host; STV_FRONT names another place) and
# Hybrid_MiSTer's library. WSL; cross toolchain ~/ionfury/bin as the other ports. WindyCityJess 2026-12-18.
#   build_stv.sh pc   -> ~/smashtv/out/smashtv.pc   (x86-64, headless: tests and benchmarks)
#   build_stv.sh arm  -> ~/smashtv/out/smashtv.arm.stripped  (the set's program "smashtv")
# Nothing this builds may be published: it contains the ROM's code.
set -e
T=$(cd "$(dirname "$0")" && pwd)
TARGET=${1:-arm}
S=${STV_HOME:-$HOME/smashtv}
KIT=${STV_KIT:-$S/kit/kit}
ROM=${STV_ROM:-$S/rom/smashtv.zip}
HYB=${HYB:-$(cd "$T/../../.." && pwd)/shared/Hybrid_MiSTer}
OPT=${STV_OPT:--O2}
[ -d "$KIT/src" ] || { echo "no kit in $KIT (unpack SmashTV-1.0.31-Linux-x64.tar.gz into $S/kit)"; exit 1; }
[ -f "$ROM" ] || { echo "no ROM set $ROM"; exit 1; }

# 1. the ROM's programs as C++ (prepare.py validates the set by checksum)
mkdir -p "$S/gen" "$S/out"
python3 "$KIT/tools/player/prepare.py" --rom "$ROM" --cache "$S/gen/selected-l8.zip" --generated "$S/gen/generated" \
    --result "$S/gen/result.txt"
GEN=$(cat "$S/gen/result.txt")
echo "generated: $GEN"
# What gets compiled is a copy of it (patch_gen.py): without the per-instruction coverage stores, and with the
# Unlimited Ammo cheat's six places.
# STV_REF=1: the reference for the picture comparisons instead (test_same.sh): the kit and the translated program
# exactly as they come, only the front end is ours. Its objects and program are tagged -ref.
if [ -z "$STV_REF" ]; then
    LEAN=$S/gen-lean/$(basename "$GEN")
    mkdir -p "$S/gen-lean"
    python3 "$T/patch_gen.py" "$GEN" "$LEAN"
    GEN=$LEAN
fi

# 2. compile
if [ "$TARGET" = arm ]; then
    export PATH=$HOME/ionfury/bin:$PATH
    CXX=arm-linux-gnueabihf-g++; CC=arm-linux-gnueabihf-gcc
    ARCH="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -funwind-tables"
    LDEXTRA="-static-libstdc++ -static-libgcc"
else
    CXX=g++; CC=gcc; ARCH=""; LDEXTRA=""
fi
# The kit's sources with the MiSTer build's speed changes (patch_kit.py), in a copy; the kit itself stays as it is.
# STV_NOLEAN=1 leaves out the lean widescreen scan-out, for comparing pictures; STV_TAG names such a variant's
# objects and program (obj-pc-ref, smashtv.pc-ref).
PK=$S/kit-patched
python3 "$T/patch_kit.py" "$KIT" "$PK"
DEFS="-DSTV_YM_BATCH=64"
[ -z "$STV_NOLEAN" ] && DEFS="$DEFS -DSTV_LEAN_SCANOUT=1"
TAG=${STV_TAG:-}
if [ -n "$STV_REF" ]; then PK=$KIT; DEFS="-DSTV_REFERENCE=1"; TAG=-ref; fi
OBJ=$S/obj-$TARGET$TAG
# Profile-guided optimization (the ARM build): STV_PGO=gen builds out/smashtv.arm.pgogen, which writes what it ran
# (.gcda files next to its objects) when pgo_train.sh runs it under qemu; STV_PGO=use then builds the program with
# them. Both keep their objects in obj-arm-pgo, where the compiler looks for the profile of each object.
PGO=""; OUTNAME=smashtv.arm
case "$STV_PGO" in
    gen) OBJ=$S/obj-arm-pgo; PGO="-fprofile-generate -fprofile-update=prefer-atomic"; OUTNAME=smashtv.arm.pgogen; REBUILD=1 ;;
    use) OBJ=$S/obj-arm-pgo; PGO="-fprofile-use -fprofile-correction -Wno-missing-profile -Wno-coverage-mismatch"
         [ -f "$OBJ/.pgo-use" ] || REBUILD=1 ;;
esac
mkdir -p "$OBJ"
CXXFLAGS="$ARCH -std=c++20 $OPT -DNDEBUG $DEFS -w -I$PK/include -I$PK/third_party/ymfm -I$GEN/l8 -I$HYB/hps"
HOST="src/base.cpp src/zip.cpp src/gsp/machine.cpp src/gsp/gfx.cpp src/gsp/run.cpp src/gsp/enhanced.cpp
      src/gsp/state.cpp src/gsp/variants.cpp src/gsp/turrets.cpp src/gsp/companions.cpp src/snd/board.cpp
      src/snd/audio.cpp src/snd/hifi.cpp src/snd/voices.cpp src/game/cosched.cpp src/host/audio_fx.cpp
      third_party/ymfm/ymfm_opm.cpp"
JOBS=${STV_JOBS:-6}
list=$OBJ/jobs.txt; : > "$list"; objs=()
add() { # source object flags...
    local src=$1 o=$2; shift 2
    objs+=("$o")
    if [ ! -f "$o" ] || [ "$src" -nt "$o" ] || [ -n "$REBUILD" ]; then printf '%s\t%s\t%s\n' "$src" "$o" "$*" >> "$list"; fi
}
for f in $HOST; do
    extra=""; case "$f" in */gfx.cpp|*/machine.cpp) extra="-O3" ;; esac   # the pixel loops
    add "$PK/$f" "$OBJ/kit_$(echo "$f" | tr / _).o" "$CXX $CXXFLAGS $PGO $extra"
done
for f in "$GEN"/l8/l8_*.cpp "$GEN"/snd/snd_code.cpp; do add "$f" "$OBJ/gen_$(basename "$f" .cpp).o" "$CXX $CXXFLAGS $PGO"; done
FRONT=${STV_FRONT:-$(cd "$T/../../.." && pwd)/_local/SmashTV/mister/mister_main.cpp}
[ -f "$FRONT" ] || { echo "no front end $FRONT"; exit 1; }
add "$FRONT" "$OBJ/mister_main.o" "$CXX $CXXFLAGS -O3"
for f in "$HYB"/hps/*.c; do add "$f" "$OBJ/hyb_$(basename "$f" .c).o" "$CC $ARCH -O2 -w -I$HYB/hps"; done
# the ARM has no divide instruction: 64-bit division through the FPU (build-tools/fastdiv.c) instead of libgcc's
[ "$TARGET" = arm ] && [ -z "$STV_NOFASTDIV" ] && add "$T/fastdiv.c" "$OBJ/fastdiv.o" "$CC $ARCH -O2 -I$HYB/hps"
echo "compiling $(wc -l < "$list") files"
fail=0
while IFS=$'\t' read -r src o cmd; do
    while [ "$(jobs -rp | wc -l)" -ge "$JOBS" ]; do wait -n || fail=1; done
    ( $cmd -c "$src" -o "$o" 2> "$o.log" || { rm -f "$o"; echo "FAILED $src"; head -30 "$o.log"; exit 1; } ) &
done < "$list"
while [ "$(jobs -rp | wc -l)" -gt 0 ]; do wait -n || fail=1; done
for o in "${objs[@]}"; do [ -f "$o" ] || fail=1; done
[ $fail = 0 ] || { echo "build failed"; exit 1; }

# 3. link
if [ "$TARGET" = arm ]; then
    if [ "$STV_PGO" = gen ]; then
        rm -f "$OBJ"/*.gcda "$OBJ/.pgo-use"
        $CXX $ARCH -fprofile-generate -o "$S/out/$OUTNAME" "${objs[@]}" -lpthread -lm $LDEXTRA
        ls -la "$S/out/$OUTNAME"; exit 0
    fi
    [ "$STV_PGO" = use ] && touch "$OBJ/.pgo-use"
    $CXX $ARCH -o "$S/out/smashtv.arm" "${objs[@]}" -lpthread -lm $LDEXTRA
    arm-linux-gnueabihf-strip -o "$S/out/smashtv.arm.stripped" "$S/out/smashtv.arm"
    ls -la "$S/out/smashtv.arm.stripped"; md5sum "$S/out/smashtv.arm.stripped"
else
    $CXX -o "$S/out/smashtv.pc$TAG" "${objs[@]}" -lpthread -lm
    ls -la "$S/out/smashtv.pc$TAG"
fi
