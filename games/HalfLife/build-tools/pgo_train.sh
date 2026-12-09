#!/bin/bash
# PGO training of the ARM engine under qemu-arm against fakecore (the counts in /tmp/xash3d-pgo), the scenes of
# tools/benchmark.sh plus the main menus. usage: pgo_train.sh <instrumented ARM xash3d> [seconds per scene]
BIN=$1; SECS=${2:-75}
SR=$($HOME/ionfury/bin/arm-linux-gnueabihf-gcc -print-sysroot)
OUT=$HOME/menuperf/out/pgo; mkdir -p $OUT
DATA=$HOME/xash3d-data
run() { # <tag> <game> <args...>
  local TAG=$1 GAME=$2; shift 2
  local SHM=/tmp/xash_pgo_$TAG; rm -f $SHM
  printf 'wait 100000\n' > $OUT/$TAG.script
  FAKECORE_LACE=1 FAKECORE_FLICKER=1 $HOME/menuperf/fakecore_xash $SHM $OUT/$TAG.script /dev/null > $OUT/$TAG.fc.log 2>&1 &
  local FC=$!
  sleep 1
  ( cd $DATA && MISTER_HYBRID_SHM=$SHM MISTER_HYBRID_CORE=Xash3D XASH3D_BASEDIR=$DATA XASH3D_GAME=$GAME SDL_AUDIODRIVER=dummy \
      timeout -s TERM $SECS qemu-arm-static -L $SR $BIN -ref soft -windowed "$@" > $OUT/$TAG.log 2>&1 )
  echo "$TAG rc=$?"
  kill $FC 2>/dev/null; wait $FC 2>/dev/null; rm -f $SHM
}
run menu_hl valve
run menu_bs bshift
for S in calm:c1a0 tram:c0a0 monsters:c2a4a glass:c1a1b models:c1a1f water:c2a2a; do
  run ${S%%:*} valve +map ${S#*:}
done
run bs_tram bshift +map ba_tram1
ls /tmp/xash3d-pgo | head; find /tmp/xash3d-pgo -name "*.gcda" | wc -l
