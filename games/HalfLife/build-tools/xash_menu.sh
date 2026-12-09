#!/bin/bash
# Half-Life's main menu on the PC against fakecore, for profiling (WindyCityJess, with AI assistance, 2026-12-08).
# usage: xash_menu.sh <xash3d binary> <game: valve|bshift> <tag> [callgrind|plain] [dialog]
#   plain: 40 s of menu with MISTER_HYBRID_FPSLOG=1, shots at fields 1500 and 2100 (-> ~/menuperf/out/<tag>_*.png)
#   callgrind: valgrind, collection switched on after the menu is up, 1200 fields of it
#   dialog: Esc at the main menu (the quit question over it), as the SS1 sweep did
BIN=$1; GAME=$2; TAG=$3; MODE=${4:-plain}; DIALOG=${5:-}
X=$HOME/xash3d-mister; OUT=$HOME/menuperf/out; mkdir -p $OUT
DATA=$HOME/xash3d-data    # the game data from the SS1; our PC libraries and extras.pk3 come from RODIR
RODIR=${RODIR-$HOME/xash3d-mister/build/host/games}
SHM=/tmp/xash_shm_$TAG; rm -f $SHM
rm -f $OUT/${TAG}_a.ppm $OUT/${TAG}_b.ppm
SCRIPT=$OUT/${TAG}_script.txt
{
  [ -n "$WAITSCREEN" ] && echo "waitscreen"
  echo "wait ${W1:-1300}"
  [ -n "$DIALOG" ] && { echo "key 76 1"; echo "wait 1"; echo "key 76 0"; }
  echo "wait ${W3:-200}"
  echo "shot $OUT/${TAG}_a.ppm"
  echo "wait ${W2:-600}"
  echo "shot $OUT/${TAG}_b.ppm"
  echo "wait 100000"
} > $SCRIPT
FAKECORE_LACE=1 FAKECORE_FLICKER=1 ${FAKECORE:-$HOME/menuperf/fakecore_xash} $SHM $SCRIPT /dev/null > $OUT/${TAG}_fakecore.log 2>&1 &
FC=$!
sleep 1
cd $DATA
export MISTER_HYBRID_SHM=$SHM MISTER_HYBRID_CORE=Xash3D MISTER_HYBRID_FPSLOG=1 MISTER_HYBRID_PACE=1 XASH3D_BASEDIR=$DATA XASH3D_RODIR=$RODIR XASH3D_GAME=$GAME
export SDL_AUDIODRIVER=dummy
[ -z "$RODIR" ] && unset XASH3D_RODIR
case $MODE in
plain)
  timeout 60 $BIN -ref soft -windowed > $OUT/${TAG}.log 2>&1 ;;
callgrind)
  valgrind --tool=callgrind --instr-atstart=no --separate-threads=yes --cache-sim=yes \
    --I1=32768,4,32 --D1=32768,4,32 --LL=524288,8,32 \
    --callgrind-out-file=$OUT/${TAG}.cg.%p.out $BIN -ref soft -windowed > $OUT/${TAG}.log 2>&1 &
  VG=$!
  # on once the menu is up (fakecore's field count), off and out after 1200 more fields
  until [ -f $OUT/${TAG}_a.ppm ]; do sleep 2; kill -0 $VG 2>/dev/null || break; done
  callgrind_control -i on $VG > /dev/null
  until [ -f $OUT/${TAG}_b.ppm ]; do sleep 2; kill -0 $VG 2>/dev/null || break; done
  callgrind_control -d $VG > /dev/null
  kill $VG; wait $VG ;;
esac
kill $FC 2>/dev/null; wait $FC 2>/dev/null
rm -f $SHM
grep "mister: .*frames\|stretch cache" $OUT/${TAG}.log | tail -8
