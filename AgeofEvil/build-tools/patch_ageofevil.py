"""EDuke32 MiSTer (2026-11-19): Age of Evil (a Duke Nukem 3D Atomic total conversion whose
installer replaces DUKE3D.GRP with its own small GRP plus loose CON, ART, map, sound and music
files) as a game of the core, set EDuke32_AGEOFEVIL. build-tools/pack_grp.py packs everything
the installer lays out into one AGEOFEVIL.GRP (CRC 0xE1F82069; 0x0A59E5DD with Duke's sounds in
it, 2026-12-02), keyed here.
usage: patch_ageofevil.py <eduke32 tree>  (idempotent; after patch_plunder.py)"""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'source/duke3d/src/mister_port.cpp'); s = open(p, encoding='utf-8', newline='').read()
crlf = '\r\n' in s
OLD = '''      "the plunder.grpinfo of the add-on.",
      { (int32_t)0x01A4C223 } },
};'''
NEW = '''      "the plunder.grpinfo of the add-on.",
      { (int32_t)0x01A4C223 } },
    // Age of Evil (a Duke 3D Atomic total conversion): AGEOFEVIL.GRP packed from the game's
    // files by the add-on's build-tools/pack_grp.py, with the add-on's ageofevil.grpinfo.
    // 0x0A59E5DD has Duke's own sounds in it, which the game keeps (2026-12-02);
    // 0xE1F82069 is the first pack, without them (the game had only its own 87 sounds)
    { "AGEOFEVIL", "Age of Evil", NULL,
      "Age of Evil was not found. Build AGEOFEVIL.GRP from the game's files and DUKE3D.GRP "
      "with the add-on's pack_grp.py and copy it to %s/, with the ageofevil.grpinfo of the add-on.",
      { (int32_t)0x0A59E5DD, (int32_t)0xE1F82069 } },
};'''
if crlf: OLD, NEW = OLD.replace('\n', '\r\n'), NEW.replace('\n', '\r\n')
if NEW in s:
    print('already'); sys.exit()
assert s.count(OLD) == 1, 'Plunder & Pillage entry (patch_plunder.py) not found'
s = s.replace(OLD, NEW); open(p, 'w', encoding='utf-8', newline='').write(s); print('Age of Evil engine OK')
