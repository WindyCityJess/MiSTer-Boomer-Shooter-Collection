#!/bin/bash
# Builds pinedra/pnd_probe (ARM, for the MiSTer with the Pinedra core) and
# runs the guard test on the PC (docs/PINEDRA.md). In WSL, from anywhere:
#   bash shared/Hybrid_MiSTer/pinedra/build_probe.sh [out dir]
# Needs the cross compiler (~/ionfury/bin, arm-linux-gnueabihf-gcc) and the
# Pinedra runtime's dev bundle (PND_RUNTIME, by default
# ~/pinedra/runtime/pinedra-runtime-dev-0.5.74) with GL headers beside it
# (PND_GLINC, ~/pinedra/glinc). The probe links the runtime's libSDL2 and
# libGL.so.1 dynamically: on the MiSTer it runs with LD_LIBRARY_PATH at a
# Pinedra SDK's lib/ (or Pinedra Collection's /media/fat/pinedra/lib).
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
HYB="$(cd "$HERE/.." && pwd)"
OUT="${1:-$HERE/out}"
R="${PND_RUNTIME:-$HOME/pinedra/runtime/pinedra-runtime-dev-0.5.74}"
GLINC="${PND_GLINC:-$HOME/pinedra/glinc}"
export PATH="$HOME/ionfury/bin:$PATH"
CROSS="${CROSS:-arm-linux-gnueabihf}"
ARM="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard"
mkdir -p "$OUT"

# 1. the probe: the library with the Pinedra bridge (MISTER_PINEDRA), the GL helper
"$CROSS-gcc" $ARM -O2 -Wall -DMISTER_PINEDRA -I"$HYB/hps" \
    -I"$R/runtime/sdl2/include" -I"$R/runtime/include" -idirafter "$GLINC" \
    -o "$OUT/pnd_probe" "$HERE/pnd_probe.c" "$HERE/mister_pinedra_gl.c" "$HYB"/hps/*.c \
    -L"$R/runtime/lib" -lSDL2 -lGL -lpthread -lm -ldl -Wl,--allow-shlib-undefined -static-libgcc
# the same probe as a hybrid build (no MISTER_PINEDRA): on a Pinedra core its
# MH_Open() must refuse (the guard), "MH_Open() failed" and exit 1
"$CROSS-gcc" $ARM -O2 -Wall -I"$HYB/hps" \
    -I"$R/runtime/sdl2/include" -I"$R/runtime/include" -idirafter "$GLINC" \
    -o "$OUT/pnd_probe_hybrid" "$HERE/pnd_probe.c" "$HERE/mister_pinedra_gl.c" "$HYB"/hps/*.c \
    -L"$R/runtime/lib" -lSDL2 -lGL -lpthread -lm -ldl -Wl,--allow-shlib-undefined -static-libgcc
echo "built $OUT/pnd_probe and $OUT/pnd_probe_hybrid; glibc versions they need:"
"$CROSS-objdump" -T "$OUT/pnd_probe" | grep -o 'GLIBC_[0-9.]*' | sort -uV | tr '\n' ' '
echo

# 2. a hybrid build of the same library (no MISTER_PINEDRA) still compiles,
#    warning-free, with the new file in hps/
"$CROSS-gcc" $ARM -O2 -Wall -c -o "$OUT/mister_pinedra_hybrid.o" "$HYB/hps/mister_pinedra.c"
"$CROSS-gcc" $ARM -O2 -Wall -c -o "$OUT/mister_hybrid_hybrid.o" "$HYB/hps/mister_hybrid.c"
echo "hybrid build of hps/ compiles"

# 3. the guard test on the PC (gcc of the host): the hybrid build refuses a
#    Pinedra core, the Pinedra build attaches to it
if command -v gcc >/dev/null; then
    gcc -O1 -Wall -I"$HYB/hps" -o "$OUT/guard_test_hybrid" "$HERE/guard_test.c" "$HYB"/hps/*.c -lpthread -lm -ldl
    gcc -O1 -Wall -DMISTER_PINEDRA -I"$HYB/hps" -o "$OUT/guard_test_pinedra" "$HERE/guard_test.c" "$HYB"/hps/*.c \
        -lpthread -lm -ldl
    (cd "$OUT" && ./guard_test_hybrid && ./guard_test_pinedra)
fi
