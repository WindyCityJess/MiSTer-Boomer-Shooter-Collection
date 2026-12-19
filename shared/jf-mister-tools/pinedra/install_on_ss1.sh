#!/bin/sh
# Installs the tier-2 games' Pinedra builds on the MiSTer (run there, from a folder holding the programs of sets.txt
# that were built, run.sh and sets.txt): the programs and run.sh in games/dnk/Tier2_PND, a one-line script and a
# menu entry in Pinedra Collection's menu folder (its _Boomer Shooter Collection subfolder) per game whose program is here and whose hybrid set exists, the cores.d lines, the 8BitDo
# (D-input) pad map copied from Ion Fury's. Only at the menu, with no update running. WindyCityJess, 2026-12-14.
HERE=$(cd "$(dirname "$0")" && pwd)
# the collection's own copy of the Pinedra core (its OSD text has Cheats, Rumble and the stick sensitivity lines:
# shared/Hybrid_MiSTer/pinedra/corepatch) when it is on the card, else Pinedra Collection's
PND_RBFDIR=; [ -f "/media/fat/pinedra/config/bsc/Pinedra Collection.rbf" ] && PND_RBFDIR=bsc/
grep -qx MENU /tmp/CORENAME || { echo "not at the menu"; exit 1; }
ps | grep -v grep | grep -q -e update_all -e downloader -e ucf.py -e pinedra_setup && { echo "an update is running"; exit 1; }
B=/media/fat/games/dnk/Tier2_PND
CORES=/media/fat/pinedra/cores.d/boomer_shooter_collection.txt
MAP="/media/fat/config/inputs/Ion Fury (Pinedra)_input_2dc8_6006_v3.map"
mkdir -p "$B/sets"
tr -d '\r' < "$HERE/run.sh" > "$B/run.sh" && chmod +x "$B/run.sh"
tr -d '\r' < "$HERE/sets.txt" | grep -v '^#' | while IFS='|' read -r prog name need; do
    [ -n "$prog" ] || continue
    bin=${prog%%-*}   # jfsw-wt: the program jfsw
    [ -f "$HERE/$bin" ] && ! cmp -s "$HERE/$bin" "$B/$bin" && { [ -f "$B/$bin" ] && cp -f "$B/$bin" "$B/$bin.prev"; cp -f "$HERE/$bin" "$B/$bin"; chmod +x "$B/$bin"; }
    [ -x "$B/$bin" ] || { echo "skipped (no program $bin): $name"; continue; }
    [ -d "/media/fat/games/dnk/$need" ] || ls -d /media/usb[0-7]/games/dnk/$need > /dev/null 2>&1 || { echo "skipped (no $need): $name"; continue; }
    printf '#!/bin/sh\nexec %s/run.sh %s "$@"\n' "$B" "$prog" > "$B/sets/$prog.sh"; chmod +x "$B/sets/$prog.sh"
    printf '<mistergamedescription>\n  <rbf>pinedra/config/'"$PND_RBFDIR"'Pinedra Collection</rbf>\n  <setname same_dir="1">%s (Pinedra)</setname>\n</mistergamedescription>\n' "$name" > "$(d=$(ls -d "/media/fat/_Pinedra Collection" "/media/fat/_Other/_Pinedra Collection" 2> /dev/null | head -1); if [ -n "$d" ]; then mkdir -p "$d/_Boomer Shooter Collection" && echo "$d/_Boomer Shooter Collection"; else echo /media/fat/_Other; fi)/$name (Pinedra).mgl"
    # the entry of that name, also one of another installer, starts this program
    grep -v "^$name (Pinedra)|" "$CORES" > "$CORES.new"; echo "$name (Pinedra)|$B/sets/$prog.sh" >> "$CORES.new"; mv -f "$CORES.new" "$CORES"
    [ -f "$MAP" ] && [ ! -e "/media/fat/config/inputs/$name (Pinedra)_input_2dc8_6006_v3.map" ] && cp "$MAP" "/media/fat/config/inputs/$name (Pinedra)_input_2dc8_6006_v3.map"
    echo "installed: $name (Pinedra) -> $prog"
done
