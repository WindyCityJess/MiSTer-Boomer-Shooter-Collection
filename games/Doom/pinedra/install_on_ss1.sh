#!/bin/sh
# Installs the extra Doom entries for Pinedra on the MiSTer (run there, from a folder holding run.sh and sets.txt):
# run.sh in games/dnk/Doom_PND, a one-line script and a menu entry in Pinedra Collection's menu folder (its _Boomer Shooter Collection subfolder) per set whose file is in
# games/dnk/CrispyDoom, the cores.d lines. Pinedra Collection's Doom port runs them; Strife has a program of ours
# (crispy-strife, copied when it is in the folder), the Master Levels too (crispy-doom).
# Only at the menu, with no update running. WindyCityJess, 2026-12-14.
HERE=$(cd "$(dirname "$0")" && pwd)
# the collection's own copy of the Pinedra core (its OSD text has Cheats, Rumble and the stick sensitivity lines:
# shared/Hybrid_MiSTer/pinedra/corepatch) when it is on the card, else Pinedra Collection's
PND_RBFDIR=; [ -f "/media/fat/pinedra/config/bsc/Pinedra Collection.rbf" ] && PND_RBFDIR=bsc/
grep -qx MENU /tmp/CORENAME || { echo "not at the menu"; exit 1; }
ps | grep -v grep | grep -q -e update_all -e downloader -e ucf.py -e pinedra_setup && { echo "an update is running"; exit 1; }
[ -x /media/fat/pinedra/doom/run.sh ] || { echo "Pinedra Collection's Doom is not installed"; exit 1; }
B=/media/fat/games/dnk/Doom_PND
CORES=/media/fat/pinedra/cores.d/boomer_shooter_collection.txt
mkdir -p "$B/sets"
[ -f "$HERE/crispy-strife" ] && { cp -f "$HERE/crispy-strife" "$B/crispy-strife"; chmod +x "$B/crispy-strife"; }
[ -f "$HERE/crispy-doom" ] && { cp -f "$HERE/crispy-doom" "$B/crispy-doom"; chmod +x "$B/crispy-doom"; }
tr -d '\r' < "$HERE/run.sh" > "$B/run.sh" && chmod +x "$B/run.sh"
tr -d '\r' < "$HERE/sets.txt" | grep -v '^#' | while IFS='|' read -r set name need; do
    [ -n "$set" ] || continue
    [ -f "/media/fat/games/dnk/CrispyDoom/$need" ] || ls /media/usb[0-7]/games/dnk/CrispyDoom/$need > /dev/null 2>&1 || { echo "skipped (no $need): $name"; continue; }
    printf '#!/bin/sh\nexec %s/run.sh %s "$@"\n' "$B" "$set" > "$B/sets/$set.sh"; chmod +x "$B/sets/$set.sh"
    printf '<mistergamedescription>\n  <rbf>pinedra/config/'"$PND_RBFDIR"'Pinedra Collection</rbf>\n  <setname same_dir="1">%s (Pinedra)</setname>\n</mistergamedescription>\n' "$name" > "$(d=$(ls -d "/media/fat/_Pinedra Collection" "/media/fat/_Other/_Pinedra Collection" 2> /dev/null | head -1); if [ -n "$d" ]; then mkdir -p "$d/_Boomer Shooter Collection" && echo "$d/_Boomer Shooter Collection"; else echo /media/fat/_Other; fi)/$name (Pinedra).mgl"
    [ "$set" = strife ] && [ ! -x "$B/crispy-strife" ] && { echo "skipped (no crispy-strife): $name"; continue; }
    [ "$set" = master ] && [ ! -x "$B/crispy-doom" ] && { echo "skipped (no crispy-doom): $name"; continue; }
    grep -q "^$name (Pinedra)|" "$CORES" || echo "$name (Pinedra)|$B/sets/$set.sh" >> "$CORES"
    echo "installed: $name (Pinedra) -> $set"
done
