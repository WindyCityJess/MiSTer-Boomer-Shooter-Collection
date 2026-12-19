#!/bin/sh
# Installs the EDuke32 sets' Pinedra build on the MiSTer (run there, from a folder holding eduke32, run.sh and
# sets.txt): the program and run.sh in games/dnk/EDuke32_PND, a one-line script per set, a menu entry per set in
# Pinedra Collection's menu folder ("<name> (Pinedra).mgl"), the cores.d lines, and the 8BitDo (D-input) pad map copied from Ion Fury's.
# Only sets whose hybrid folder exists get an entry. Only at the menu, with no update running.
# WindyCityJess, 2026-12-13.
HERE=$(cd "$(dirname "$0")" && pwd)
# the collection's own copy of the Pinedra core (its OSD text has Cheats, Rumble and the stick sensitivity lines:
# shared/Hybrid_MiSTer/pinedra/corepatch) when it is on the card, else Pinedra Collection's
PND_RBFDIR=; [ -f "/media/fat/pinedra/config/bsc/Pinedra Collection.rbf" ] && PND_RBFDIR=bsc/
grep -qx MENU /tmp/CORENAME || { echo "not at the menu"; exit 1; }
ps | grep -v grep | grep -q -e update_all -e downloader -e ucf.py -e pinedra_setup && { echo "an update is running"; exit 1; }
B=/media/fat/games/dnk/EDuke32_PND
CORES=/media/fat/pinedra/cores.d/boomer_shooter_collection.txt
MAP="/media/fat/config/inputs/Ion Fury (Pinedra)_input_2dc8_6006_v3.map"
mkdir -p "$B/sets"
[ -f "$B/eduke32" ] && cp -f "$B/eduke32" "$B/eduke32.prev"
cp -f "$HERE/eduke32" "$B/eduke32" && chmod +x "$B/eduke32"
tr -d '\r' < "$HERE/run.sh" > "$B/run.sh" && chmod +x "$B/run.sh"
tr -d '\r' < "$HERE/sets.txt" | grep -v '^#' | while IFS='|' read -r set name; do
    [ -n "$set" ] && [ -d "/media/fat/games/dnk/$set" ] || { [ -n "$set" ] && echo "skipped (no folder): $set"; continue; }
    printf '#!/bin/sh\nexec %s/run.sh %s "$@"\n' "$B" "$set" > "$B/sets/$set.sh"; chmod +x "$B/sets/$set.sh"
    printf '<mistergamedescription>\n  <rbf>pinedra/config/'"$PND_RBFDIR"'Pinedra Collection</rbf>\n  <setname same_dir="1">%s (Pinedra)</setname>\n</mistergamedescription>\n' "$name" > "$(d=$(ls -d "/media/fat/_Pinedra Collection" "/media/fat/_Other/_Pinedra Collection" 2> /dev/null | head -1); if [ -n "$d" ]; then mkdir -p "$d/_Boomer Shooter Collection" && echo "$d/_Boomer Shooter Collection"; else echo /media/fat/_Other; fi)/$name (Pinedra).mgl"
    grep -q "^$name (Pinedra)|" "$CORES" || echo "$name (Pinedra)|$B/sets/$set.sh" >> "$CORES"
    [ -f "$MAP" ] && [ ! -e "/media/fat/config/inputs/$name (Pinedra)_input_2dc8_6006_v3.map" ] && cp "$MAP" "/media/fat/config/inputs/$name (Pinedra)_input_2dc8_6006_v3.map"
    echo "installed: $name (Pinedra) -> $set"
done
