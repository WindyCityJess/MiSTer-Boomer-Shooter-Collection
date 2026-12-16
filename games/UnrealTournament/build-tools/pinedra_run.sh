#!/bin/sh
# Unreal Tournament on the Pinedra GPU core (the GL1 render device, games/UnrealTournament/PINEDRA.md), started by
# Pinedra Collection's daemon through pinedra/cores.d/boomer_shooter_collection.txt. The game data and settings are
# the hybrid set's (jfSW_UT), as its launcher sets them. WindyCityJess, 2026-12-08.
G=/media/fat/games/dnk/jfSW_UT
cd "$G/pinedra" || exit 1
export HOME="$G" XDG_CONFIG_HOME="$G/config" XDG_DATA_HOME="$G/config"
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
# the ARM at 1000 MHz while the game runs (the driver sets it back at the end; 1200 was not stable on the SS1)
export PND_CPU_MHZ=${PND_CPU_MHZ:-1000}
# the entry's own settings (pinedra/settings/<slug>.cfg, the launcher's page for it): crt_240p=1 has the driver draw
# 240 lines for a 15 kHz CRT (PND_240P), vsync; the slug is the menu entry's name, lower case, other characters as _
PND_SLUG=$(sed -e 's/ (Pinedra)$//' /tmp/CORENAME 2> /dev/null | tr 'A-Z' 'a-z' | sed -e 's/[^a-z0-9][^a-z0-9]*/_/g' -e 's/^_//' -e 's/_$//')
[ -z "$PND_SLUG" ] || [ ! -f /media/fat/pinedra/settings.sh ] || . /media/fat/pinedra/settings.sh "$PND_SLUG" 2> /dev/null
export SURREAL_MISTER_MODE=${SURREAL_MISTER_MODE:-640x480}
# the visibility clipper's span buffer at the screen's size, not 2048x1080: the clipper's share of the game thread
# 19 % -> 12 % in a Deck16 deathmatch, the same picture (2026-12-13)
export SURREAL_CLIPRES=${SURREAL_CLIPRES:-$SURREAL_MISTER_MODE}
# the hybrid library on its Pinedra bridge (the pad, L4/R4, rumble; 2026-12-13): the game's own SDL sound writes
# /dev/MrAudio, so the library's audio thread stays off; a pad Main_MiSTer made player 2 to 6 plays too
export MISTER_HYBRID_PND_AUDIO=off
export MISTER_HYBRID_PND_ANYPAD=1
# Pinedra Collection's Cheats page (the OSD): shown with mask bit 0, which the daemon sets for its own games only;
# its lines onto the status bits MisterGamepad.cpp reads (God mode 33 and No clipping 34 flip at each press; Give
# all 56, Full health 57, Infinite ammo 58; UT has no next level) (2026-12-13)
export MISTER_HYBRID_PND_HIDE=1
# the OSD's L. / R. Stick Sensitivity lines into the fields MisterGamepad.cpp reads (28:26, 31:29) (2026-12-16)
export MISTER_HYBRID_PND_STICKS=${MISTER_HYBRID_PND_STICKS:-28:26,31:29}
export MISTER_HYBRID_BITMAP="0:0t,15:25,16:26t,107:27,108:28,109:29,5:30,6:31,33:62t,34:61t,56:60t,57:59t,58:58t,62:45,63:46,52:47"
export MISTER_FOV_LINE=1   # the collection's Field of View line (fov_line.py)
# aim assist for the pad: an enemy within this many degrees of the crosshair pulls the view (0: off)
export SURREAL_PAD_AUTOAIM=${SURREAL_PAD_AUTOAIM:-6}
# switches for a test (PINEDRA.md): SURREAL_PADLOG=1, MISTER_HYBRID_RUMBLELOG=1, PND_STATS=60, SURREAL_PROF=120
[ -f "$G/pinedra/env.sh" ] && . "$G/pinedra/env.sh"
# normal priority (SURREAL_PND_NICE): the game never waits for the screen (it is CPU-bound), and at -20 a CPU-bound
# game starved Main_MiSTer and every other program (Ion Fury on Pinedra, 2026-12-12)
exec nice -n ${SURREAL_PND_NICE:-0} taskset 0x03 ./surrealengine ${SURREAL_ARGS:-} "$G" > /tmp/surrealengine_pinedra.log 2>&1
