#!/bin/bash
# EDuke32 sets on the SS1: the OSD options and the game's settings Jess wants
# as defaults (2026-11-16). OSD status bits in /media/fat/config/<set>.CFG:
# Scandoubler HQ2x (bit 2), Resolution 640x200 (bit 24), L/R stick 50% (bits
# 27,28 and 30,31), Aspect ratio Full Screen (bit 121): 06 00 00 d9 .. 02.
# Game settings in settings.cfg of each set folder.
CFG='\x06\x00\x00\xd9\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x02'
for set in EDuke32 EDuke32_DN3D EDuke32_DC EDuke32_VACA EDuke32_NW EDuke32_DZ2 EDuke32_PP \
           EDuke32_FURY EDuke32_NAM EDuke32_WW2GI EDuke32_PLATOONL EDuke32_ZOMBIECRISIS EDuke32_DUKEPLUS EDuke32_AWOL; do
    printf "$CFG" > "/media/fat/config/$set.CFG"
done
ls -la /media/fat/config/EDuke32*.CFG | wc -l
setkv() { # file key value
    if grep -q "^$2 " "$1" 2>/dev/null; then sed -i "s|^$2 .*|$2 \"$3\"|" "$1"; else echo "$2 \"$3\"" >> "$1"; fi
}
for d in /media/fat/games/dnk/EDuke32 /media/fat/games/dnk/EDuke32_FURY /media/fat/games/dnk/EDuke32_NAM /media/fat/games/dnk/EDuke32_WW2GI \
         /media/fat/games/dnk/EDuke32_ZOMBIECRISIS /media/fat/games/dnk/EDuke32_DUKEPLUS /media/fat/games/dnk/EDuke32_AWOL; do
    f="$d/settings.cfg"
    setkv "$f" r_usenewaspect 1
    setkv "$f" fov 120
    setkv "$f" r_upscalefactor 2
    setkv "$f" in_joystickaimweight 8
    setkv "$f" in_joystickviewcentering 8
    setkv "$f" in_joystickaimassist 1
    echo "$f: $(grep -c "" "$f") lines"
done
# Platoon Leader shares the WW2GI folder; DukePlus keeps its settings in its mod folder
mkdir -p /media/fat/games/dnk/EDuke32_DUKEPLUS/DukePlus && cp /media/fat/games/dnk/EDuke32_DUKEPLUS/settings.cfg /media/fat/games/dnk/EDuke32_DUKEPLUS/DukePlus/settings.cfg
grep -i "fov\|aspect\|upscale\|joystick" /media/fat/games/dnk/EDuke32_FURY/settings.cfg
