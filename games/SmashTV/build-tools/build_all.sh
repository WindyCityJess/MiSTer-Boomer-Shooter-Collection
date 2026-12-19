#!/bin/bash
# The whole build of the MiSTer program, with its checks: the plain ARM build, checked against the unpatched PC
# reference over a scripted game; then the profile-guided one (instrumented build, training under qemu, final
# build), checked the same way. About an hour. Results: ~/smashtv/out/smashtv.arm.plain.stripped and
# ~/smashtv/out/smashtv.arm.pgo.stripped (the one to install when its check says "same").
# build_all.sh [nopgo]
set -e
T=$(cd "$(dirname "$0")" && pwd)
S=${STV_HOME:-$HOME/smashtv}
cd "$T"
[ -x "$S/out/smashtv.pc-ref" ] || STV_NOLEAN=1 STV_TAG=-ref bash build_stv.sh pc | tail -1
REBUILD=1 bash build_stv.sh arm | tail -2
cp "$S/out/smashtv.arm" "$S/out/smashtv.arm.plain"; cp "$S/out/smashtv.arm.stripped" "$S/out/smashtv.arm.plain.stripped"
bash test_same.sh "$S/out/smashtv.arm.plain.stripped" "$S/out/smashtv.pc-ref" --widescreen 2500 4500 && echo "PLAIN wide OK"
bash test_same.sh "$S/out/smashtv.arm.plain.stripped" "$S/out/smashtv.pc-ref" --classic 2500 4500 && echo "PLAIN classic OK"
[ "$1" = nopgo ] && exit 0
STV_PGO=gen bash build_stv.sh arm | tail -1
bash pgo_train.sh 5000
STV_PGO=use REBUILD=1 bash build_stv.sh arm | tail -2
cp "$S/out/smashtv.arm" "$S/out/smashtv.arm.pgo"; cp "$S/out/smashtv.arm.stripped" "$S/out/smashtv.arm.pgo.stripped"
bash test_same.sh "$S/out/smashtv.arm.pgo.stripped" "$S/out/smashtv.pc-ref" --widescreen 2500 4500 && echo "PGO wide OK"
bash test_same.sh "$S/out/smashtv.arm.pgo.stripped" "$S/out/smashtv.pc-ref" --classic 2500 4500 && echo "PGO classic OK"
