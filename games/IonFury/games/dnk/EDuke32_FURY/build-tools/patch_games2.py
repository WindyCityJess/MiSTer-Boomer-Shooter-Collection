"""MiSTer: Zombie Crisis (a standalone Duke Nukem 3D total conversion of 2008,
its DUKE3D.GRP of 7 MB with its own scripts, art, maps and music) as a game of
the EDuke32 core: known by the checksum of that GRP, which a zombiecrisis.grpinfo
next to it describes (EDuke32 lists no checksum for it).
usage: patch_games2.py <eduke32/source>
"""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'duke3d/src/mister_port.cpp')
s = open(p, encoding='utf-8').read()
old = '''    { "PLATOONL", "WWII GI: Platoon Leader", NULL,
      "Platoon Leader was not found. It needs PLATOONL.DAT and PLATOONL.DEF with "
      "WW2GI.GRP of World War II GI: copy them to %s/.",
      { PLATOONL_CRC } },
'''
new = old + '''    // Zombie Crisis (Childs/van Dijk, 2008): a stand-alone total conversion
    // whose 7 MB DUKE3D.GRP has everything, described by zombiecrisis.grpinfo
    { "ZOMBIECRISIS", "Zombie Crisis", NULL,
      "Zombie Crisis was not found. Copy DUKE3D.GRP from the game's folder to %s/, "
      "with the zombiecrisis.grpinfo of the add-on.",
      { (int32_t)0x5CA58B1F } },
'''
if new in s:
    print('already patched'); sys.exit(0)
assert s.count(old) == 1, s.count(old)
open(p, 'w', encoding='utf-8', newline='\n').write(s.replace(old, new))
print('patched')
