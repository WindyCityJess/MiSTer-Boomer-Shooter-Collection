#!/bin/sh
# Installs OutRun's Pinedra build on the MiSTer (run there, from a folder holding cannonball and
# run.sh): the program and run.sh in games/dnk/OutRun_PND, a menu entry in Pinedra Collection's menu folder (its _Boomer Shooter Collection subfolder), the cores.d line, the 8BitDo
# (D-input) pad map copied from Ion Fury's. Only at the menu, with no update running. WindyCityJess, 2026-12-14.
HERE=$(cd "$(dirname "$0")" && pwd)
# the collection's own copy of the Pinedra core (its OSD text has Cheats, Rumble and the stick sensitivity lines:
# shared/Hybrid_MiSTer/pinedra/corepatch) when it is on the card, else Pinedra Collection's
PND_RBFDIR=; [ -f "/media/fat/pinedra/config/bsc/Pinedra Collection.rbf" ] && PND_RBFDIR=bsc/
grep -qx MENU /tmp/CORENAME || { echo "not at the menu"; exit 1; }
ps | grep -v grep | grep -q -e update_all -e downloader -e ucf.py -e pinedra_setup && { echo "an update is running"; exit 1; }
[ -d /media/fat/games/dnk/ReNFS_OUTRUN ] || ls -d /media/usb[0-7]/games/dnk/ReNFS_OUTRUN > /dev/null 2>&1 || { echo "no games/dnk/ReNFS_OUTRUN"; exit 1; }
B=/media/fat/games/dnk/OutRun_PND
CORES=/media/fat/pinedra/cores.d/boomer_shooter_collection.txt
MAP="/media/fat/config/inputs/Ion Fury (Pinedra)_input_2dc8_6006_v3.map"
name="OutRun"
mkdir -p "$B"
cp -f "$HERE/cannonball" "$B/cannonball"; chmod +x "$B/cannonball"
RUN=run.sh; [ -f "$HERE/run_hybrid.sh" ] && RUN=run_hybrid.sh   # the hybrid build when the package holds it
tr -d '\r' < "$HERE/$RUN" > "$B/run.sh" && chmod +x "$B/run.sh"
printf '<mistergamedescription>\n  <rbf>pinedra/config/'"$PND_RBFDIR"'Pinedra Collection</rbf>\n  <setname same_dir="1">%s (Pinedra)</setname>\n</mistergamedescription>\n' "$name" > "$(d=$(ls -d "/media/fat/_Pinedra Collection" "/media/fat/_Other/_Pinedra Collection" 2> /dev/null | head -1); if [ -n "$d" ]; then mkdir -p "$d/_Boomer Shooter Collection" && echo "$d/_Boomer Shooter Collection"; else echo /media/fat/_Other; fi)/$name (Pinedra).mgl"
grep -q "^$name (Pinedra)|" "$CORES" || echo "$name (Pinedra)|$B/run.sh" >> "$CORES"
[ -f "$MAP" ] && [ ! -e "/media/fat/config/inputs/$name (Pinedra)_input_2dc8_6006_v3.map" ] && cp "$MAP" "/media/fat/config/inputs/$name (Pinedra)_input_2dc8_6006_v3.map"
echo "installed: $name (Pinedra)"
