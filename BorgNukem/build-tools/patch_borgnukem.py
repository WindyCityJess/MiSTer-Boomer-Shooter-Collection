"""EDuke32 MiSTer (2026-11-19): Borg Nukem (Kef_Nukem and 4of10, 2002, a free Duke Nukem 3D
total conversion that is a complete game of its own: BORG3D.GRP carries its ART, palette,
sounds, music and the 25 maps, and needs no DUKE3D.GRP) as a game of the core, set
EDuke32_BORGNUKEM. The engine's game table gets the entry keyed on BORG3D.GRP's CRC, the
add-on's borgnukem.grpinfo describes the GRP (GAME.CON, GAMEFLAG_DUKE, no dependency).
usage: patch_borgnukem.py <eduke32 tree>  (idempotent; after patch_ehighways.py)"""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'source/duke3d/src/mister_port.cpp'); s = open(p, encoding='utf-8', newline='').read()
crlf = '\r\n' in s
OLD = '''      "(data.grp, the CON files, duke3d.def, TILES*.ART, Texture, Sounds, scene.map) to %s/.",
      { (int32_t)0xAD3328BD } },
};'''
NEW = '''      "(data.grp, the CON files, duke3d.def, TILES*.ART, Texture, Sounds, scene.map) to %s/.",
      { (int32_t)0xAD3328BD } },
    // Borg Nukem (Kef_Nukem and 4of10, 2002, free): BORG3D.GRP is the whole game (its own
    // ART, palette, sounds, music and maps), with the add-on's borgnukem.grpinfo next to it
    { "BORGNUKEM", "Borg Nukem", NULL,
      "Borg Nukem was not found. Copy BORG3D.GRP from the game's BN folder to %s/, with the "
      "borgnukem.grpinfo of the add-on.",
      { (int32_t)0x33153FD9 } },
};'''
if crlf: OLD, NEW = OLD.replace('\n', '\r\n'), NEW.replace('\n', '\r\n')
if NEW in s:
    print('already'); sys.exit()
assert s.count(OLD) == 1, 'Electric Highways entry (patch_ehighways.py) not found'
s = s.replace(OLD, NEW); open(p, 'w', encoding='utf-8', newline='').write(s); print('Borg Nukem engine OK')
