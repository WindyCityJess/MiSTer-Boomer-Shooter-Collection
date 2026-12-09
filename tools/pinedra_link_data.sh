#!/bin/sh
# Pinedra Collection's games read their data from /media/fat/games/pinedra/<game>/. This links each data file there
# to the copy the hybrid sets already have in /media/fat/games/dnk/, instead of copying it (WindyCityJess, written with
# AI assistance, 2026-12-09; MiSTer's exFAT driver takes symbolic links). The game folders stay real folders, so each
# Pinedra game's settings and saves stay its own. A real file already in place is kept. Run on the MiSTer, then
# Pinedra Collection's `/media/fat/pinedra/config/run.sh --sync-menu` puts the games into the menu.
# On the SS1 2026-12-09: 1 -> 14 of 22 games ready (Doom x4, Heretic, Hexen x2, Duke Nukem 3D, Quake x3, Quake II x3).
D=/media/fat/games/dnk
P=/media/fat/games/pinedra
lnk() {   # <file below games/dnk> <file below games/pinedra>
    [ -f "$D/$1" ] || { echo "missing: $D/$1"; return; }
    mkdir -p "$(dirname "$P/$2")"
    if [ -e "$P/$2" ] && [ ! -L "$P/$2" ]; then echo "kept (a real file): $2"; return; fi
    ln -sfn "$D/$1" "$P/$2" && echo "$2 -> $1"
}
lnk CrispyDoom/DOOM.WAD doom/doom.wad
lnk CrispyDoom/DOOM2.WAD doom/doom2/doom2.wad
lnk CrispyDoom/PLUTONIA.WAD doom/plutonia/plutonia.wad
lnk CrispyDoom/TNT.WAD doom/tnt/tnt.wad
lnk CrispyDoom/HEXEN.WAD hexen/hexen.wad
lnk CrispyDoom/HEXDD.WAD hexen/deathkings/hexdd.wad
lnk CrispyDoom/HERETIC.WAD hexen/heretic/heretic.wad
lnk EDuke32/duke3d.grp duke3d/DUKE3D.GRP
lnk ChocolateQuake/id1/PAK0.PAK quake/id1/pak0.pak
lnk ChocolateQuake/id1/PAK1.PAK quake/id1/pak1.pak
lnk ChocolateQuake/hipnotic/pak0.pak quake/hipnotic/pak0.pak
lnk ChocolateQuake/rogue/pak0.pak quake/rogue/pak0.pak
lnk YQuake2/baseq2/pak0.pak q2/baseq2/pak0.pak
lnk YQuake2/baseq2/pak1.pak q2/baseq2/pak1.pak
lnk YQuake2/xatrix/pak0.pak q2/xatrix/pak0.pak
lnk YQuake2/rogue/pak0.pak q2/rogue/pak0.pak
