#!/bin/sh
# Ion Fury on the Pinedra GPU core (EDuke32's Polymost on fixed-function OpenGL 1.x, games/IonFury/PINEDRA.md),
# started by Pinedra Collection's daemon through pinedra/cores.d/boomer_shooter_collection.txt. Installed as
# games/dnk/EDuke32_FURY/pinedra/run.sh next to the program (fury). The game's data is the hybrid set's
# (games/dnk/EDuke32_FURY, or a USB drive's copy) through a search path; this folder keeps the Pinedra build's
# own settings (fury.cfg, settings.cfg) and saved games, apart from the hybrid build's 320x200 ones.
# Arguments go to the engine (-v1 -l1 -s2: episode 1, level 1, skill 2). WindyCityJess, 2026-12-12.
G=/media/fat/games/dnk/EDuke32_FURY
D=$(for d in /media/usb[0-7]/games/dnk/EDuke32_FURY "$G"; do [ -f "$d/fury.grp" ] && { echo "$d"; break; }; done)
[ -n "$D" ] || exit 1
P=$G/pinedra
cd "$P" || exit 1
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
# Pinedra Collection's settings (the size and refresh it shows, Show FPS, VSync)
# the entry's own settings (pinedra/settings/<slug>.cfg, written by the launcher's page for it: res, vsync, lstick,
# rstick, rumble): the slug is the menu entry's name without " (Pinedra)", lower case, other characters as _
PND_SLUG=$(sed -e 's/ (Pinedra)$//' /tmp/CORENAME 2> /dev/null | tr 'A-Z' 'a-z' | sed -e 's/[^a-z0-9][^a-z0-9]*/_/g' -e 's/^_//' -e 's/_$//')
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_SLUG:-fury}" 2> /dev/null
W=${pnd_w:-640}; H=${pnd_h:-480}
export PND_MODE=${PND_MODE:-${W}x$H}
# the ARM at 1000 MHz while the game runs (the driver sets it back at the end; 1200 was not stable on the SS1)
export PND_CPU_MHZ=${PND_CPU_MHZ:-1000}
# the 3D view on its own thread (the second CPU) while the game's thread runs the game's tics (2026-12-17): a tic
# takes 25-30 ms here and 30 are due a second, so on one thread the game ran at 13 tics a second (43 % of its
# speed) at 13 frames a second; with the view's thread the same frame rate at 87-100 % of the game's speed
# (PINEDRA.md). MISTER_PND_RENDERTHREAD=0 is the old way. MISTER_HYBRID_MAXTICS (2): the most game tics between two
# frames; 3 keeps the game at full speed in the heaviest views at about 11 frames a second instead of 13.
export MISTER_PND_RENDERTHREAD=${MISTER_PND_RENDERTHREAD:-1}
export MISTER_PND_RENDERCPU=${MISTER_PND_RENDERCPU:-1}
# the scripts' skybox view (EVENT_DISPLAYROOMS' showview) always on the view's thread (2026-12-20): Ion Fury's tics
# alone fill the game's thread (a tic takes 43 ms in E1L1's opening, 30 are due a second), so the view's thread,
# which has time to spare, takes the 18 ms a frame; E1L1: 19.7 -> 20.8 tics a second at the same 3.4 frames a second
export MISTER_PND_SHOWVIEWTHREAD=${MISTER_PND_SHOWVIEWTHREAD:-1}
# the logos and the title sequence play (MISTER_HYBRID_NOINTRO=1 skips them, as the hybrid set does): the main
# menu's painted background is set up by the title sequence, and was black without it (2026-12-12)
export MISTER_HYBRID_NOINTRO=${MISTER_HYBRID_NOINTRO:-0}
# the game writes its own sound (SDL's mraudio): the library's audio thread stays off
export MISTER_HYBRID_PND_AUDIO=off
# a pad Main_MiSTer made player 2 to 6 plays too (the game reads players 1 and 2; the bridge folds 3 to 6 into 2)
export MISTER_HYBRID_PND_ANYPAD=1
# OSD: the framework's lines (Reset, FPS) and Pinedra Collection's Cheats page onto the EDuke32 build's
# cheat bits (God mode 35, No clipping 36: on/off by each press; Give all = Everything 56, Next level 59)
# Game Speed and Difficulty (the Cheats page of the collection's core file, O[40:38] and O[43:41], 2026-12-15) go to
# the game's own bits of those lines: Game Speed 44:42, Difficulty 47:45
export MISTER_HYBRID_BITMAP="0:0t,15:25,16:26t,107:27,108:28,109:29,5:30,6:31,35:62t,36:61t,56:60t,59:57t,42:38,43:39,44:40,45:41,46:42,47:43"
# the Cheats page shows with mask bit 0, which Collection's daemon sets for its own games only (2026-12-13)
export MISTER_HYBRID_PND_HIDE=1
# L. / R. Stick Sensitivity of the hybrid core (status 28:26 and 31:29), which Pinedra's OSD cannot show: from the
# entry's settings file (pinedra/settings/<entry>.cfg: lstick=, rstick=, rumble=; without a line the OSD's own lines count)
export MISTER_HYBRID_PND_STICKS=${MISTER_HYBRID_PND_STICKS:-28:26,31:29}
# the size Polymost draws at, every start (a window: on the Pinedra GPU a window is the screen)
[ -f fury.cfg ] || printf '[Screen Setup]\nScreenBPP = 32\nScreenHeight = %s\nScreenMode = 0\nScreenWidth = %s\n' "$H" "$W" > fury.cfg
sed -i -e "s/^ScreenWidth = .*/ScreenWidth = $W/" -e "s/^ScreenHeight = .*/ScreenHeight = $H/" \
    -e "s/^ScreenBPP = .*/ScreenBPP = 32/" -e "s/^ScreenMode = .*/ScreenMode = 0/" fury.cfg
# the renderer's settings, every start (autoexec.cfg runs after settings.cfg): nearest texels without mipmaps
# (the Build look, and no mipmap work for the GPU), no precache (every texture of a level made at its load took
# the SS1's memory past its 491 MB: OOM, 2026-12-12; a texture is made when first drawn instead), the shade as
# the vertex colour, no compressed texture cache, no voxel models (their meshes came to ~657,000 vertices a frame in
# level 2, most of a second of the driver's time: sprites, as in the hybrid build; FURY_PND_VOXELS=1 draws them);
# auto aim on for the pad (cl_autoaim; FURY_PND_AUTOAIM=0 turns it off, 2026-12-13)
cat > autoexec.cfg << EOF
r_texfilter 0
r_precache 0
r_usetileshades 0
r_texcache 0
r_detailmapping 0
r_glowmapping 0
r_voxels ${FURY_PND_VOXELS:-0}
r_camrefreshdelay 60
cl_autoaim ${FURY_PND_AUTOAIM:-1}
EOF
[ -z "$pnd_fps" ] || echo "r_showfps $pnd_fps" >> autoexec.cfg
[ -z "$PND_VSYNC" ] || echo "r_swapinterval $PND_VSYNC" >> autoexec.cfg
# switches for a test (PINEDRA.md): MISTER_PND_SHOTS, MISTER_PND_QUIT, PND_HUD=1, PND_STATS=60
[ -f env.sh ] && . ./env.sh
# normal priority (FURY_PND_NICE): the game never waits for the screen (it is CPU-bound), and at -20 (the other
# Pinedra ports' setting) it starved Main_MiSTer and every other program for minutes (2026-12-12)
exec nice -n ${FURY_PND_NICE:-0} taskset 0x03 env -u HOME -u XDG_DATA_HOME "$P/fury" -usecwd -nosetup -j "$D" "$@" \
    > /tmp/fury_pinedra.log 2>&1
