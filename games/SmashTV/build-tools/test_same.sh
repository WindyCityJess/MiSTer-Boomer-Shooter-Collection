#!/bin/bash
# Two builds of the port give the same pictures: each plays the scripted game (STV_AUTOPLAY) headless to several
# frame counts in a playfield, and the frames shown are compared byte for byte.
#   test_same.sh <program A> <program B> [--classic|--widescreen] [frame counts...]
# A program whose name ends in .arm or .stripped runs under qemu. PNGs of A's frames go to ~/smashtv/same/.
S=${STV_HOME:-$HOME/smashtv}
T=$(cd "$(dirname "$0")" && pwd)
A=$1; B=$2; MODE=${3:---widescreen}; shift 3 2> /dev/null
COUNTS=${*:-700 1500 2600 4000}
export PATH=$HOME/ionfury/bin:$PATH
SR=$(arm-linux-gnueabihf-gcc -print-sysroot)
run() { # program frames out
    local pre=""
    case "$1" in *.arm|*.stripped|*.arm.*) pre="qemu-arm-static -L $SR" ;; esac
    rm -rf "$3.data"
    STV_AUTOPLAY=1 $pre "$1" --rom="$S/rom/smashtv.zip" --data="$3.data" $MODE --frames=$2 --shot="$3" > /dev/null 2>&1
}
mkdir -p "$S/same"
bad=0
for n in $COUNTS; do
    run "$A" $n "$S/same/a_$n.ppm" &
    run "$B" $n "$S/same/b_$n.ppm" &
done
wait
for n in $COUNTS; do
    if cmp -s "$S/same/a_$n.ppm" "$S/same/b_$n.ppm"; then echo "frame $n: same"; else echo "frame $n: DIFFERENT"; bad=1; fi
    python3 "$T/ppm2png.py" "$S/same/a_$n.ppm" "$S/same/a_$n.png" 1 2
done
exit $bad
