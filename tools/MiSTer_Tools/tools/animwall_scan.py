#!/usr/bin/env python3
"""Which EDuke32 sets' maps use Duke Nukem 3D's animated-wall tile numbers (WindyCityJess, written with AI
assistance, 2026-12-04; WindyCityJess: "Check other games that reuse Duke's animated tile numbers").

G_SetupSpecialWalls() treats every wall whose texture is one of Duke's W_TECHWALL / SCREENBREAK / FEMPIC /
forcefield / fan tiles as animated, and ends the game past 512 of them in a map ("Too many 'anim' walls").
Under "dynamicremap" a tile no define maps still reads as Duke's tile of the same number (tileGetMapping()
returns it unchanged). This lists, per set and map, the walls on such numbers, split into
  intended    the set's art at that number is Duke's own (real tech walls, broken screens, fans)
  accidental  the set's art there is its own: those walls animate as Duke's by mistake (flicker, break)
and flags maps over 512.

Resources as the engine sees them: Duke's GRP (when the set has one, or the reference), the set's GRPs and
zips, then its loose files (last wins). Ion Fury is not scanned (its own program).
usage: animwall_scan.py <games/dnk folder> <duke_dynnames.txt>     (runs on the MiSTer: python3 is there)"""
import io
import os
import re
import struct
import sys
import zipfile

ROOT, NAMES = sys.argv[1], sys.argv[2]
DYN = {nm: int(v) for nm, v in re.findall(r'^(\w+) (\d+)$', open(NAMES).read(), re.M)}
ANIMRE = r'(W_FORCEFIELD|BIGFORCE|FANSHADOW|FANSPRITE|W_TECHWALL\d+|SCREENBREAK\d+|W_SCREENBREAK|FEMPIC\d+)$'
ANIM = {v: nm for nm, v in DYN.items() if re.match(ANIMRE, nm)}
FORCE = {DYN['W_FORCEFIELD'], DYN['BIGFORCE'], DYN['FANSHADOW'], DYN['FANSPRITE']}


EXTS = ('.ART', '.MAP', '.CON', '.BN')   # .BN: Borg Nukem's maps


def grp_entries(path):
    """(name, stream, size) of a GRP's ART, MAP, CON files; a ".grp" that is a zip (A.W.O.L.) as a zip"""
    with open(path, 'rb') as f:
        head = f.read(12)
        if head[:2] == b'PK':
            yield from zip_entries(path)
            return
        if head != b'KenSilverman':
            return
        n = struct.unpack('<I', f.read(4))[0]
        ents = [(f.read(12).rstrip(b'\0').decode('latin1').upper(), struct.unpack('<I', f.read(4))[0]) for _ in range(n)]
        off = 16 + 16 * n
        for name, size in ents:
            if name.endswith(EXTS):
                f.seek(off)
                yield name, f, size
            off += size


def zip_entries(path):
    try:
        z = zipfile.ZipFile(path)
    except Exception:
        return
    for i in z.infolist():
        name = os.path.basename(i.filename).upper()
        if name.endswith(EXTS):
            with z.open(i) as f:
                yield name, f, i.file_size


def skip(f, n):
    try:
        f.seek(n, 1)
    except Exception:
        while n > 0:
            n -= len(f.read(min(n, 1 << 20)) or b'x' * n)


def art_tiles(f, into):
    """the tiles at Duke's animated numbers of an ART, read tile by tile (A.W.O.L.'s is 347 MB)"""
    ver, numt, ls, le = struct.unpack('<iiii', f.read(16))
    cnt = le - ls + 1
    if not 0 < cnt < 65536:
        return
    xs = struct.unpack('<%dh' % cnt, f.read(2 * cnt))
    ys = struct.unpack('<%dh' % cnt, f.read(2 * cnt))
    f.read(4 * cnt)
    for i in range(cnt):
        n = max(xs[i], 0) * max(ys[i], 0)
        if ls + i in ANIM:
            into[ls + i] = f.read(n)
        else:
            skip(f, n)


def walls(m):
    """picnum, overpicnum of every wall of a v7 map"""
    if len(m) < 24 or struct.unpack_from('<i', m, 0)[0] not in (7, 8, 9):
        return
    p = 20
    nsec = struct.unpack_from('<H', m, p)[0]; p += 2 + 40 * nsec
    nw = struct.unpack_from('<H', m, p)[0]; p += 2
    for i in range(nw):
        yield struct.unpack_from('<hh', m, p + 16)
        p += 32


def load(sources):
    """art at the animated numbers, maps, and the CON scripts"""
    art, maps, cons = {}, {}, {}
    for kind, path in sources:
        if kind == 'file':
            f = open(path, 'rb')
            it = [(os.path.basename(path).upper(), f, os.path.getsize(path))]
        else:
            it = grp_entries(path) if kind == 'grp' else zip_entries(path)
        for name, f, size in it:
            if name.endswith('.ART'):
                try:
                    art_tiles(f, art)
                except Exception:
                    pass
            elif name.endswith(('.MAP', '.BN')):
                maps[name] = f.read(size)
            else:
                cons[name] = f.read(size).decode('latin1', 'replace')
    return art, maps, cons


duke_ref = {}
_ref = os.path.join(ROOT, 'EDuke32', 'duke3d.grp')
if os.path.exists(_ref):
    duke_ref, _, _ = load([('grp', _ref)])

print('set                  map           walls on Duke anim numbers: intended / ACCIDENTAL   (max 512)')
for set_ in sorted(d for d in os.listdir(ROOT) if d.startswith('EDuke32') and d != 'EDuke32_FURY'):
    top = os.path.join(ROOT, set_)
    if not os.path.isdir(top):
        continue
    grps, zips, loose = [], [], []
    for dp, dn, fn in os.walk(top):
        dn[:] = [d for d in dn if d.lower() not in ('help', 'logos', 'saves', 'config', 'oled', 'covers') and not d.startswith('pre_')]   # pre_*: backups
        for f in sorted(fn):
            q = os.path.join(dp, f); lf = f.lower()
            if lf.endswith('.grp'):
                (grps.insert(0, q) if lf == 'duke3d.grp' else grps.append(q))   # Duke's first, the add-on's after
            elif lf.endswith(('.zip', '.pk3')):
                zips.append(q)
            elif lf.endswith(('.art', '.map', '.con', '.bn')):
                loose.append(q)
    srcs = [('grp', g) for g in grps] + [('zip', z) for z in zips] + [('file', f) for f in loose]
    art, maps, cons = load(srcs)
    remap = any(re.search(r'^\s*dynamicremap\b', c, re.M) for c in cons.values())
    named = set()
    if remap:
        for c in cons.values():
            named |= {int(v) for nm, v in re.findall(r'^\s*define\s+(\w+)\s+(-?\d+)', c, re.M) if nm in DYN}
    any_ = False
    for mname in sorted(maps):
        intended = accidental = 0; acc_tiles = {}
        for pic, over in walls(maps[mname]):
            hit = [t for t in (pic,) if t in ANIM] + [t for t in (over,) if t in FORCE]
            hit = [t for t in hit if not (remap and t in named)]
            if not hit:
                continue
            t = hit[0]
            mine = art.get(t, duke_ref.get(t))
            if mine is not None and mine == duke_ref.get(t):
                intended += 1
            else:
                accidental += 1; acc_tiles[t] = acc_tiles.get(t, 0) + 1
        if intended or accidental:
            any_ = True
            flag = '  OVER 512: the game quits loading it' if intended + accidental > 512 else ''
            top3 = ', '.join('%d %s x%d' % (t, ANIM[t], c) for t, c in sorted(acc_tiles.items(), key=lambda x: -x[1])[:3])
            print('%-20s %-13s %5d / %-5d %s%s' % (set_, mname, intended, accidental, top3, flag))
    if not any_:
        print('%-20s (%d maps%s): none' % (set_, len(maps), ', dynamicremap' if remap else ''))
