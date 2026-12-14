#!/bin/sh
# Installs Moto Racer's Pinedra build on the MiSTer (run there, from a folder holding OpenMotoRacer and
# run.sh): the program and run.sh in games/dnk/OpenMotoRacer_PND, a menu entry in _Other, the cores.d line, the 8BitDo
# (D-input) pad map copied from Ion Fury's. Only at the menu, with no update running. WindyCityJess, 2026-12-14.
HERE=$(cd "$(dirname "$0")" && pwd)
grep -qx MENU /tmp/CORENAME || { echo "not at the menu"; exit 1; }
ps | grep -v grep | grep -q -e update_all -e downloader -e ucf.py -e pinedra_setup && { echo "an update is running"; exit 1; }
[ -d /media/fat/games/dnk/OpenMotoRacer ] || ls -d /media/usb[0-7]/games/dnk/OpenMotoRacer > /dev/null 2>&1 || { echo "no games/dnk/OpenMotoRacer"; exit 1; }
B=/media/fat/games/dnk/OpenMotoRacer_PND
CORES=/media/fat/pinedra/cores.d/boomer_shooter_collection.txt
MAP="/media/fat/config/inputs/Ion Fury (Pinedra)_input_2dc8_6006_v3.map"
name="Moto Racer"
mkdir -p "$B"
cp -f "$HERE/OpenMotoRacer" "$B/OpenMotoRacer"; chmod +x "$B/OpenMotoRacer"
tr -d '\r' < "$HERE/run.sh" > "$B/run.sh" && chmod +x "$B/run.sh"
printf '<mistergamedescription>\n  <rbf>pinedra/config/Pinedra Collection</rbf>\n  <setname same_dir="1">%s (Pinedra)</setname>\n</mistergamedescription>\n' "$name" > "/media/fat/_Other/$name (Pinedra).mgl"
grep -q "^$name (Pinedra)|" "$CORES" || echo "$name (Pinedra)|$B/run.sh" >> "$CORES"
[ -f "$MAP" ] && [ ! -e "/media/fat/config/inputs/$name (Pinedra)_input_2dc8_6006_v3.map" ] && cp "$MAP" "/media/fat/config/inputs/$name (Pinedra)_input_2dc8_6006_v3.map"
echo "installed: $name (Pinedra)"
