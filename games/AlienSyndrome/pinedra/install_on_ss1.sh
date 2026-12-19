#!/bin/sh
# Installs the Alien Syndrome Pinedra entry on the MiSTer. Copy as_view, run.sh, this script, the launcher
# picture alien_syndrome.png and the data files of build-tools/make_port_data.py (*.bin, *.txt, *.wav) to one
# folder on the MiSTer, then:
#   sh install_on_ss1.sh [folder, by default this script's]
# It only copies files: the program folder, the menu entry, the daemon's list line and the launcher's picture.
set -e
S=${1:-$(cd "$(dirname "$0")" && pwd)}
B=/media/fat/games/dnk/AlienSyndrome_PND
PND=/media/fat/pinedra
NAME="Alien Syndrome (Pinedra)"
LIST=$PND/cores.d/boomer_shooter_collection.txt
mkdir -p "$B"
for f in as_view run.sh stage00.bin coll00.bin stage00.txt p1.bin p2.bin; do
    [ -f "$S/$f" ] || { echo "missing $S/$f"; exit 1; }
done
n=0
for p in "$S"/as_view "$S"/run.sh "$S"/*.bin "$S"/*.txt "$S"/*.wav; do
    [ -f "$p" ] || continue
    f=$(basename "$p")
    cmp -s "$p" "$B/$f" || { cp -f "$p" "$B/$f"; n=$((n + 1)); }
done
chmod +x "$B/as_view" "$B/run.sh"
M=$(d=$(ls -d "/media/fat/_Pinedra Collection" "/media/fat/_Other/_Pinedra Collection" 2> /dev/null | head -1); if [ -n "$d" ]; then mkdir -p "$d/_Boomer Shooter Collection" && echo "$d/_Boomer Shooter Collection"; else echo /media/fat/_Other; fi)
cat > "$M/$NAME.mgl" <<EOT
<mistergamedescription>
  <rbf>pinedra/config/bsc/Pinedra Collection 125</rbf>
  <setname same_dir="1">$NAME</setname>
</mistergamedescription>
EOT
if ! grep -q "^$NAME|" "$LIST"; then
    cp -p "$LIST" "$LIST.before_aliensyndrome"
    echo "$NAME|$B/run.sh" >> "$LIST"
    echo "added the list line"
fi
if [ -f "$S/alien_syndrome.png" ]; then
    for p in "$PND/cores.d/pictures" "$PND/cores.d/collection_launcher/pictures"; do
        [ -d "$p" ] && cp -f "$S/alien_syndrome.png" "$p/alien_syndrome.png"
    done
fi
echo "installed: $B ($n files copied, $(ls "$B" | wc -l) there, $(du -sh "$B" | cut -f1)), $M/$NAME.mgl"
grep -n "^$NAME|" "$LIST"
