#!/bin/sh
# Installs the tier-2 games' Pinedra builds on the MiSTer (run there, from a folder holding the programs of sets.txt
# that were built, run.sh and sets.txt): the programs and run.sh in games/dnk/Tier2_PND, a one-line script and a
# menu entry in _Other per game whose program is here and whose hybrid set exists, the cores.d lines, the 8BitDo
# (D-input) pad map copied from Ion Fury's. Only at the menu, with no update running. WindyCityJess, 2026-12-14.
HERE=$(cd "$(dirname "$0")" && pwd)
grep -qx MENU /tmp/CORENAME || { echo "not at the menu"; exit 1; }
ps | grep -v grep | grep -q -e update_all -e downloader -e ucf.py -e pinedra_setup && { echo "an update is running"; exit 1; }
B=/media/fat/games/dnk/Tier2_PND
CORES=/media/fat/pinedra/cores.d/boomer_shooter_collection.txt
MAP="/media/fat/config/inputs/Ion Fury (Pinedra)_input_2dc8_6006_v3.map"
mkdir -p "$B/sets"
tr -d '\r' < "$HERE/run.sh" > "$B/run.sh" && chmod +x "$B/run.sh"
tr -d '\r' < "$HERE/sets.txt" | grep -v '^#' | while IFS='|' read -r prog name need; do
    [ -n "$prog" ] || continue
    [ -f "$HERE/$prog" ] && { [ -f "$B/$prog" ] && cp -f "$B/$prog" "$B/$prog.prev"; cp -f "$HERE/$prog" "$B/$prog"; chmod +x "$B/$prog"; }
    [ -x "$B/$prog" ] || { echo "skipped (no program $prog): $name"; continue; }
    [ -d "/media/fat/games/dnk/$need" ] || ls -d /media/usb[0-7]/games/dnk/$need > /dev/null 2>&1 || { echo "skipped (no $need): $name"; continue; }
    printf '#!/bin/sh\nexec %s/run.sh %s "$@"\n' "$B" "$prog" > "$B/sets/$prog.sh"; chmod +x "$B/sets/$prog.sh"
    printf '<mistergamedescription>\n  <rbf>pinedra/config/Pinedra Collection</rbf>\n  <setname same_dir="1">%s (Pinedra)</setname>\n</mistergamedescription>\n' "$name" > "/media/fat/_Other/$name (Pinedra).mgl"
    grep -q "^$name (Pinedra)|" "$CORES" || echo "$name (Pinedra)|$B/sets/$prog.sh" >> "$CORES"
    [ -f "$MAP" ] && [ ! -e "/media/fat/config/inputs/$name (Pinedra)_input_2dc8_6006_v3.map" ] && cp "$MAP" "/media/fat/config/inputs/$name (Pinedra)_input_2dc8_6006_v3.map"
    echo "installed: $name (Pinedra) -> $prog"
done
