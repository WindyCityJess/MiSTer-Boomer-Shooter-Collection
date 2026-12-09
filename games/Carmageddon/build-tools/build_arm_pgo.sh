#!/bin/bash
# The ARM game binary as it goes to the SS1: profile guided, like Danik's releases (tools/pgo.sh),
# but trained on the PC under qemu-arm instead of on a MiSTer (the counts are the same, only the
# timing is not). In WSL, no Docker, the collection's cross toolchain in ~/ionfury/bin.
# usage: build_arm_pgo.sh            (SRC: the Dethrace_MiSTer tree, default ~/dethrace-mister;
#                                     DATA: the game data, default ~/dethrace-data, Splat Pack in SPLATPAK/)
# Output: $SRC/build/mister-pgo/Dethrace (stripped, for games/dnk/Dethrace/ on the SD card)
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC=${SRC:-$HOME/dethrace-mister}
DATA=${DATA:-$HOME/dethrace-data}
cd "$SRC"
B=build/mister-pgo
rm -rf "$B"
EXTRA_CFLAGS="-fprofile-generate -DDETHRACE_GCOV_DUMP" EXTRA_LDFLAGS=-fprofile-generate BUILD_DIR=$B tools/build_mister_wsl.sh
# training: Carmageddon and the Splat Pack with the render thread, Carmageddon on one CPU
SRC=$SRC DATA=$DATA "$HERE/qemu_bench.sh" "$SRC/$B/dethrace" "$SRC/$B/train-carma"
SRC=$SRC DATA=$DATA/SPLATPAK "$HERE/qemu_bench.sh" "$SRC/$B/dethrace" "$SRC/$B/train-splat"
SRC=$SRC DATA=$DATA "$HERE/qemu_bench.sh" "$SRC/$B/dethrace" "$SRC/$B/train-carma-1" DETHRACE_MISTER_RENDER_THREAD=0
# the build with the profile, in the same folder (the .gcda files are next to the objects)
find "$B" -name "*.gcda" | grep -q . || { echo "no profile (.gcda) written"; exit 1; }
EXTRA_CFLAGS="-fprofile-use -fprofile-correction -Wno-missing-profile -Wno-error=coverage-mismatch" BUILD_DIR=$B tools/build_mister_wsl.sh
