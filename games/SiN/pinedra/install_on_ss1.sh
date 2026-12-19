#!/bin/sh
# Installs SiN's Pinedra build on the MiSTer (run there, from a folder holding sin and run.sh):
# the program and run.sh in games/dnk/SiN_PND, a menu entry in Pinedra Collection's menu folder (its _Boomer Shooter Collection subfolder), the cores.d line, the 8BitDo
# (D-input) pad map copied from Ion Fury's. Needs the hybrid set installed (games/dnk/jfSW_SIN; the game data in games/dnk/SiN/base, with its gamearm.so).
# Only at the menu, with no update running. WindyCityJess, 2026-12-15.
HERE=$(cd "$(dirname "$0")" && pwd)
# the collection's own copy of the Pinedra core (its OSD text has Cheats, Rumble and the stick sensitivity lines:
# shared/Hybrid_MiSTer/pinedra/corepatch) when it is on the card, else Pinedra Collection's
PND_RBFDIR=; [ -f "/media/fat/pinedra/config/bsc/Pinedra Collection.rbf" ] && PND_RBFDIR=bsc/
grep -qx MENU /tmp/CORENAME || { echo "not at the menu"; exit 1; }
ps | grep -v grep | grep -q -e update_all -e downloader -e ucf.py -e pinedra_setup && { echo "an update is running"; exit 1; }
[ -d /media/fat/games/dnk/jfSW_SIN ] || ls -d /media/usb[0-7]/games/dnk/jfSW_SIN > /dev/null 2>&1 || { echo "no games/dnk/jfSW_SIN"; exit 1; }
B=/media/fat/games/dnk/SiN_PND
CORES=/media/fat/pinedra/cores.d/boomer_shooter_collection.txt
MAP="/media/fat/config/inputs/Ion Fury (Pinedra)_input_2dc8_6006_v3.map"
name="SiN"
mkdir -p "$B"
[ -f "$B/sin" ] && cp -f "$B/sin" "$B/sin.prev"
cp -f "$HERE/sin" "$B/sin"; chmod +x "$B/sin"
tr -d '\r' < "$HERE/run.sh" > "$B/run.sh" && chmod +x "$B/run.sh"
printf '<mistergamedescription>\n  <rbf>pinedra/config/'"$PND_RBFDIR"'Pinedra Collection</rbf>\n  <setname same_dir="1">%s (Pinedra)</setname>\n</mistergamedescription>\n' "$name" > "$(d=$(ls -d "/media/fat/_Pinedra Collection" "/media/fat/_Other/_Pinedra Collection" 2> /dev/null | head -1); if [ -n "$d" ]; then mkdir -p "$d/_Boomer Shooter Collection" && echo "$d/_Boomer Shooter Collection"; else echo /media/fat/_Other; fi)/$name (Pinedra).mgl"
grep -q "^$name (Pinedra)|" "$CORES" || echo "$name (Pinedra)|$B/run.sh" >> "$CORES"
[ -f "$MAP" ] && [ ! -e "/media/fat/config/inputs/$name (Pinedra)_input_2dc8_6006_v3.map" ] && cp "$MAP" "/media/fat/config/inputs/$name (Pinedra)_input_2dc8_6006_v3.map"
# Full screen and the 50 % stick default in the entry's saved OSD state, as the other entries have them
[ -f "/media/fat/config/$name (Pinedra).CFG" ] || printf '\200\000\000\000\066\000\000\000\000\000\000\000\000\000\000\000' > "/media/fat/config/$name (Pinedra).CFG"
echo "installed: $name (Pinedra)"
