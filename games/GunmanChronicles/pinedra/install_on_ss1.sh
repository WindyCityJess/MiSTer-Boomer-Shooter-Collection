#!/bin/sh
# Gunman Chronicles (Pinedra) on the MiSTer, on the Half-Life Pinedra build's engine (games/dnk/Xash3D_PND, installed
# by games/HalfLife/pinedra/install_on_ss1.sh). Run there from a folder holding gameinfo.txt, client_armv7hf.so and
# gunman_armv7hf.so, after the game data was copied to games/dnk/Xash3D/rewolf (deploy_ss1.ps1 does both).
# Puts the libraries and gameinfo.txt in the data folder, a one-line script in Xash3D_PND/sets, the menu entry
# "_Other/Gunman Chronicles (Pinedra).mgl" on the collection's 125 MHz core copy, the cores.d line, the pad map.
# Only at the menu, with no update running. WindyCityJess, 2026-12-18.
HERE=$(cd "$(dirname "$0")" && pwd)
NAME="Gunman Chronicles"
grep -qx MENU /tmp/CORENAME || { echo "not at the menu"; exit 1; }
ps | grep -v grep | grep -q -e update_all -e downloader -e ucf.py -e pinedra_setup && { echo "an update is running"; exit 1; }
B=/media/fat/games/dnk/Xash3D_PND
D=/media/fat/games/dnk/Xash3D/rewolf
[ -x "$B/run.sh" ] || { echo "Half-Life (Pinedra) is not installed: $B/run.sh"; exit 1; }
[ -d "$D/maps" ] || { echo "no game data in $D"; exit 1; }
RBF="pinedra/config/bsc/Pinedra Collection 125"
[ -f "/media/fat/$RBF.rbf" ] || RBF="pinedra/config/cores/Pinedra Collection 125 MHz"
CORES=/media/fat/pinedra/cores.d/boomer_shooter_collection.txt
MAP="/media/fat/config/inputs/Half-Life (Pinedra)_input_2dc8_6006_v3.map"
mkdir -p "$D/cl_dlls" "$D/dlls" "$B/sets" "$B/data/rewolf"
cp -f "$HERE/client_armv7hf.so" "$D/cl_dlls/client_armv7hf.so"
cp -f "$HERE/gunman_armv7hf.so" "$D/dlls/gunman_armv7hf.so"
# run.sh copies the libraries to Xash3D_PND/data/rewolf when their size differs: a rebuild of the same size would be
# left out, so the old copies go
rm -f "$B/data/rewolf/cl_dlls/"*.so "$B/data/rewolf/dlls/"*.so
# gameinfo.txt in the data folder and in this build's own (writable) one, so neither is made from liblist.gam
tr -d '\r' < "$HERE/gameinfo.txt" > "$D/gameinfo.txt"
cp -f "$D/gameinfo.txt" "$B/data/rewolf/gameinfo.txt"
# the pad's +custom (Customize weapon) on L1 / left trigger, fps_max 60: run by the engine at every start, after config.cfg
tr -d '\r' < "$HERE/userconfig.cfg" > "$D/userconfig.cfg"
rm -f "$D/autoexec.cfg"  # the first build put these lines there, where config.cfg (run after it) undid them
# sounds the opening maps (CITY1A, CITY1B, CITY2A, city2b) ask for under ambience/ that no release has there
# (2026-12-19): training_wind_stops is Gunman's own, kept in sound/range/; the others are stand-ins: the ride's
# looping hums (tr1, trainride_rotates_loop) from Half-Life's tram, the passing ships (tr5, tr6, train_driveby)
# from Gunman's fly-bys, trainride_ambient2 from the tram's start. Copied from the card's own game data, only where
# the file is missing (a looping sound needs a source with a loop point, a triggered one-shot one without).
standin() {
    [ -f "$D/sound/ambience/$1" ] && return
    for src in "$2" "$3"; do
        [ -f "$src" ] && { cp "$src" "$D/sound/ambience/$1"; echo "stand-in: ambience/$1 <- ${src#/media/fat/games/dnk/Xash3D/}"; return; }
    done
}
V=/media/fat/games/dnk/Xash3D/valve/sound
standin tr1.wav "$V/plats/ttrain3.wav"
standin tr5.wav "$D/sound/ambience/alienflyby1.wav" "$V/ambience/alienflyby1.wav"
standin train_driveby.wav "$D/sound/ambience/jetflyby1.wav" "$V/ambience/jetflyby1.wav"
standin tr6.wav "$D/sound/ambience/copterfly1.wav" "$V/ambience/jetflyby1.wav"
standin trainride_ambient2.wav "$V/plats/ttrain_start1.wav"
standin trainride_rotates_loop.wav "$V/plats/ttrain1.wav"
standin training_wind_stops.wav "$D/sound/range/training_wind_stops.wav"
# MAYAN0B (a demo level) asks for mechagun2, which no release has either: its sibling mechagun1 (2026-12-19)
standin mechagun2.wav "$D/sound/ambience/mechagun1.wav"
printf '#!/bin/sh\nexec %s/run.sh rewolf "$@"\n' "$B" > "$B/sets/rewolf.sh"; chmod +x "$B/sets/rewolf.sh"
printf '<mistergamedescription>\n  <rbf>%s</rbf>\n  <setname same_dir="1">%s (Pinedra)</setname>\n</mistergamedescription>\n' "$RBF" "$NAME" > "$(d=$(ls -d "/media/fat/_Pinedra Collection" "/media/fat/_Other/_Pinedra Collection" 2> /dev/null | head -1); if [ -n "$d" ]; then mkdir -p "$d/_Boomer Shooter Collection" && echo "$d/_Boomer Shooter Collection"; else echo /media/fat/_Other; fi)/$NAME (Pinedra).mgl"
grep -q "^$NAME (Pinedra)|" "$CORES" || echo "$NAME (Pinedra)|$B/sets/rewolf.sh" >> "$CORES"
# the OSD's saved state of Half-Life (Pinedra) (same engine, same lines: Full screen, sticks, rumble) as the start
CFG="/media/fat/config/Half-Life (Pinedra).CFG"
[ -f "$CFG" ] && [ ! -e "/media/fat/config/$NAME (Pinedra).CFG" ] && cp "$CFG" "/media/fat/config/$NAME (Pinedra).CFG"
[ -f "$MAP" ] && [ ! -e "/media/fat/config/inputs/$NAME (Pinedra)_input_2dc8_6006_v3.map" ] && cp "$MAP" "/media/fat/config/inputs/$NAME (Pinedra)_input_2dc8_6006_v3.map"
sync
echo "installed: $NAME (Pinedra) -> rewolf ($RBF)"
