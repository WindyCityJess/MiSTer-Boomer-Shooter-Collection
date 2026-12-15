#!/bin/sh
# OutRun on the Pinedra GPU core: CannonBall (build.sh) with its SDL2 renderer, which Pinedra's SDL2 puts on the
# GPU, started by Pinedra Collection's daemon through pinedra/cores.d/boomer_shooter_collection.txt. Installed as
# games/dnk/OutRun_PND/run.sh next to the program (cannonball).
# The ROMs and res/ are the hybrid set's (games/dnk/ReNFS_OUTRUN, or a USB drive's copy); this build's own
# config.xml (made from the set's at the first start: full screen, the stick steers as a wheel, the pedals are
# buttons) and scores are in its pinedra/ folder.
# WindyCityJess, 2026-12-14.
B=/media/fat/games/dnk/OutRun_PND
G=/media/fat/games/dnk/ReNFS_OUTRUN
D=$(for d in /media/usb[0-7]/games/dnk/ReNFS_OUTRUN "$G"; do [ -d "$d" ] && { echo "$d"; break; }; done)
[ -n "$D" ] || exit 1
mkdir -p "$D/pinedra" && cd "$D" || exit 1
C="$D/pinedra/config.xml"
[ -f "$C" ] || sed -e 's#<mode>[0-9]</mode>#<mode>2</mode>#' -e 's#<savepath>[^<]*</savepath>#<savepath>./pinedra/</savepath>#' \n    -e 's#<menu>286</menu>#<menu>27</menu>#' -e 's#<analog enabled="1">#<analog enabled="2">#' "$D/config.xml" > "$C"
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
export HOME="$D/pinedra"
# the entry's own settings (pinedra/settings/<slug>.cfg, written by the launcher's page for it: res, vsync, lstick,
# rstick, rumble): the slug is the menu entry's name without " (Pinedra)", lower case, other characters as _
PND_SLUG=$(sed -e 's/ (Pinedra)$//' /tmp/CORENAME 2> /dev/null | tr 'A-Z' 'a-z' | sed -e 's/[^a-z0-9][^a-z0-9]*/_/g' -e 's/^_//' -e 's/_$//')
[ -f /media/fat/pinedra/settings.sh ] && PND_DIR=doom . /media/fat/pinedra/settings.sh "${PND_SLUG:-outrun}" 2> /dev/null
export PND_MODE=${PND_MODE:-${pnd_w:-640}x${pnd_h:-480}}
# the pad: the runtime's SDL presses the keys of config.xml's <keyconfig> for it (PND_PAD_KEYS, as in Pinedra
# Collection's Doom): A, R2 accelerate (z)   B, L2 brake (x)   X, Y, L, R gear (space)   Start start (1)
# Select the menu (Escape; a coin is not needed: free play)   d-pad and left stick steer, through the menus
export PND_PAD_KEYS="${PND_PAD_KEYS-a=z,r2=z,b=x,l2=x,x=space,y=space,l=space,r=space,start=1,select=escape,up=up,down=down,left=left,right=right,lsup=up,lsdown=down,lsleft=left,lsright=right}"
# switches for a test: PND_HUD=1, PND_STATS=60, OUTRUN_PND_ARGS
[ -f "$B/env.sh" ] && . "$B/env.sh"
exec nice -n ${OUTRUN_PND_NICE:-0} taskset 0x03 "$B/cannonball" -cfgfile "$C" ${OUTRUN_PND_ARGS:-} "$@" > /tmp/outrun_pinedra.log 2>&1
