#!/bin/sh
# Blood, Redneck Rampage, PowerSlave and Shadow Warrior on the Pinedra GPU core: NBlood's programs (nblood, rednukem,
# pcexhumed, voidsw) built as the Ion Fury Pinedra build is (Polymost on fixed-function OpenGL 1.x, POLYMOST_GL1,
# games/IonFury/PINEDRA.md; games/Blood/PINEDRA.md), started by Pinedra Collection's daemon through
# pinedra/cores.d/boomer_shooter_collection.txt and a one-line script per game (sets/<KEY>.sh). Installed as
# games/dnk/NBlood_PND/run.sh next to the programs.
#   run.sh <KEY> [engine arguments]   KEY: BLOOD, CP (Cryptic Passage), RR, RRRA, EX (PowerSlave), SW, WT, TD,
#                                     TW (TekWar), WH (Witchaven; this engine does not run Witchaven II)
# The game's data is the hybrid set's (games/dnk/NBloodD: Blood/, Redneck/, PowerSlave/; games/dnk/jfSW for Shadow
# Warrior), or a USB drive's copy, through search paths; a pinedra/ folder beside the data keeps this build's own
# settings and saved games. WindyCityJess, 2026-12-13.
KEY=$1; shift
B=/media/fat/games/dnk/NBlood_PND
first() { for d in "$@"; do [ -d "$d" ] && { echo "$d"; return; }; done; }
N=$(first /media/usb[0-7]/games/dnk/NBloodD /media/fat/games/dnk/NBloodD)
S=$(first /media/usb[0-7]/games/dnk/jfSW /media/fat/games/dnk/jfSW)
A=/media/fat/games/dnk/NBloodD   # the .pk3 files of the programs
EXTRA=
case "$KEY" in
    BLOOD) PROG=nblood;    DATA=$N/Blood;      P=$DATA/pinedra;      PATHS="-j=$DATA -j=$A" ;;
    CP)    PROG=nblood;    DATA=$N/Blood;      P=$DATA/pinedra-cp;   PATHS="-j=$DATA -j=$A"; EXTRA="-ini CRYPTIC.INI" ;;
    RR|RRRA)
           PROG=rednukem;  DATA=$N/Redneck;    P=$DATA/$KEY/pinedra; PATHS="-j $DATA/$KEY -j $DATA -j $A"
           # the game's GRP by its size, whatever its name (as the hybrid launcher, src/nblood.c)
           want=141174222; [ "$KEY" = RRRA ] && want=191798609
           for f in "$DATA"/*.[gG][rR][pP]; do [ "$(stat -c %s "$f" 2> /dev/null)" = "$want" ] && export DUKE3DGRP=$(basename "$f"); done ;;
    EX)    PROG=pcexhumed; DATA=$N/PowerSlave; P=$DATA/pinedra;      PATHS="-j $DATA -j $A" ;;
    SW)    PROG=voidsw;    DATA=$S;            P=$DATA/pinedra;      PATHS="-j$DATA" ;;
    WT)    PROG=voidsw;    DATA=$S;            P=$DATA/pinedra-wt;   PATHS="-j$DATA"; EXTRA="-addon1" ;;
    TD)    PROG=voidsw;    DATA=$S;            P=$DATA/pinedra-td;   PATHS="-j$DATA"; EXTRA="-addon2" ;;
    # TekWar and Witchaven (NBlood's etekwar, ewitchaven) find their files in the current folder only: they run in
    # the hybrid set's own folder; their settings have their own names there, TekWar's saved games too (pndsave*.tek)
    TW)    PROG=etekwar;    DATA=$(first /media/usb[0-7]/games/dnk/jfSW_TEKWAR /media/fat/games/dnk/jfSW_TEKWAR);   P=$DATA; PATHS= ;;
    WH)    PROG=ewitchaven; DATA=$(first /media/usb[0-7]/games/dnk/jfSW_WHAVEN /media/fat/games/dnk/jfSW_WHAVEN);   P=$DATA; PATHS= ;;
    *) exit 1 ;;
esac
[ -d "$DATA" ] || exit 1
mkdir -p "$P" && cd "$P" || exit 1
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
# Pinedra Collection's settings (the size and refresh it shows, Show FPS, VSync)
# the entry's own settings (pinedra/settings/<slug>.cfg, written by the launcher's page for it: res, vsync, lstick,
# rstick, rumble): the slug is the menu entry's name without " (Pinedra)", lower case, other characters as _
PND_SLUG=$(sed -e 's/ (Pinedra)$//' /tmp/CORENAME 2> /dev/null | tr 'A-Z' 'a-z' | sed -e 's/[^a-z0-9][^a-z0-9]*/_/g' -e 's/^_//' -e 's/_$//')
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_SLUG:-$PROG}" 2> /dev/null
W=${pnd_w:-640}; H=${pnd_h:-480}
export PND_MODE=${PND_MODE:-${W}x$H}
# the ARM at 1000 MHz while the game runs (the driver sets it back at the end; 1200 was not stable on the SS1)
export PND_CPU_MHZ=${PND_CPU_MHZ:-1000}
# the game writes its own sound (SDL's mraudio): the library's audio thread stays off; any pad plays
export MISTER_HYBRID_PND_AUDIO=off
export MISTER_HYBRID_PND_ANYPAD=1
export MISTER_HYBRID_NOINTRO=${MISTER_HYBRID_NOINTRO:-1}
# Pinedra Collection's Cheats page (shown with mask bit 0)
export MISTER_HYBRID_PND_HIDE=1
# L. / R. Stick Sensitivity of the hybrid core (status 28:26 and 31:29), which Pinedra's OSD cannot show: from the
# entry's settings file (pinedra/settings/<entry>.cfg: lstick=, rstick=, rumble=; without a line the OSD's own lines count)
export MISTER_HYBRID_PND_STICKS=${MISTER_HYBRID_PND_STICKS:-28:26,31:29}
# The Cheats page of the collection's core file onto NBlood's bits (core/NBlood.sv, build/include/mister.h): God
# mode 35, No clipping 36, Give all = trigger 56 (Give Everything; Give Items in PowerSlave), Next level = trigger 59
# (not PowerSlave: its 59 is Show Full Map), Infinite ammo 39 (Blood); Game Speed O[40:38] to 49:47 (every game),
# Difficulty O[43:41] to 52:50 (Blood, Redneck Rampage). 2026-12-15
case $PROG in
    nblood)    NBLOOD_PND_CHEATS="35:62t,36:61t,56:60t,39:58t,59:57t,47:38,48:39,49:40,50:41,51:42,52:43" ;;
    rednukem)  NBLOOD_PND_CHEATS="35:62t,36:61t,56:60t,59:57t,47:38,48:39,49:40,50:41,51:42,52:43" ;;
    pcexhumed) NBLOOD_PND_CHEATS="35:62t,36:61t,56:60t,47:38,48:39,49:40" ;;
    *)         NBLOOD_PND_CHEATS= ;;
esac
[ -z "$NBLOOD_PND_CHEATS" ] || NBLOOD_PND_BITMAP=${NBLOOD_PND_BITMAP:-0:0t,15:25,16:26t,107:27,108:28,109:29,5:30,6:31,$NBLOOD_PND_CHEATS}
[ -n "$NBLOOD_PND_BITMAP" ] && export MISTER_HYBRID_BITMAP="$NBLOOD_PND_BITMAP"
# the size Polymost draws at, every start (a window: on the Pinedra GPU a window is the screen)
CFG=$PROG.cfg
[ -f $CFG ] || printf '[Screen Setup]\nScreenBPP = 32\nScreenHeight = %s\nScreenMode = 0\nScreenWidth = %s\n' "$H" "$W" > $CFG
sed -i -e "s/^ScreenWidth = .*/ScreenWidth = $W/" -e "s/^ScreenHeight = .*/ScreenHeight = $H/" \
    -e "s/^ScreenBPP = .*/ScreenBPP = 32/" -e "s/^ScreenMode = .*/ScreenMode = 0/" $CFG
# TekWar and Witchaven have no pad code of their own in their menus: the runtime's SDL presses keys and moves the
# mouse for the pad (PND_PAD_KEYS, PND_PAD_MOUSE, as in Pinedra Collection's Doom).
#   left stick  move, strafe (W S A D)   right stick  turn      d-pad  turn; through the menus
#   A  open, in a menu Enter   B  jump   R2  fire   L2  run   Select  the map   Start  the menu (Escape)
#   Witchaven: X  use the potion (P: moved off Enter for the pad)   L, R  potion left, right   Y  cast the spell
#   TekWar:    X  inventory   Y  conceal the weapon   L, R  weapons 1 and 2
case "$KEY" in
WH) grep -q '^.KeyDefinitions.$' $CFG || { echo; echo '[KeyDefinitions]'; echo 'Use_Potion = "P" ""'; echo 'Cast_Spell = "C" ""';
        echo 'Potion_Left = "Z" ""'; echo 'Potion_Right = "X" ""'; } >> $CFG
    sed -i -e 's/^Use_Potion = "Enter"/Use_Potion = "P"/' -e 's/^Cast_Spell = "." ""/Cast_Spell = "C" ""/' -e 's/^Potion_Left = "[[]"/Potion_Left = "Z"/' -e 's/^Potion_Right = "[]]"/Potion_Right = "X"/' $CFG
    export PND_PAD_KEYS="${PND_PAD_KEYS-a=e+enter,b=space,x=p,y=c,l=z,r=x,r2=rctrl,l2=rshift,select=tab,start=esc,up=up,down=down,left=left,right=right,lsup=w,lsdown=s,lsleft=a,lsright=d}"
    export PND_PAD_MOUSE="${PND_PAD_MOUSE-${NBLOOD_PND_TURN:-1200},0}" ;;
TW) export PND_PAD_KEYS="${PND_PAD_KEYS-a=e+enter,b=space,x=i,y=/,l=1,r=2,r2=rctrl,l2=rshift,select=tab,start=esc,up=up,down=down,left=left,right=right,lsup=w,lsdown=s,lsleft=a,lsright=d}"
    export PND_PAD_MOUSE="${PND_PAD_MOUSE-${NBLOOD_PND_TURN:-1200},0}" ;;
esac
# the renderer's settings, every start, as Ion Fury's: nearest texels, no precache (memory), no texture cache, no
# voxel models unless NBLOOD_PND_VOXELS=1
cat > autoexec.cfg << EOF
r_texfilter 0
r_precache 0
r_usetileshades 0
r_texcache 0
r_detailmapping 0
r_glowmapping 0
r_voxels ${NBLOOD_PND_VOXELS:-0}
r_useindexedcolortextures 0
EOF
[ -z "$pnd_fps" ] || echo "r_showfps $pnd_fps" >> autoexec.cfg
[ -z "$PND_VSYNC" ] || echo "r_swapinterval $PND_VSYNC" >> autoexec.cfg
# PowerSlave and Shadow Warrior read <program>_autoexec.cfg
cp -f autoexec.cfg ${PROG}_autoexec.cfg
# switches for a test: PND_HUD=1, PND_STATS=60, NBLOOD_PND_ARGS (a start level)
[ -f "$B/env.sh" ] && . "$B/env.sh"
exec nice -n ${NBLOOD_PND_NICE:-0} taskset 0x03 env -u HOME -u XDG_DATA_HOME "$B/$PROG" -usecwd $PATHS $EXTRA \
    ${NBLOOD_PND_ARGS:-} "$@" > /tmp/nblood_pinedra.log 2>&1
