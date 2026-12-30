#!/bin/sh
# Installs Carmageddon II's Pinedra build on the MiSTer (run there, from a folder holding Carmageddon2 and
# pinedra_run.sh, with carmageddon_ii.png beside them where there is one): the program and run.sh in
# games/dnk/Carmageddon2/pinedra, a menu entry in Pinedra Collection's menu folder (its _Boomer Shooter Collection
# subfolder), the cores.d line, the launcher's picture, the 8BitDo (D-input) pad map copied from Ion Fury's. The
# game data (the GOG release's DATA folder, its music as MUSIC/Track02.ogg ..) is the player's own and is not
# touched: without games/dnk/Carmageddon2/DATA (or a USB drive's) nothing is installed. Only at the menu, with no
# update running. The first trials' entry in _Other and its line (convention_test.txt) go. WindyCityJess, 2026-12-29.
HERE=$(cd "$(dirname "$0")" && pwd)
# the collection's own copy of the Pinedra core when it is on the card, else Pinedra Collection's
PND_RBFDIR=; [ -f "/media/fat/pinedra/config/bsc/Pinedra Collection.rbf" ] && PND_RBFDIR=bsc/
# the 125 MHz copy where it is there: the one Carmageddon's entry loads and the one this port was measured on
PND_RBF="Pinedra Collection"; [ -f "/media/fat/pinedra/config/${PND_RBFDIR}Pinedra Collection 125.rbf" ] && PND_RBF="Pinedra Collection 125"
grep -qx MENU /tmp/CORENAME || { echo "not at the menu"; exit 1; }
ps | grep -v grep | grep -q -e update_all -e downloader -e ucf.py -e pinedra_setup && { echo "an update is running"; exit 1; }
G=/media/fat/games/dnk/Carmageddon2
B=$G/pinedra
NAME="Carmageddon II (Pinedra)"
CORES=/media/fat/pinedra/cores.d/boomer_shooter_collection.txt
MAP="/media/fat/config/inputs/Ion Fury (Pinedra)_input_2dc8_6006_v3.map"
[ -d "$G/DATA" ] || ls -d /media/usb[0-7]/games/dnk/Carmageddon2/DATA > /dev/null 2>&1 || { echo "skipped (no $G/DATA): $NAME"; exit 1; }
mkdir -p "$B"
if [ -f "$HERE/Carmageddon2" ] && ! cmp -s "$HERE/Carmageddon2" "$B/Carmageddon2"; then
    [ -f "$B/Carmageddon2" ] && cp -f "$B/Carmageddon2" "$B/Carmageddon2.prev"
    cp -f "$HERE/Carmageddon2" "$B/Carmageddon2"
fi
chmod +x "$B/Carmageddon2"
tr -d '\r' < "$HERE/pinedra_run.sh" > "$B/run.sh" && chmod +x "$B/run.sh"
M=$(d=$(ls -d "/media/fat/_Pinedra Collection" "/media/fat/_Other/_Pinedra Collection" 2> /dev/null | head -1); if [ -n "$d" ]; then mkdir -p "$d/_Boomer Shooter Collection" && echo "$d/_Boomer Shooter Collection"; else echo /media/fat/_Other; fi)
printf '<mistergamedescription>\n  <rbf>pinedra/config/'"$PND_RBFDIR$PND_RBF"'</rbf>\n  <setname same_dir="1">%s</setname>\n</mistergamedescription>\n' "$NAME" > "$M/$NAME.mgl"
grep -q "^$NAME|" "$CORES" 2> /dev/null || echo "$NAME|$B/run.sh" >> "$CORES"
[ -f "$MAP" ] && [ ! -e "/media/fat/config/inputs/${NAME}_input_2dc8_6006_v3.map" ] && cp "$MAP" "/media/fat/config/inputs/${NAME}_input_2dc8_6006_v3.map"
if [ -f "$HERE/carmageddon_ii.png" ]; then
    mkdir -p /media/fat/pinedra/cores.d/pictures && cp -f "$HERE/carmageddon_ii.png" /media/fat/pinedra/cores.d/pictures/carmageddon_ii.png
fi
# the first trials' entry and its line
[ "$M" = /media/fat/_Other ] || rm -f "/media/fat/_Other/$NAME.mgl"
T=/media/fat/pinedra/cores.d/convention_test.txt
[ -f "$T" ] && grep -q "^$NAME|" "$T" && { grep -v "^$NAME|" "$T" > "$T.new"; cat "$T.new" > "$T"; rm -f "$T.new"; }
sync
echo "installed: $NAME -> $B/run.sh ($(md5sum "$B/Carmageddon2" | cut -c1-8)), entry in $M"
