#!/bin/bash
# AddressSanitizer build of EDuke32 for the MiSTer (WindyCityJess, written with AI assistance, 2026-12-04): the
# same tree and flags as ~/ionfury/wsl_duke.sh, plus -fsanitize=address (the toolchain's static libasan), symbols
# kept, in its own object folder. For hunting heap corruption on the SS1 (Liquidator's level change aborted with
# glibc's "corrupted size vs. prev_size"). Run it as: ASAN_OPTIONS=log_path=/tmp/asan:quarantine_size_mb=16
# The sanitizer runtime is dynamic (libasan.so.8 from the toolchain sysroot next to the binary, LD_LIBRARY_PATH):
# the static one and -fno-pie gave "dangerous relocation" at the link (the text is bigger than a branch reaches);
# the link is still -no-pie, the static SDL2 of the hybrid drivers is not position-independent.
# usage: wsl_duke_asan.sh      -> ~/ionfury/EDuke32_MiSTer/build/duke-asan/eduke32.asan
set -e
W=~/ionfury; R=$W/EDuke32_MiSTer
export PATH=$W/bin:$PATH
OBJ=$R/build/duke-asan/obj
cd "$R"
PREFIX=$R/build/sdl/mister/prefix
OPTS=(MISTER_HYBRID=1 PRETTY_OUTPUT=0 LTO=0 "obj=$OBJ" "SDLCONFIG=$PREFIX/bin/sdl2-config"
      RELEASE=1 STRIP= CROSS=arm-linux-gnueabihf- ARCH=armv7l
      "OPTOPT=-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard"
      "CUSTOMOPT=-static-libstdc++ -static-libgcc -funwind-tables -g -fsanitize=address -fno-omit-frame-pointer"
      "LINKERFLAGS=-fsanitize=address -no-pie")
mkdir -p "$OBJ"
LOG=$R/build/duke-asan.log
make -C eduke32 -j"$(nproc)" eduke32 "${OPTS[@]}" > "$LOG" 2>&1 || { grep -n "error\|undefined" "$LOG" | head -20; tail -5 "$LOG"; exit 1; }
OUT=$R/build/duke-asan/eduke32.asan
mv -f eduke32/eduke32 "$OUT"
ls -la "$OUT"; file "$OUT" | cut -c1-120
