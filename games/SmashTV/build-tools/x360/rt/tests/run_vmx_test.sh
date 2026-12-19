#!/bin/bash
# run_vmx_test.sh: WSL, builds and runs rt/tests/vmx_test.c: the fast vector helpers (rt/ppc_vmx.c) against their
# first version (ppc_vmx_old.c), on the PC and, under qemu, as the MiSTer's ARM build (NEON, and the portable C
# compiled for the ARM too). Build products go to ~/x360recomp/vmx_work, nothing else is touched.
#   bash run_vmx_test.sh [cases per function, default 20000]     exit code 0 = every build passed
#   bash run_vmx_test.sh bench [million calls]                   PC only: times the hot functions, old and new
#   VMX_NEW=/path/to/ppc_vmx.c bash run_vmx_test.sh              tests another copy of the file
# MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
RT=$(cd "$HERE/.." && pwd)
NEW=${VMX_NEW:-$RT/ppc_vmx.c}
W=~/x360recomp/vmx_work
ARMCC=~/ionfury/bin/arm-linux-gnueabihf-gcc
ARMFLAGS="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard"
WARN="-Wall -Wextra -Wno-unused-parameter -Wno-unused-function -fno-strict-aliasing"
mkdir -p $W

# build <output> <compiler> <flags of the helpers, as the build scripts use> <more flags>
build() {
    out=$1; cc=$2; opt=$3; shift 3
    $cc $opt $WARN "$@" -I"$RT" -c "$NEW" -o $W/$out.new.o
    $cc $opt -w "$@" -I"$RT" -I"$HERE" -c "$HERE/ppc_vmx_old.c" -o $W/$out.old.o
    $cc -O2 $WARN "$@" -I"$RT" -c "$HERE/vmx_test.c" -o $W/$out.test.o
    $cc "$@" -o $W/$out $W/$out.test.o $W/$out.new.o $W/$out.old.o -lm
}

if [ "$1" = bench ]; then
    build vmx_bench.pc-O1 gcc "-O1 -g"
    build vmx_bench.pc-O2 gcc "-O2"
    echo "== PC, -O1 (as build_pc.sh compiles the helpers)"; $W/vmx_bench.pc-O1 bench ${2:-20}
    echo "== PC, -O2"; $W/vmx_bench.pc-O2 bench ${2:-20}
    exit 0
fi

CASES=${1:-20000}
status=0
build vmx_test.pc-O1 gcc "-O1 -g"
build vmx_test.pc-O2 gcc "-O2"
build vmx_test.arm-neon $ARMCC "-O2" $ARMFLAGS -static
build vmx_test.arm-portable $ARMCC "-O2" $ARMFLAGS -static -DVX_PORTABLE
QEMU="qemu-arm-static -L $($ARMCC -print-sysroot)"
for t in "$W/vmx_test.pc-O1" "$W/vmx_test.pc-O2" "$QEMU $W/vmx_test.arm-neon" "$QEMU $W/vmx_test.arm-portable"; do
    echo "== $t"
    if $t $CASES > $W/last.log 2>&1; then tail -1 $W/last.log; else status=1; grep -A12 FAILED $W/last.log | head -60; tail -1 $W/last.log; fi
    cp -f $W/last.log "$W/$(basename ${t##* }).log"
done
[ $status = 0 ] && echo "run_vmx_test: all builds passed" || echo "run_vmx_test: FAILURES (logs in $W)"
exit $status
