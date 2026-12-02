"""Age of Evil as one GRP for EDuke32 (2026-11-19). The game's installer replaces DUKE3D.GRP
with Duke3d.grz (palette, tables, lookup, DUKE3D.BIN, timbres) and lays the game's files
loose next to it, renaming Gamez.con/Userz.con/Defsz.con to the engine's names. This packs
all of that into AGEOFEVIL.GRP (KenSilverman group format), which EDuke32 takes as the main
data file by its CRC (0xE1F82069 for the files as shipped).
The installer also runs "kextract duke3d.grp *.voc" first: the game keeps Duke's own sounds
(the weapons, hits, drips...) and brings only 87 of its own. Give DUKE3D.GRP (1.5 Atomic) as
the third argument and every VOC of it the game does not replace is packed too (2026-12-02;
without it the game is silent but for its own sounds: "Sound #122 (shotgun7.voc) not
precached"). With Duke 1.5 Atomic's GRP the result is 438 files, CRC 0x0A59E5DD (see the grpinfo).
usage: pack_grp.py <game folder with Duke3d.grz etc.> <out AGEOFEVIL.GRP> [DUKE3D.GRP]"""
import os, struct, sys, zlib
src, out = sys.argv[1], sys.argv[2]
duke = sys.argv[3] if len(sys.argv) > 3 else None
g = open(os.path.join(src, 'Duke3d.grz'), 'rb').read()
n = struct.unpack_from('<I', g, 12)[0]; off = 16; data = 16 + 16 * n; entries = []
for i in range(n):
    nm = g[off:off + 12].split(b'\0')[0].decode('latin1'); sz = struct.unpack_from('<I', g, off + 12)[0]
    if nm.upper() != 'KGROUP.EXE':
        entries.append((nm.upper(), g[data:data + sz]))
    data += sz; off += 16
ren = {'GAMEZ.CON': 'GAME.CON', 'USERZ.CON': 'USER.CON', 'DEFSZ.CON': 'DEFS.CON'}
skip = {'EVIL.TXT', 'EVIL_INSTALL.BAT', 'EVIL_UNINSTALL.BAT', 'KEXTRACT.EXE', 'KGROUP.EXE', 'NAMES.Z', 'DUKE3D.GRZ'}
for f in sorted(os.listdir(src)):
    p = os.path.join(src, f)
    if not os.path.isfile(p) or f.upper() in skip:
        continue
    nm = ren.get(f.upper(), f.upper()); assert len(nm) <= 12, nm
    entries.append((nm, open(p, 'rb').read()))
if duke:
    g = open(duke, 'rb').read()
    have = {e[0] for e in entries}
    n = struct.unpack_from('<I', g, 12)[0]; off = 16; data = 16 + 16 * n; added = 0
    for i in range(n):
        nm = g[off:off + 12].split(b'\0')[0].decode('latin1').upper(); sz = struct.unpack_from('<I', g, off + 12)[0]
        if nm.endswith('.VOC') and nm not in have:
            entries.append((nm, g[data:data + sz])); added += 1
        data += sz; off += 16
    print("%d of Duke 3D's sounds added" % added)
names = [e[0] for e in entries]; assert len(names) == len(set(names)), 'duplicate names'
buf = bytearray(b'KenSilverman' + struct.pack('<I', len(entries)))
for nm, d in entries:
    buf += nm.encode('latin1').ljust(12, b'\0') + struct.pack('<I', len(d))
for nm, d in entries:
    buf += d
open(out, 'wb').write(buf)
print('%d files, %d bytes, CRC 0x%08X -> %s' % (len(entries), len(buf), zlib.crc32(buf) & 0xffffffff, out))
