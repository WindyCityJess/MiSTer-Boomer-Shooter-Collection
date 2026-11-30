#!/bin/sh
# Cross-compile the Turok game and port layer for the MiSTer's ARM (no renderer yet).
# usage: tools/build_game_arm.sh <turok-port checkout> <out dir>
# Needs an ARMv7 hard-float cross gcc on PATH (CROSS, default armv7-neon-linux-gnueabihf).
set -e
SRC=$1; O=$2; X=${CROSS:-armv7-neon-linux-gnueabihf}
[ -d "$SRC/src/PR/tengine" ] && [ -n "$O" ] || { echo "usage: $0 <turok-port> <out>" >&2; exit 1; }
mkdir -p "$O"; cd "$SRC"
CC="$X-gcc -O2 -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -std=gnu11"
W="-w -fcommon -fno-builtin -fno-strict-aliasing -Wno-implicit-function-declaration -Wno-int-conversion -Wno-incompatible-pointer-types -Wno-implicit-int -Wno-return-mismatch"
for f in src/PR/tengine/*.c; do b=$(basename "$f" .c); [ "$b" = coll ] && continue
  $CC -DPLATFORM_PORT=1 -D_LANGUAGE_C=1 -D_MIPS_SZLONG=32 -DF3DEX_GBI -DN_MICRO -D_FINALROM -DNDEBUG -DSHIP_IT \
    -Isrc/PR/tengine -Ilib/ultralib/include -Ilib/ultralib/include/PR -Iport/include \
    -include port/include/turok_port.h $W -c "$f" -o "$O/$b.o"; done
for f in port/src/*.c; do b=$(basename "$f" .c); case $b in *3ds*) continue;; esac
  $CC -DPLATFORM_PORT=1 -D_LANGUAGE_C=1 -DF3DEX_GBI -DNDEBUG -Ilib/ultralib/include \
    -Ilib/ultralib/include/PRinternal -Iport/include -Iport/fast3d -Iport/fast3d/shaders $W -c "$f" -o "$O/port_$b.o"; done
echo "objects in $O: $(ls "$O"/*.o | wc -l)"
