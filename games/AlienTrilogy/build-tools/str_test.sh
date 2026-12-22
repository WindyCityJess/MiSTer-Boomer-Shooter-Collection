#!/bin/bash
# str_test.sh [repo]: the movie decoder before and after patch_linux.py's edit 34 give the same pictures (str_test.cpp).
# "Before" is the port's own ExplorerStr.h from its git HEAD; "after" is the same file with only edit 34 applied.
# Runs on the PC (WSL) over every film in the repo's GameData/PS1/Movies. WindyCityJess 2026-12-22.
# Developed with the assistance of AI.
set -e
T=$(cd "$(dirname "$0")" && pwd)
A=${1:-${AT_REPO:-$HOME/alientrilogy/Alien-Trilogy-Remastered}}
M=${AT_MOVIES:-$HOME/alientrilogy/Alien-Trilogy-Remastered/GameData/PS1/Movies}
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
mkdir -p "$W/str_before" "$W/str_after/decompilation/cpp"
git -C "$A" show HEAD:decompilation/cpp/ExplorerStr.h > "$W/str_before/ExplorerStr.h"
cp "$W/str_before/ExplorerStr.h" "$W/str_after/decompilation/cpp/ExplorerStr.h"
# edit 34 alone: the script's helper and its last block, run against the copy
python3 - "$T/patch_linux.py" "$W/str_after" <<'EOF'
import re, sys
src = open(sys.argv[1], encoding='utf-8').read()
head = src[:src.index('# 1. HD texture packs')]
block = src[src.index('# 34. ExplorerStr.h'):]
sys.argv = [sys.argv[1], sys.argv[2]]
exec(compile(head + block, 'patch_linux.py (edit 34)', 'exec'))
EOF
cp "$W/str_after/decompilation/cpp/ExplorerStr.h" "$W/str_after/ExplorerStr.h"
cp "$T/str_test.cpp" "$W/"
# STR_ARM=<file>: the test built for the MiSTer's ARM instead (static; copy it there and give it the films), not run
if [ -n "$STR_ARM" ]; then
    PATH=$HOME/ionfury/bin:$PATH arm-linux-gnueabihf-g++ -std=c++20 -O2 -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -static -o "$STR_ARM" "$W/str_test.cpp"
    echo "built $STR_ARM"; exit 0
fi
g++ -std=c++20 -O2 -o "$W/str_test" "$W/str_test.cpp"
"$W/str_test" "$M"/*.STR
