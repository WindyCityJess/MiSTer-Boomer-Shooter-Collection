#!/bin/sh
# Alien Syndrome on the Pinedra GPU core. Work in progress: the first stage, playable.
# Started by Pinedra Collection's daemon through pinedra/cores.d/boomer_shooter_collection.txt.
# Installed as games/dnk/AlienSyndrome_PND/run.sh next to the program; the data files made by
# build-tools/make_port_data.py are in the same folder, or in games/dnk/AlienSyndrome_PND on a USB drive.
# Left stick or d-pad moves, right stick fires, A fires ahead, B fires without turning, R = option attack,
# Start on the second pad joins player 2; Start + Select held for 2 seconds ends it.
# WindyCityJess, 2026-12-19.
B=/media/fat/games/dnk/AlienSyndrome_PND
D=$(for d in /media/usb[0-7]/games/dnk/AlienSyndrome_PND "$B"; do [ -f "$d/stage00.bin" ] && { echo "$d"; break; }; done)
[ -n "$D" ] && [ -x "$B/as_view" ] || exit 1
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
export MISTER_HYBRID_JN="R,B,A,L,Y,X,Select,Start"
export MISTER_HYBRID_PND_ANYPAD=1
export MISTER_HYBRID_PND_HIDE=1
# 1000 MHz as the collection's other Pinedra entries (the driver restores 800 at exit)
export PND_CPU_MHZ=${PND_CPU_MHZ:-1000}
# switches for a test (see the top of as_view.c): AS_DIFF, AS_GOD, AS_WEAPON, AS_SCRIPT, AS_SECS ...
[ -f "$B/env.sh" ] && . "$B/env.sh"
exec "$B/as_view" "$D" > /tmp/aliensyndrome_pinedra.log 2>&1
