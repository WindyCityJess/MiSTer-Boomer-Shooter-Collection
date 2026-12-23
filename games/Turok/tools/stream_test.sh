#!/bin/bash
# stream_test.sh [turok-port tree]: the rasterizer's picture must not depend on which thread draws a row, nor on
# when the second thread starts (mister/gfx_soft.cpp, 2026-12-22: the second thread draws from the frame's first
# call, with an adjustable part of the stripes). Builds the benchmark (mister/softbench.cpp: a frame with the
# game's own shaders) twice, from the rasterizer as committed (git HEAD) and from the working copy, for the PC and
# for the MiSTer's ARM, and compares the pictures they write:
#   - before against after, as each runs by default;
#   - after with one thread, with the second thread started at the frame's end (TUROK_SOFT_STREAM=0), and with
#     the second thread given 64, 128, 160 and 208 of 256 of the stripes (TUROK_SOFT_SHARE).
# The ARM builds run under qemu-arm (the NEON paths); the same comparison can be made on the MiSTer with the two
# softbench_arm programs it leaves in <out>. WindyCityJess, 2026-12-22. Developed with the assistance of AI.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC=${1:-$HOME/ionfury/third/turok-port}
OUT=${STREAM_OUT:-$HOME/ionfury/third/turok-streamtest}
REPO=$(git -C "$HERE" rev-parse --show-toplevel)
REL=$(git -C "$HERE" rev-parse --show-prefix)          # games/Turok/tools/
export PATH=$HOME/ionfury/bin:$PATH
rm -rf "$OUT"; mkdir -p "$OUT/before/mister" "$OUT/before/tools" "$OUT/b" "$OUT/a" "$OUT/ppm"
cp "$HERE/../mister/"*.cpp "$HERE/../mister/"*.h "$OUT/before/mister/"
cp "$HERE/build_softbench.sh" "$OUT/before/tools/"
git -C "$REPO" show "HEAD:${REL%tools/}mister/gfx_soft.cpp" > "$OUT/before/mister/gfx_soft.cpp"
bash "$OUT/before/tools/build_softbench.sh" "$SRC" "$OUT/b" > /dev/null
bash "$HERE/build_softbench.sh" "$SRC" "$OUT/a" > /dev/null
SYSROOT=$(arm-linux-gnueabihf-gcc -print-sysroot)
QEMU=$(command -v qemu-arm-static || command -v qemu-arm || true)
fail=0
run() {   # $1 = name, $2 = program, then env settings
    local name=$1 prog=$2; shift 2
    env "$@" $prog 6 "$OUT/ppm/$name.ppm" > "$OUT/ppm/$name.log" 2>&1 || { echo "FAILED to run: $name"; fail=1; }
}
same() {  # $1 = reference, $2 = other
    if cmp -s "$OUT/ppm/$1.ppm" "$OUT/ppm/$2.ppm"; then echo "same picture: $2"; else echo "DIFFERENT: $2 (against $1)"; fail=1; fi
}
for arch in pc arm; do
    if [ $arch = pc ]; then B="$OUT/b/softbench"; A="$OUT/a/softbench"
    else [ -n "$QEMU" ] || { echo "no qemu-arm: the ARM builds are in $OUT/b and $OUT/a, not run"; continue; }
         B="$QEMU -L $SYSROOT $OUT/b/softbench_arm"; A="$QEMU -L $SYSROOT $OUT/a/softbench_arm"; fi
    echo "--- $arch"
    run ${arch}_before "$B" X=1
    run ${arch}_after "$A" X=1;                         same ${arch}_before ${arch}_after
    run ${arch}_after_1thread "$A" TUROK_SOFT_THREADS=1; same ${arch}_before ${arch}_after_1thread
    run ${arch}_after_nostream "$A" TUROK_SOFT_STREAM=0; same ${arch}_before ${arch}_after_nostream
    for s in 64 128 160 208; do
        run ${arch}_after_share$s "$A" TUROK_SOFT_SHARE=$s; same ${arch}_before ${arch}_after_share$s
    done
    for i in 1 2 3; do run ${arch}_after_again$i "$A" X=1; same ${arch}_before ${arch}_after_again$i; done
done
md5sum "$OUT"/ppm/pc_before.ppm "$OUT"/ppm/arm_before.ppm 2>/dev/null | cut -c1-12
[ $fail = 0 ] && echo "PASS" || echo "FAIL"
exit $fail
