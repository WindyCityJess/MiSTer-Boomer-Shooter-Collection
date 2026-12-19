#!/bin/bash
# Profile-guided optimization, the training run: the instrumented ARM program (STV_PGO=gen build_stv.sh arm) plays
# the scripted game (STV_AUTOPLAY: coin, start, move and fire) in both playfields under qemu and leaves its profile
# in ~/smashtv/obj-arm-pgo/*.gcda.
# pgo_train.sh [frames each]   then: STV_PGO=use build_stv.sh arm
S=${STV_HOME:-$HOME/smashtv}
N=${1:-5000}
export PATH=$HOME/ionfury/bin:$PATH
SR=$(arm-linux-gnueabihf-gcc -print-sysroot)
for mode in classic widescreen; do
    rm -rf "$S/pgo-data-$mode"
    STV_AUTOPLAY=1 qemu-arm-static -L "$SR" "$S/out/smashtv.arm.pgogen" --rom="$S/rom/smashtv.zip" \
        --data="$S/pgo-data-$mode" --$mode --frames=$N 2>&1 | tail -1 &
done
wait
ls "$S/obj-arm-pgo"/*.gcda | wc -l
