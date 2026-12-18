#!/bin/sh
# Installs the launcher pictures of the collection's Pinedra entries on the MiSTer (run there, from a copy of this
# folder): pictures/*.png into pinedra/cores.d/pictures, and the forked Pinedra Collection launcher (bin/pinedra-config,
# which shows them) into pinedra/config, the one it replaces kept as pinedra-config.before-pictures. Only at the menu,
# with no update running: Pinedra Collection must not be open. WindyCityJess, 2026-12-18.
HERE=$(cd "$(dirname "$0")" && pwd)
grep -qx MENU /tmp/CORENAME || { echo "not at the menu"; exit 1; }
ps | grep -v grep | grep -q -e update_all -e downloader -e ucf.py -e pinedra_setup && { echo "an update is running"; exit 1; }
C=/media/fat/pinedra/config
P=/media/fat/pinedra/cores.d/pictures
[ -d "$C" ] || { echo "no $C: Pinedra Collection is not installed"; exit 1; }
mkdir -p "$P"
cp -f "$HERE"/pictures/*.png "$P/"
if ! cmp -s "$HERE/bin/pinedra-config" "$C/pinedra-config"; then
    [ -f "$C/pinedra-config.before-pictures" ] || cp "$C/pinedra-config" "$C/pinedra-config.before-pictures"
    cp -f "$HERE/bin/pinedra-config" "$C/pinedra-config.new" && chmod +x "$C/pinedra-config.new" &&
        mv -f "$C/pinedra-config.new" "$C/pinedra-config"
fi
echo "installed: $(ls "$HERE"/pictures/*.png | wc -l) pictures, launcher $(md5sum "$C/pinedra-config" | cut -c1-8)"
