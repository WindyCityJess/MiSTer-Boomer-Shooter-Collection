#!/bin/sh
# Carmageddon II: Carpocalypse Now on the Pinedra GPU core (Carpocalypse2 with the MiSTer platform and BRender's
# glrend on its fixed-function OpenGL path, games/Carmageddon2/PINEDRA.md), started by Pinedra Collection's daemon
# through pinedra/cores.d/boomer_shooter_collection.txt (install_on_ss1.sh beside this file). It goes to
# games/dnk/Carmageddon2/pinedra/run.sh next to the binary (pinedra/Carmageddon2). The game data is the GOG
# release's DATA folder (and its music as MUSIC/Track02.ogg .. Track08.ogg) in games/dnk/Carmageddon2, or a USB
# drive's copy; the game writes its options and saved games into DATA. WindyCityJess, 2026-12-29.
G=/media/fat/games/dnk/Carmageddon2
D=$(for d in /media/usb[0-7]/games/dnk/Carmageddon2 "$G"; do [ -d "$d/DATA" ] && { echo "$d"; break; }; done)
[ -n "$D" ] || { echo "no DATA folder in $G" > /tmp/carmageddon2_pinedra.log; exit 1; }
cd "$D" || exit 1
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
# the pad's buttons in the order the program reads them (mister_input.c): Accelerate, Brake, Handbrake, Change
# View, Repair, Recover, Map, Pause; the library moves Pinedra's A, B, X, Y, L, R, Select, Start onto them
# (B accelerates, Y brakes, A is the handbrake, X the view, L repairs, Select recovers, R the map, Start pauses)
export MISTER_HYBRID_JN="B,Y,A,X,L,Select,R,Start"
# the ARM at 1000 MHz while the game runs (the driver sets it back at the end; 1200 was not stable on the SS1)
export PND_CPU_MHZ=${PND_CPU_MHZ:-1000}
# the entry's own settings (pinedra/settings/<slug>.cfg, the launcher's page for it): crt_240p, vsync; the slug is
# the menu entry's name, lower case, other characters as _
PND_SLUG=$(sed -e 's/ (Pinedra)$//' /tmp/CORENAME 2> /dev/null | tr 'A-Z' 'a-z' | sed -e 's/[^a-z0-9][^a-z0-9]*/_/g' -e 's/^_//' -e 's/_$//')
[ -z "$PND_SLUG" ] || [ ! -f /media/fat/pinedra/settings.sh ] || . /media/fat/pinedra/settings.sh "$PND_SLUG" 2> /dev/null
# the two Smacker films (the intro): off. They do not play on this path (PINEDRA.md, "Later the same evening": the
# film's player ends the game); C2_CUTSCENES=1 with C2_INTRO=1 in pinedra/env.sh runs the opening film for a trial
C2_ARGS=-NOCUTSCENES
# switches for a test (PINEDRA.md): PND_HUD=1, PND_STATS=60, C2_MISTER_STATS=1, C2_GL1_STATS=300, C2_MISTER_VSYNC=0,
# C2_MISTER_FPS=0, C2_GL1_TRACK=0, C2_GL1_SORT=0, C2_GL1_MIPMAPS=0, C2_GL1_FILTER=nearest, C2_GL1_FOG=0,
# C2_GL1_BATCH=96, C2_GL1_BATCH_AB=1, C2_GL1_DIRECT=0, C2_MISTER_ANALOG=0
[ -f "$G/pinedra/env.sh" ] && . "$G/pinedra/env.sh"
[ "$C2_CUTSCENES" = 1 ] && C2_ARGS=
# no raised priority: at nice -20 the first trial left the MiSTer with no idle time at all, its main program at 40 %
# and logins timing out (2026-12-29). C2_NICE in pinedra/env.sh for a test
exec nice -n ${C2_NICE:-0} env -u HOME -u XDG_DATA_HOME "$G/pinedra/Carmageddon2" $C2_ARGS \
    > /tmp/carmageddon2_pinedra.log 2>&1
