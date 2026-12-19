#!/bin/sh
# Installs the Alien Syndrome Pinedra entry on the MiSTer. Copy this folder's files and the data files to one
# folder on the MiSTer (as_view, run.sh, stage00.bin, p1.bin, p2.bin, coll00.bin, alien_syndrome.png), then:
#   sh install_on_ss1.sh [folder, by default this script's]
# It only copies files: the program folder, the menu entry, the daemon's list line and the launcher's picture.
set -e
S=${1:-$(cd "$(dirname "$0")" && pwd)}
B=/media/fat/games/dnk/AlienSyndrome_PND
PND=/media/fat/pinedra
NAME="Alien Syndrome (Pinedra)"
LIST=$PND/cores.d/boomer_shooter_collection.txt
mkdir -p "$B"
for f in as_view run.sh stage00.bin p1.bin p2.bin coll00.bin; do
    [ -f "$S/$f" ] || { echo "missing $S/$f"; exit 1; }
    cmp -s "$S/$f" "$B/$f" || cp -f "$S/$f" "$B/$f"
done
chmod +x "$B/as_view" "$B/run.sh"
cat > "/media/fat/_Other/$NAME.mgl" <<EOT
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
for p in "$PND/cores.d/pictures" "$PND/cores.d/collection_launcher/pictures"; do
    [ -d "$p" ] && cp -f "$S/alien_syndrome.png" "$p/alien_syndrome.png"
done
echo "installed: $B, _Other/$NAME.mgl, picture alien_syndrome.png"
ls -l "$B"; grep -n "^$NAME|" "$LIST"; ls -l "$PND/cores.d/pictures/alien_syndrome.png"
