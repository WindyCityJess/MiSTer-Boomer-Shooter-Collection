#!/bin/sh
# install_on_ss1.sh: puts the collection's changes to Pinedra Collection back after a Pinedra update (and installs them
# the first time). Run it on the MiSTer, from a copy of this folder, at the menu with no update running:
#   - pictures/*.png -> pinedra/cores.d/pictures (the Games page's pictures of the collection's entries)
#   - bin/RELEASE/pinedra-config -> pinedra/config/pinedra-config, RELEASE being pinedra/VERSION: the forked launcher
#     built for that release (rebase_launcher.sh makes it; without one for this release the update's launcher stays)
#   - checks what an update does not replace but depends on: the collection's own core copies in pinedra/config/bsc
#     (made from the released cores below: a new core means corepatch again), the entries' list and their shortcuts.
# CHECK=1 only reports. A copy of this folder kept in pinedra/cores.d/collection_launcher (Pinedra's update leaves
# cores.d alone) is run by Update All Check First after every Update All. WindyCityJess, 2026-12-18.
HERE=$(cd "$(dirname "$0")" && pwd)
PND=/media/fat/pinedra
C=$PND/config
P=$PND/cores.d/pictures
LIST=$PND/cores.d/boomer_shooter_collection.txt
# the released cores the copies in config/bsc were made from (core 1.6.3; shared/Hybrid_MiSTer/pinedra/corepatch)
BASE_125=f936adaac351a1bebc0a99c74a062093   # config/cores/Pinedra Collection 125 MHz.rbf -> bsc/Pinedra Collection 125.rbf
BASE_100=750beb2a977de4f8d094880111b28084   # config/Pinedra Config.rbf                   -> bsc/Pinedra Collection.rbf
warn=0
say() { echo "$*"; }
bad() { echo "!! $*"; warn=1; }

if [ "${CHECK:-0}" != 1 ]; then
    grep -qx MENU /tmp/CORENAME || { echo "not at the menu"; exit 1; }
    # (update_all.sh, not update_all_check_first.sh: that one runs this at its end, Update All done)
    ps | grep -v grep | grep -q -e update_all.sh -e downloader -e ucf.py -e pinedra_setup && { echo "an update is running"; exit 1; }
fi
[ -d "$C" ] || { echo "no $C: Pinedra Collection is not installed"; exit 1; }
REL=$(cat "$PND/VERSION" 2> /dev/null)
say "Pinedra release $REL"

# the pictures
n=$(ls "$HERE"/pictures/*.png 2> /dev/null | wc -l)
if [ "${CHECK:-0}" = 1 ]; then
    m=0; for f in "$HERE"/pictures/*.png; do cmp -s "$f" "$P/$(basename "$f")" || m=$((m+1)); done
    [ $m = 0 ] && say "pictures: all $n in place" || bad "pictures: $m of $n missing or different"
else
    mkdir -p "$P" && cp -f "$HERE"/pictures/*.png "$P/" && say "pictures: $n copied"
fi

# the launcher
B="$HERE/bin/$REL/pinedra-config"
if [ ! -f "$B" ]; then
    bad "launcher: none built for $REL (built: $(ls "$HERE/bin" | tr '\n' ' ')); on the PC, in WSL pinedra-build:"
    bad "  bash rebase_launcher.sh $REL   then copy bin/$REL here and run this again"
elif cmp -s "$B" "$C/pinedra-config"; then
    say "launcher: the fork for $REL is in place"
elif [ "${CHECK:-0}" = 1 ]; then
    bad "launcher: the update's own (the fork for $REL is not installed)"
else
    cp -f "$C/pinedra-config" "$C/pinedra-config.$REL.stock"
    cp -f "$B" "$C/pinedra-config.new" && chmod +x "$C/pinedra-config.new" && mv -f "$C/pinedra-config.new" "$C/pinedra-config" &&
        say "launcher: the fork for $REL installed (the update's kept as pinedra-config.$REL.stock)"
fi

# the core copies the entries load
h125=$(md5sum "$C/cores/Pinedra Collection 125 MHz.rbf" 2> /dev/null | cut -d' ' -f1)
h100=$(md5sum "$C/Pinedra Config.rbf" 2> /dev/null | cut -d' ' -f1)
[ -f "$C/bsc/Pinedra Collection 125.rbf" ] || bad "core: no bsc/Pinedra Collection 125.rbf (the entries' core)"
[ "$h125" = "$BASE_125" ] && say "core: 125 MHz release core unchanged, bsc copy still matches" ||
    bad "core: the 125 MHz release core changed ($h125): make bsc/Pinedra Collection 125.rbf again from it (corepatch/README.md)"
[ "$h100" = "$BASE_100" ] || bad "core: the 100 MHz release core changed ($h100): make bsc/Pinedra Collection.rbf again (corepatch/README.md)"

# the entries and their shortcuts
# their place: Pinedra Collection's menu folder's _Boomer Shooter Collection subfolder (2026-12-19, the launcher's
# sixth patch finds them there); one an older installer put in the menu folder itself or in _Other is moved there
MD=$(ls -d "/media/fat/_Pinedra Collection" "/media/fat/_Other/_Pinedra Collection" 2> /dev/null | head -1)
SUB="$MD/_Boomer Shooter Collection"
e=0; s=0
while IFS='|' read -r name prog; do
    case "$name" in ''|'#'*) continue ;; esac
    e=$((e+1))
    if [ -n "$MD" ] && [ ! -e "$SUB/$name.mgl" ] && [ "${CHECK:-0}" != 1 ]; then
        for o in "$MD/$name.mgl" "/media/fat/_Other/$name.mgl"; do
            [ -f "$o" ] && { mkdir -p "$SUB" && mv "$o" "$SUB/$name.mgl" && say "shortcut moved to the collection's folder: $name"; break; }
        done
    fi
    m=$(ls "$SUB/$name.mgl" "/media/fat/_Pinedra Collection/$name.mgl" "/media/fat/_Other/_Pinedra Collection/$name.mgl" "/media/fat/_Other/$name.mgl" 2> /dev/null | head -1)
    grep -q '<rbf>pinedra/config/bsc/' "$m" 2> /dev/null || { s=$((s+1)); bad "shortcut: $name.mgl missing or not on the bsc core"; }
done < "$LIST"
[ $s = 0 ] && say "entries: $e listed, every shortcut on the bsc core"

# every game at Pinedra's 125 MHz GPU clock (Jess, 2026-12-19): a game's shortcut (one with a setname, so not Pinedra
# Collection's own, which runs at 100 MHz by design) that loads the 100 MHz core file goes to the 125 MHz one.
# Programs' own setup scripts (cvs2_setup.sh, ikaruga_setup.sh, underdefeat_setup.sh) write such shortcuts again.
# The CPU clock is all.cfg's cpu_mhz=, which the driver applies to every program.
g=0
# the standalone setups' copies of games Pinedra Collection has itself (their setup scripts are in
# Scripts/.disabled_20261219 since 2026-12-19): taken out of _Other if they come back
for d in "CVS2 Arcade" "CVS2 Arcade USA" "CVS2 Dreamcast" "Ikaruga" "MVC2 Arcade" "MVC2 Dreamcast" "Super Geometry Dust" "Under Defeat"; do
    f="/media/fat/_Other/$d (Pinedra).mgl"
    [ -f "$f" ] || continue
    if [ "${CHECK:-0}" = 1 ]; then bad "duplicate: $f"; else rm -f "$f" && say "duplicate taken out: $d (Pinedra).mgl"; fi
done
for m in "$SUB"/*.mgl "/media/fat/_Pinedra Collection"/*.mgl "/media/fat/_Other/_Pinedra Collection"/*.mgl /media/fat/_Other/*.mgl; do
    grep -q '<rbf>pinedra/config/Pinedra Collection</rbf>' "$m" 2> /dev/null && grep -q '<setname' "$m" || continue
    g=$((g+1))
    if [ "${CHECK:-0}" = 1 ]; then bad "clock: $m loads the 100 MHz core"; continue; fi
    mkdir -p "$C/bsc/mgl_backup/to125" && cp -p "$m" "$C/bsc/mgl_backup/to125/"
    sed -i 's#<rbf>pinedra/config/Pinedra Collection</rbf>#<rbf>pinedra/config/cores/Pinedra Collection 125 MHz</rbf>#' "$m" &&
        say "clock: $(basename "$m") now on the 125 MHz core"
done
[ $g = 0 ] && say "clock: every game's shortcut on a 125 MHz core"
grep -q '^cpu_mhz=1000' "$PND/settings/all.cfg" 2> /dev/null || bad "clock: all.cfg has no cpu_mhz=1000 (Pinedra Collection's Settings, CPU clock)"
grep -q '^gpu_mhz=125' "$PND/settings/all.cfg" 2> /dev/null || bad "clock: all.cfg has no gpu_mhz=125 (Pinedra Collection's Settings, GPU clock)"

[ $warn = 0 ] && say "all done" || say "see the !! lines"
exit $warn
