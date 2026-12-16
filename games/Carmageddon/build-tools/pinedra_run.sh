#!/bin/sh
# Carmageddon on the Pinedra GPU core (BRender's glrend with its fixed-function OpenGL path,
# games/Carmageddon/PINEDRA.md), started by Pinedra Collection's daemon through
# pinedra/cores.d/boomer_shooter_collection.txt. Installed as games/dnk/Dethrace/pinedra/run.sh next to the
# binary. The game data, settings and saved games are the hybrid set's (games/dnk/Dethrace, or a USB drive's
# copy), as its launcher has them. DETHRACE_PND_GAME=SPLAT for the Splat Pack. WindyCityJess, 2026-12-09.
G=/media/fat/games/dnk/Dethrace
D=$(for d in /media/usb[0-7]/games/dnk/Dethrace "$G"; do [ -d "$d" ] && { echo "$d"; break; }; done)
cd "$D" || exit 1
mkdir -p config saves
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
export XDG_CONFIG_HOME="$D/config"
# the Dethrace core's default buttons, by name (the library moves Pinedra's A, B, X, Y... onto them)
export MISTER_HYBRID_JN="B,Y,A,X,L,Select,R,Start"
# the library puts Pinedra's buttons in that order itself (its bridge, since 2026-12-14), so the program's own move
# (pnd_pad) is off: with both, A reached the menus as Change View and confirmed nothing (2026-12-15)
export DETHRACE_PND_PADMAP=0
export DETHRACE_PND_GAME=${DETHRACE_PND_GAME:-CARMA}
# Pinedra Collection's Cheats page (the OSD): shown with mask bit 0 (the daemon sets it for its own games only); its
# lines onto the bits the game reads: God mode 29 (invulnerable; each press flips it), Full health 56 (instant
# repair), Give all 57 (10000 credits), Next level 58 (the lap finished) (2026-12-13)
export MISTER_HYBRID_PND_HIDE=1
export MISTER_HYBRID_BITMAP="0:0t,15:25,16:26t,107:27,108:28,109:29,5:30,6:31,29:62t,56:59t,57:60t,58:57t,62:45,63:46,52:47"
export MISTER_FOV_LINE=1   # the collection's Field of View line: its "16:9 Wide" value (carma_wide.py)
# the ARM at 1000 MHz while the game runs (the driver sets it back at the end; 1200 was not stable on the SS1)
export PND_CPU_MHZ=${PND_CPU_MHZ:-1000}
# the entry's own settings (pinedra/settings/<slug>.cfg, the launcher's page for it): crt_240p=1 has the driver draw
# 240 lines for a 15 kHz CRT (PND_240P), vsync; the slug is the menu entry's name, lower case, other characters as _
PND_SLUG=$(sed -e 's/ (Pinedra)$//' /tmp/CORENAME 2> /dev/null | tr 'A-Z' 'a-z' | sed -e 's/[^a-z0-9][^a-z0-9]*/_/g' -e 's/^_//' -e 's/_$//')
[ -z "$PND_SLUG" ] || [ ! -f /media/fat/pinedra/settings.sh ] || . /media/fat/pinedra/settings.sh "$PND_SLUG" 2> /dev/null
# the 2D (HUD, pratcam, menus) with the 320x200 art over the 640x480 3D: 60 fps in a race instead of ~55 (WindyCityJess, 2026-12-10)
export DETHRACE_GL1_HUD_LOWRES=${DETHRACE_GL1_HUD_LOWRES:-1}
# switches for a test (PINEDRA.md): PND_HUD=1, PND_STATS=60, DETHRACE_GL1_STATS=300, DETHRACE_PND_VSYNC=0
[ -f "$G/pinedra/env.sh" ] && . "$G/pinedra/env.sh"
exec nice -n -20 taskset 0x03 env -u HOME -u XDG_DATA_HOME "$G/pinedra/Dethrace" --dir "$D" --opengl \
    > /tmp/dethrace_pinedra.log 2>&1
