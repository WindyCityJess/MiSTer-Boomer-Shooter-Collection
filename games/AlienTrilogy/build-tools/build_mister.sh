#!/bin/bash
# Alien Trilogy for the MiSTer hybrid core (set jfSW_ALIENTRI): clones Atlantean98's port if needed, puts the Linux
# layer (this folder) in place, patches the host files (patch_linux.py) and cross-builds for the MiSTer's ARM.
# WSL, cross toolchain ~/ionfury/bin (as the other ports). WindyCityJess 2026-12-12.
#   build_mister.sh  -> ~/alientrilogy/alientrilogy.arm.stripped (the set's program "alientrilogy")
set -e
T=$(cd "$(dirname "$0")" && pwd)
A=${AT_REPO:-$HOME/alientrilogy/Alien-Trilogy-Remastered}
[ -d "$A" ] || git clone https://github.com/Atlantean98/Alien-Trilogy-Remastered.git "$A"
mkdir -p "$A/mister/compat"
cp "$T"/compat/*.h "$A/mister/compat/"
for h in windows.h windowsx.h wincodec.h shellapi.h sddl.h objbase.h mmdeviceapi.h dbghelp.h avrt.h audioclient.h intrin.h; do
    printf '#pragma once\n#include "win32compat.h"\n' > "$A/mister/compat/$h"
done
cp "$T"/win32gdi.cpp "$T"/at_mister.cpp "$T"/build_pc.sh "$A/mister/"
python3 "$T/patch_linux.py" "$A"
export PATH=$HOME/ionfury/bin:$PATH
OBJTAG=arm CXX=arm-linux-gnueabihf-g++ CC=arm-linux-gnueabihf-gcc \
  ARCHFLAGS="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -funwind-tables" LDEXTRA="-static-libstdc++ -static-libgcc" \
  bash "$A/mister/build_pc.sh"
cp "$A/decompilation/cpp/build/alientrilogy" "$HOME/alientrilogy/alientrilogy.arm"
arm-linux-gnueabihf-strip -o "$HOME/alientrilogy/alientrilogy.arm.stripped" "$HOME/alientrilogy/alientrilogy.arm"
echo "built $HOME/alientrilogy/alientrilogy.arm.stripped"
