#!/bin/sh
# Alien Syndrome on the Pinedra GPU core. Work in progress: stage 0 and the two players, no game logic yet.
# Started by Pinedra Collection's daemon through pinedra/cores.d/boomer_shooter_collection.txt.
# Installed as games/dnk/AlienSyndrome_PND/run.sh next to the program and its data files
# (stage00.bin from build-tools/rw2bench.py, p1.bin and p2.bin from build-tools/rwchar.py pack,
# coll00.bin from build-tools/rwcoll.py).
# Left stick or d-pad runs player 1 around; Start + Select held for 2 seconds ends it.
# WindyCityJess, 2026-12-18.
B=/media/fat/games/dnk/AlienSyndrome_PND
D=$(for d in /media/usb[0-7]/games/dnk/AlienSyndrome_PND "$B"; do [ -f "$d/stage00.bin" ] && { echo "$d"; break; }; done)
[ -n "$D" ] && [ -x "$B/as_view" ] || exit 1
cd "$D" || exit 1
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
export MISTER_HYBRID_JN="R,B,A,L,Y,X,Select,Start"
export MISTER_HYBRID_PND_ANYPAD=1
export MISTER_HYBRID_PND_HIDE=1
export AS_SECS=${AS_SECS:-86400}
# 1000 MHz as the collection's other Pinedra entries (the driver restores 800 at exit)
export PND_CPU_MHZ=${PND_CPU_MHZ:-1000}
# switches for a test: AS_DEMO=1, AS_DIST, AS_VSYNC
[ -f "$B/env.sh" ] && . "$B/env.sh"
exec "$B/as_view" stage00.bin p1.bin p2.bin coll00.bin > /tmp/aliensyndrome_pinedra.log 2>&1
