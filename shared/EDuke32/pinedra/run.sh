#!/bin/sh
# An EDuke32 set (NAM, WWII GI, the Duke Nukem 3D mods...) on the Pinedra GPU core: the Duke game of the Ion Fury
# Pinedra build (games/IonFury/PINEDRA.md; "GAME=duke build.sh arm": Polymost on fixed-function OpenGL 1.x), started
# by Pinedra Collection's daemon through pinedra/cores.d/boomer_shooter_collection.txt and a one-line script per set
# (sets/<SET>.sh). Installed as games/dnk/EDuke32_PND/run.sh next to the program (eduke32).
#   run.sh <SET> [engine arguments]     SET: the hybrid set's folder name, e.g. EDuke32_NAM
# The game's data is the hybrid set's folder (or a USB drive's copy), through a search path, and its arguments are the
# hybrid launcher's (danik_hybrid_launch.sh's eduke32 line: -game_dir, -x, -h, -mh, a start level). The set's
# pinedra/ folder keeps this build's own settings and saved games. WindyCityJess, 2026-12-13.
SET=$1; shift
[ -n "$SET" ] || exit 1
B=/media/fat/games/dnk/EDuke32_PND
# Platoon Leader is an add-on in WWII GI's folder (its hybrid launcher runs there too)
DS=$SET; [ "$SET" = EDuke32_PLATOONL ] && DS=EDuke32_WW2GI
# the Duke Nukem 3D add-ons (Duke It Out in D.C., Life's a Beach, Nuclear Winter, Duke!ZONE II, Penthouse Paradise)
# are in Duke Nukem 3D's folder, as on the hybrid core, and are picked by the set's name (2026-12-16)
GRPARG=
case "$SET" in
    EDuke32_DC) DS=EDuke32; GRPARG="-gamegrp dukedc.grp" ;;
    EDuke32_VACA) DS=EDuke32; GRPARG="-gamegrp vacation.grp" ;;
    EDuke32_NW) DS=EDuke32; GRPARG="-gamegrp nwinter.grp" ;;
    EDuke32_DZ2) DS=EDuke32; GRPARG="-gamegrp DUKEZONE2.GRP" ;;
    EDuke32_PP) DS=EDuke32; GRPARG="-gamegrp PENTHOUS.ZIP" ;;
esac
# (the add-on by its file: the library's pick by MISTER_HYBRID_GAME did not happen in this build on the SS1,
# 2026-12-16; the id is still given for when it does)
[ -z "$GRPARG" ] || export MISTER_HYBRID_GAME=${SET#EDuke32_}
# Platoon Leader shares WWII GI's folder the same way (it started WWII GI until 2026-12-16)
[ "$SET" = EDuke32_PLATOONL ] && export MISTER_HYBRID_GAME=PLATOONL
G=/media/fat/games/dnk/$DS
D=$(for d in /media/usb[0-7]/games/dnk/$DS "$G"; do [ -d "$d" ] && { echo "$d"; break; }; done)
[ -n "$D" ] || exit 1
P=$G/pinedra; [ "$DS" = "$SET" ] || P=$G/pinedra-$SET
mkdir -p "$P" && cd "$P" || exit 1
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
# the game of this set by its name, as on the hybrid core (the library reads the set name from the core's name
# there; here the core is Pinedra Collection's): MiSTer_SelectGroup() picks Platoon Leader, an add-on, by it
export MISTER_HYBRID_SET=$SET   # not MISTER_HYBRID_CORE: the library then looks for that core and stays closed (no rumble, paddles, cheats; 2026-12-14)
# the set's own switches (no intro, cheats at every skill, a mod's 2D clamp...), without the software renderer's
[ -f "$G/eduke32_env.sh" ] && . "$G/eduke32_env.sh"
unset MISTER_HYBRID_RENDERTHREAD MISTER_HYBRID_MAXTICS MISTER_HYBRID_PACE
# sets whose scripts were written for the hybrid core's 320-wide screen (pixel bounds in their text commands)
case "$SET" in EDuke32_PAINTBRAWL) export MISTER_PND_CONSCREEN320=1 ;; esac
# the hybrid launcher's arguments after -nosetup; a mod's folder by its full path (this folder is not the data's)
ARGS=$(grep -v '^ *#' "/media/fat/games/dnk/$SET/danik_hybrid_launch.sh" 2> /dev/null | grep -m1 '/eduke32" .*-nosetup' | sed -e 's/.*-nosetup//' -e 's/>>.*//')
ARGS=$(echo "$ARGS" | sed "s#-game_dir \([^ /][^ ]*\)#-game_dir $D/\1#")
# Pinedra Collection's settings (the size and refresh it shows, Show FPS, VSync)
# the entry's own settings (pinedra/settings/<slug>.cfg, written by the launcher's page for it: res, vsync, lstick,
# rstick, rumble): the slug is the menu entry's name without " (Pinedra)", lower case, other characters as _
PND_SLUG=$(sed -e 's/ (Pinedra)$//' /tmp/CORENAME 2> /dev/null | tr 'A-Z' 'a-z' | sed -e 's/[^a-z0-9][^a-z0-9]*/_/g' -e 's/^_//' -e 's/_$//')
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_SLUG:-eduke32}" 2> /dev/null
W=${pnd_w:-640}; H=${pnd_h:-480}
export PND_MODE=${PND_MODE:-${W}x$H}
# the ARM at 1000 MHz while the game runs (the driver sets it back at the end; 1200 was not stable on the SS1)
export PND_CPU_MHZ=${PND_CPU_MHZ:-1000}
# the 3D view on its own thread (the second CPU) while the game is dropping tics (games/IonFury/PINEDRA.md,
# 2026-12-17): a set with heavy scripts ran slower than its real speed (WWII GI Platoon: 22 of 30 tics a second at
# 34 frames; with the thread 30 at 30). auto: only while three or more tics are dropped in two seconds, and back on
# one thread when a tic and a view together take under 24 ms (NAM stays on one thread: 47 frames a second against
# 32 with the thread). 0: never, 1: always.
export MISTER_PND_RENDERTHREAD=${MISTER_PND_RENDERTHREAD:-auto}
export MISTER_PND_RENDERCPU=${MISTER_PND_RENDERCPU:-1}
# the game writes its own sound (SDL's mraudio): the library's audio thread stays off
export MISTER_HYBRID_PND_AUDIO=off
# a pad Main_MiSTer made player 2 to 6 plays too
export MISTER_HYBRID_PND_ANYPAD=1
# OSD: the framework's lines and Pinedra Collection's Cheats page (shown with mask bit 0) onto the EDuke32 build's
# cheat bits (God mode 35, No clipping 36: on/off by each press; Give all = Everything 56, Next level 59)
export MISTER_HYBRID_PND_HIDE=1
# L. / R. Stick Sensitivity of the hybrid core (status 28:26 and 31:29), which Pinedra's OSD cannot show: from the
# entry's settings file (pinedra/settings/<entry>.cfg: lstick=, rstick=, rumble=; without a line the OSD's own lines count)
export MISTER_HYBRID_PND_STICKS=${MISTER_HYBRID_PND_STICKS:-28:26,31:29}
# Game Speed and Difficulty (the Cheats page of the collection's core file, O[40:38] and O[43:41], 2026-12-15) go to
# the game's own bits of those lines: Game Speed 44:42, Difficulty 47:45
export MISTER_HYBRID_BITMAP="0:0t,15:25,16:26t,107:27,108:28,109:29,5:30,6:31,35:62t,36:61t,56:60t,59:57t,42:38,43:39,44:40,45:41,46:42,47:43"
# the size Polymost draws at, every start (a window: on the Pinedra GPU a window is the screen)
[ -f eduke32.cfg ] || printf '[Screen Setup]\nScreenBPP = 32\nScreenHeight = %s\nScreenMode = 0\nScreenWidth = %s\n' "$H" "$W" > eduke32.cfg
sed -i -e "s/^ScreenWidth = .*/ScreenWidth = $W/" -e "s/^ScreenHeight = .*/ScreenHeight = $H/" \
    -e "s/^ScreenBPP = .*/ScreenBPP = 32/" -e "s/^ScreenMode = .*/ScreenMode = 0/" eduke32.cfg
# the renderer's settings, every start, as Ion Fury's (games/IonFury/pinedra/run.sh): nearest texels, no precache
# (memory), no texture cache, no voxel models unless EDUKE32_PND_VOXELS=1; auto aim on for the pad
cat > autoexec.cfg << EOF
r_texfilter 0
r_precache 0
r_usetileshades 0
r_texcache 0
r_detailmapping 0
r_glowmapping 0
r_voxels ${EDUKE32_PND_VOXELS:-0}
r_camrefreshdelay 60
cl_autoaim ${EDUKE32_PND_AUTOAIM:-1}
EOF
[ -z "$pnd_fps" ] || echo "r_showfps $pnd_fps" >> autoexec.cfg
[ -z "$PND_VSYNC" ] || echo "r_swapinterval $PND_VSYNC" >> autoexec.cfg
# switches for a test: MISTER_PND_SHOTS, MISTER_PND_QUIT, PND_HUD=1, PND_STATS=60
[ -f "$B/env.sh" ] && . "$B/env.sh"
exec nice -n ${EDUKE32_PND_NICE:-0} taskset 0x03 env -u HOME -u XDG_DATA_HOME "$B/eduke32" ${MISTER_HYBRID_ARGS:-} \
    -usecwd -nosetup -j "$D" $GRPARG $ARGS "$@" > /tmp/eduke32_pinedra.log 2>&1
