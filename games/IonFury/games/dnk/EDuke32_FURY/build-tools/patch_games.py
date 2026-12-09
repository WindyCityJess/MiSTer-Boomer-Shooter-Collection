"""MiSTer: NAM, World War II GI and Platoon Leader as games of the EDuke32 core.

EDuke32 knows the three by the checksums of their GRP files (grpscan.cpp) and
plays them with their own CON scripts. Here they get entries in the port's
table of games, so that a menu entry with the set name EDuke32_NAM,
EDuke32_WW2GI or EDuke32_PLATOONL starts the one it names, with a message on
the core's picture when its files are not in the folder.
usage: patch_games.py <eduke32/source>
"""
import os, sys

root = sys.argv[1]
p = os.path.join(root, 'duke3d/src/mister_port.cpp')
s = open(p, encoding='utf-8').read()
old = '''      { (int32_t)0x7CD82A3B, (int32_t)0xCF928A58 } },
};
#define NUM_GAMES ARRAY_SSIZE(Games)
#define NO_GAME "No game data found. Copy DUKE3D.GRP'''
new = '''      { (int32_t)0x7CD82A3B, (int32_t)0xCF928A58 } },
    // the other games of the Duke Nukem 3D engine EDuke32 plays, each in a
    // folder of its own (games/dnk/EDuke32_<id>/, with a launch script that
    // runs the game there)
    { "NAM", "NAM", NULL,
      "NAM was not found. Copy NAM.GRP, NAM.CON and NAM.RTS from the game's folder "
      "to %s/.",
      { NAM_CRC, NAPALM_CRC } },
    { "WW2GI", "WWII GI", NULL,
      "World War II GI was not found. Copy WW2GI.GRP and WW2GI.RTS from the game's "
      "folder to %s/.",
      { WW2GI_CRC } },
    { "PLATOONL", "WWII GI: Platoon Leader", NULL,
      "Platoon Leader was not found. It needs PLATOONL.DAT and PLATOONL.DEF with "
      "WW2GI.GRP of World War II GI: copy them to %s/.",
      { PLATOONL_CRC } },
};
#define NUM_GAMES ARRAY_SSIZE(Games)
#define NO_GAME "No game data found. Copy DUKE3D.GRP'''
if new in s:
    print('already patched'); sys.exit(0)
assert s.count(old) == 1, s.count(old)
s = s.replace(old, new)
old2 = '''    "DUKEZONE2.GRP, PENTHOUS.ZIP) next to it."'''
new2 = '''    "DUKEZONE2.GRP, PENTHOUS.ZIP) next to it. NAM (NAM.GRP) and World War II GI " \
    "(WW2GI.GRP) go into games/dnk/EDuke32_NAM/ and games/dnk/EDuke32_WW2GI/."'''
assert s.count(old2) == 1, s.count(old2)
s = s.replace(old2, new2)
open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('patched')
