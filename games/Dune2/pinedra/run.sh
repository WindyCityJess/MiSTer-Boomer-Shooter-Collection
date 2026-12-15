#!/bin/sh
# Dune II on the Pinedra GPU core: OpenDUNE (build.sh) with its SDL2 renderer, which Pinedra's SDL2 puts on the GPU,
# started by Pinedra Collection's daemon through pinedra/cores.d/boomer_shooter_collection.txt. Installed as
# games/dnk/OpenDUNE_PND/run.sh next to the program (opendune).
# The game's data is the hybrid set's (games/dnk/ECWolf_DUNE2/data, or a USB drive's copy); this build's own
# opendune.ini and saved games are in the set's pinedra/ folder. WindyCityJess, 2026-12-14.
B=/media/fat/games/dnk/OpenDUNE_PND
G=/media/fat/games/dnk/ECWolf_DUNE2
D=$(for d in /media/usb[0-7]/games/dnk/ECWolf_DUNE2 "$G"; do [ -d "$d" ] && { echo "$d"; break; }; done)
[ -n "$D" ] || exit 1
mkdir -p "$D/pinedra/saves" "$D/pinedra/.config/opendune" && cd "$D" || exit 1
I="$D/pinedra/.config/opendune/opendune.ini"
[ -f "$I" ] || { echo '[opendune]'; echo 'language=english'; echo 'datadir=data'; echo 'savedir=pinedra/saves'; echo 'scalefactor=2';
    echo 'scalefilter=nearest'; echo 'renderer_software_fallback=0'; echo 'framerate=60'; echo 'fullscreen=1'; } > "$I"
# the game's note that the intro was seen (ONETIME.DAT: without it no button skips the intro) and its options:
# the hybrid set's, once
for f in "$D"/saves/[oO][nN][eE][tT][iI][mM][eE].[dD][aA][tT] "$D"/saves/[oO][pP][tT][iI][oO][nN][sS].[cC][fF][gG]; do [ -f "$f" ] && [ ! -f "$D/pinedra/saves/$(basename "$f")" ] && cp "$f" "$D/pinedra/saves/"; done
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
export HOME="$D/pinedra"
# the entry's own settings (pinedra/settings/<slug>.cfg, written by the launcher's page for it: res, vsync, lstick,
# rstick, rumble): the slug is the menu entry's name without " (Pinedra)", lower case, other characters as _
PND_SLUG=$(sed -e 's/ (Pinedra)$//' /tmp/CORENAME 2> /dev/null | tr 'A-Z' 'a-z' | sed -e 's/[^a-z0-9][^a-z0-9]*/_/g' -e 's/^_//' -e 's/_$//')
[ -f /media/fat/pinedra/settings.sh ] && PND_DIR=doom . /media/fat/pinedra/settings.sh "${PND_SLUG:-opendune}" 2> /dev/null
export PND_MODE=${PND_MODE:-${pnd_w:-640}x${pnd_h:-480}}
# the game is played with the mouse: the runtime's SDL moves it with the right stick and presses its buttons and
# the keys for the pad (PND_PAD_MOUSE, PND_PAD_KEYS, as in Pinedra Collection's Doom):
#   right stick  the pointer   A, R2  left button   B, L2  right button   d-pad, left stick  scroll the map
#   Start  Escape   Select  Enter
export PND_PAD_KEYS="${PND_PAD_KEYS-a=mouse1,r2=mouse1,b=mouse2,l2=mouse2,start=esc,select=enter,up=up,down=down,left=left,right=right,lsup=up,lsdown=down,lsleft=left,lsright=right}"
export PND_PAD_MOUSE="${PND_PAD_MOUSE-${OPENDUNE_PND_POINTER:-500},${OPENDUNE_PND_POINTER:-500}}"
# switches for a test: PND_HUD=1, PND_STATS=60, OPENDUNE_PND_ARGS
[ -f "$B/env.sh" ] && . "$B/env.sh"
exec nice -n ${OPENDUNE_PND_NICE:-0} taskset 0x03 "$B/opendune" ${OPENDUNE_PND_ARGS:-} "$@" > /tmp/opendune_pinedra.log 2>&1
