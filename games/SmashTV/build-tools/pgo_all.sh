#!/bin/bash
# The profile-guided ARM build from scratch, about 50 minutes: instrumented build, training (scripted game in both
# playfields under qemu), final build, checks against the pristine PC reference (build it first:
# STV_REF=1 build_stv.sh pc). The front end is taken as a snapshot at the start, so it can be edited meanwhile;
# afterwards `STV_PGO=use build_stv.sh arm` relinks with the current one.
# Result: ~/smashtv/out/smashtv.arm.pgo(.stripped); log ~/smashtv/pgo_all.log
T=$(cd "$(dirname "$0")" && pwd)
S=${STV_HOME:-$HOME/smashtv}
FRONT=${STV_FRONT:-$(cd "$T/../../.." && pwd)/_local/SmashTV/mister/mister_main.cpp}
cp "$FRONT" "$S/mister_main.snapshot.cpp"
export STV_FRONT=$S/mister_main.snapshot.cpp
cd "$T"
{
    STV_PGO=gen bash build_stv.sh arm | tail -1
    bash pgo_train.sh 6000
    STV_PGO=use REBUILD=1 bash build_stv.sh arm | tail -2
    cp "$S/out/smashtv.arm" "$S/out/smashtv.arm.pgo"; cp "$S/out/smashtv.arm.stripped" "$S/out/smashtv.arm.pgo.stripped"
    echo "== classic"; bash test_same.sh "$S/out/smashtv.arm.pgo.stripped" "$S/out/smashtv.pc-ref" --classic 2500 4500
    echo "== widescreen, coverage on"
    STV_COVERAGE=1 bash test_same.sh "$S/out/smashtv.arm.pgo.stripped" "$S/out/smashtv.pc-ref" --widescreen 2500 4500
    echo "PGO BUILD FINISHED"
} > "$S/pgo_all.log" 2>&1
tail -12 "$S/pgo_all.log"
