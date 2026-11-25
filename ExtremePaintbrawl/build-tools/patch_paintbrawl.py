"""EDuke32 MiSTer (2026-11-19): Extreme Paintbrawl (Creative Carnage / Head Games, 1998, a
paintball game on a modified Duke Nukem 3D 1.3d engine) as a game of the core, set
EDuke32_PAINTBRAWL: PAINTB.GRP (its ART, palette, 15 sounds, the three CON scripts, five
arena maps) keyed on its CRC, the add-on's paintbrawl.grpinfo names PAINT.CON as the script.
The DOS game.exe had changes of its own (team setup from the launcher's GAME.DAT, the
paintball scoring); what the CON scripts carry (the bots, the paint weapon) runs here.
usage: patch_paintbrawl.py <eduke32 tree>  (idempotent; after patch_borgnukem.py)"""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'source/duke3d/src/mister_port.cpp'); s = open(p, encoding='utf-8', newline='').read()
crlf = '\r\n' in s
OLD = '''      "borgnukem.grpinfo of the add-on.",
      { (int32_t)0x33153FD9 } },
};'''
NEW = '''      "borgnukem.grpinfo of the add-on.",
      { (int32_t)0x33153FD9 } },
    // Extreme Paintbrawl (Creative Carnage, 1998): PAINTB.GRP from the game's engine folder,
    // with the add-on's paintbrawl.grpinfo next to it (PAINT.CON is the script)
    { "PAINTBRAWL", "Extreme Paintbrawl", NULL,
      "Extreme Paintbrawl was not found. Copy PAINTB.GRP from the game's engine folder to %s/, "
      "with the paintbrawl.grpinfo of the add-on.",
      { (int32_t)0xB44A89DE } },
};'''
if crlf: OLD, NEW = OLD.replace('\n', '\r\n'), NEW.replace('\n', '\r\n')
if NEW in s:
    print('already'); sys.exit()
assert s.count(OLD) == 1, 'Borg Nukem entry (patch_borgnukem.py) not found'
s = s.replace(OLD, NEW); open(p, 'w', encoding='utf-8', newline='').write(s); print('Extreme Paintbrawl engine OK')
