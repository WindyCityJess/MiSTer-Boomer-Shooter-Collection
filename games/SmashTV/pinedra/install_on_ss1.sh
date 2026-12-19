#!/bin/sh
# Installs Smash T.V.'s Pinedra build on the MiSTer (run there, from a folder holding smashtv_pnd, run.sh and, for
# the launcher's Games page, smash_tv.png): the program and run.sh in games/dnk/SmashTV_PND, a menu entry in Pinedra Collection's menu folder (its _Boomer Shooter Collection subfolder),
# the cores.d line, the launcher's picture, the 8BitDo (D-input) pad map copied from Ion Fury's. Needs the hybrid
# set's folder games/dnk/jfSW_SMASHTV (the player's smashtv.zip; sounds/ for the recorded sound).
# Only at the menu, with no update running. WindyCityJess, 2026-12-18.
HERE=$(cd "$(dirname "$0")" && pwd)
# the collection's own copy of the Pinedra core (its OSD text has Cheats, Rumble and the stick sensitivity lines:
# shared/Hybrid_MiSTer/pinedra/corepatch) when it is on the card, else Pinedra Collection's
PND_RBFDIR=; [ -f "/media/fat/pinedra/config/bsc/Pinedra Collection.rbf" ] && PND_RBFDIR=bsc/
# the 125 MHz GPU core with the collection's OSD text, as every other entry of the collection loads (2026-12-15);
# the CPU's 1000 MHz is run.sh's PND_CPU_MHZ
PND_RBF="Pinedra Collection"; [ -f "/media/fat/pinedra/config/bsc/Pinedra Collection 125.rbf" ] && { PND_RBFDIR=bsc/; PND_RBF="Pinedra Collection 125"; }
grep -qx MENU /tmp/CORENAME || { echo "not at the menu"; exit 1; }
ps | grep -v grep | grep -q -e update_all -e downloader -e ucf.py -e pinedra_setup && { echo "an update is running"; exit 1; }
[ -f /media/fat/games/dnk/jfSW_SMASHTV/smashtv.zip ] || { echo "no games/dnk/jfSW_SMASHTV/smashtv.zip"; exit 1; }
B=/media/fat/games/dnk/SmashTV_PND
CORES=/media/fat/pinedra/cores.d/boomer_shooter_collection.txt
MAP="/media/fat/config/inputs/Ion Fury (Pinedra)_input_2dc8_6006_v3.map"
name="Smash TV"
mkdir -p "$B"
[ -f "$B/smashtv_pnd" ] && cp -f "$B/smashtv_pnd" "$B/smashtv_pnd.prev"
cp -f "$HERE/smashtv_pnd" "$B/smashtv_pnd"; chmod +x "$B/smashtv_pnd"
tr -d '\r' < "$HERE/run.sh" > "$B/run.sh" && chmod +x "$B/run.sh"
printf '<mistergamedescription>\n  <rbf>pinedra/config/'"$PND_RBFDIR$PND_RBF"'</rbf>\n  <setname same_dir="1">%s (Pinedra)</setname>\n</mistergamedescription>\n' "$name" > "$(d=$(ls -d "/media/fat/_Pinedra Collection" "/media/fat/_Other/_Pinedra Collection" 2> /dev/null | head -1); if [ -n "$d" ]; then mkdir -p "$d/_Boomer Shooter Collection" && echo "$d/_Boomer Shooter Collection"; else echo /media/fat/_Other; fi)/$name (Pinedra).mgl"
grep -q "^$name (Pinedra)|" "$CORES" || echo "$name (Pinedra)|$B/run.sh" >> "$CORES"
[ -f "$HERE/smash_tv.png" ] && mkdir -p /media/fat/pinedra/cores.d/pictures && cp -f "$HERE/smash_tv.png" /media/fat/pinedra/cores.d/pictures/smash_tv.png
[ -f "$MAP" ] && [ ! -e "/media/fat/config/inputs/$name (Pinedra)_input_2dc8_6006_v3.map" ] && cp "$MAP" "/media/fat/config/inputs/$name (Pinedra)_input_2dc8_6006_v3.map"
# Full screen and the 50 % stick default in the entry's saved OSD state, as the other entries have them
[ -f "/media/fat/config/$name (Pinedra).CFG" ] || printf '\200\000\000\000\066\000\000\000\000\000\000\000\000\000\000\000' > "/media/fat/config/$name (Pinedra).CFG"
echo "installed: $name (Pinedra)"
