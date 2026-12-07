"""EDuke32 MiSTer (2026-11-19): Plunder & Pillage (Jesse Petrilla / Petrilla Enterprises, 2001,
a free demo of a pirate game on a hacked Duke Nukem 3D 1.5 exe; standalone PIRATE.GRP with its
own ART, palette, sounds, music and three maps, plus the v1.01b update's maps and USER.CON as
loose files) as a game of the core, set EDuke32_PLUNDER, keyed on PIRATE.GRP's CRC.
usage: patch_plunder.py <eduke32 tree>  (idempotent; after patch_paintbrawl.py)"""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'source/duke3d/src/mister_port.cpp'); s = open(p, encoding='utf-8', newline='').read()
crlf = '\r\n' in s
OLD = '''      "with the paintbrawl.grpinfo of the add-on.",
      { (int32_t)0xB44A89DE } },
};'''
NEW = '''      "with the paintbrawl.grpinfo of the add-on.",
      { (int32_t)0xB44A89DE } },
    // Plunder & Pillage (Petrilla Enterprises, 2001, free demo): PIRATE.GRP from the game's
    // folder with the v1.01b update's maps and USER.CON next to it, and the add-on's grpinfo
    { "PLUNDER", "Plunder & Pillage", NULL,
      "Plunder & Pillage was not found. Copy PIRATE.GRP from the game's folder to %s/, with "
      "the plunder.grpinfo of the add-on.",
      { (int32_t)0x01A4C223 } },
};'''
if crlf: OLD, NEW = OLD.replace('\n', '\r\n'), NEW.replace('\n', '\r\n')
if NEW in s:
    print('already'); sys.exit()
assert s.count(OLD) == 1, 'Extreme Paintbrawl entry (patch_paintbrawl.py) not found'
s = s.replace(OLD, NEW); open(p, 'w', encoding='utf-8', newline='').write(s); print('Plunder & Pillage engine OK')
