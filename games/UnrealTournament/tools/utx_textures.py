"""Unreal Tournament on the MiSTer: textures out of a UE1 package (WindyCityJess, written with AI assistance,
2026-12-04), for the start-screen logo (Textures/Logo.utx holds UTLogo1..3). Reads the package's name, import and
export tables, the Texture objects' properties (USize, VSize, Palette), their first mip and the palette object, and
writes each texture as a PNG. usage: utx_textures.py <package.utx> <out dir> [name ...]"""
import os, struct, sys
from PIL import Image

b = open(sys.argv[1], 'rb').read()
out = sys.argv[2]; want = set(sys.argv[3:])
os.makedirs(out, exist_ok=True)
ver = struct.unpack_from('<H', b, 4)[0]
_, nnames, noff, nexp, eoff, nimp, ioff = struct.unpack_from('<IIIIIII', b, 8)

def idx(p):
    v = b[p]; neg = v & 0x80; n = v & 0x3f; p += 1
    if v & 0x40:
        sh = 6
        while True:
            v = b[p]; p += 1; n |= (v & 0x7f) << sh; sh += 7
            if not v & 0x80: break
    return (-n if neg else n), p

names = []; p = noff
for i in range(nnames):
    ln, p = idx(p); names.append(b[p:p + ln - 1].decode('latin1')); p += ln + 4
imports = []; p = ioff
for i in range(nimp):
    cp, p = idx(p); cn, p = idx(p); pk = struct.unpack_from('<i', b, p)[0]; p += 4; nm, p = idx(p)
    imports.append((names[cp], names[cn], names[nm]))
exports = []; p = eoff
for i in range(nexp):
    cls, p = idx(p); sup, p = idx(p); grp = struct.unpack_from('<I', b, p)[0]; p += 4
    nm, p = idx(p); fl = struct.unpack_from('<I', b, p)[0]; p += 4; sz, p = idx(p); off = 0
    if sz > 0: off, p = idx(p)
    exports.append({'name': names[nm], 'class': cls, 'size': sz, 'offset': off})

def classname(ref):
    if ref < 0: return imports[-ref - 1][2]
    if ref > 0: return exports[ref - 1]['name']
    return 'None'

def properties(p):
    """the property list of an object: returns ({name: value}, position after 'None')."""
    props = {}
    while True:
        ni, p = idx(p); name = names[ni]
        if name == 'None': return props, p
        info = b[p]; p += 1
        ptype = info & 0x0f; sizecode = (info >> 4) & 7; arr = info & 0x80
        if ptype == 10:   # struct: the struct's name
            sn, p = idx(p)
        size = {0: 1, 1: 2, 2: 4, 3: 12, 4: 16}.get(sizecode)
        if sizecode == 5: size = b[p]; p += 1
        elif sizecode == 6: size = struct.unpack_from('<H', b, p)[0]; p += 2
        elif sizecode == 7: size = struct.unpack_from('<I', b, p)[0]; p += 4
        if ptype == 3:    # bool: the value is the array bit
            props[name] = bool(arr); continue
        if arr and ptype != 3:   # an array index
            ai = b[p]; p += 1
            if ai & 0x80: p += 1 if not ai & 0x40 else 3
        start = p
        if ptype == 1: props[name] = b[p]
        elif ptype == 2: props[name] = struct.unpack_from('<i', b, p)[0]
        elif ptype == 4: props[name] = struct.unpack_from('<f', b, p)[0]
        elif ptype == 5: v, _ = idx(p); props[name] = classname(v)
        elif ptype == 6: v, _ = idx(p); props[name] = names[v]
        p = start + size
    return props, p

by_name = {e['name']: e for e in exports}

def read_palette(e):
    p = e['offset']; _, p = properties(p); n, p = idx(p)
    return [tuple(b[p + i * 4:p + i * 4 + 3]) for i in range(n)]

for e in exports:
    cls = classname(e['class'])
    if cls not in ('Texture', 'FireTexture') or (want and e['name'] not in want): continue
    p = e['offset']; props, p = properties(p)
    mips = b[p]; p += 1
    if ver >= 63: p += 4                       # the offset past the mip's data
    size, p = idx(p); data = b[p:p + size]; p += size
    w, h = struct.unpack_from('<II', b, p)
    pal = None
    pname = props.get('Palette')
    if pname and pname in by_name: pal = read_palette(by_name[pname])
    print('%s: %dx%d, %d mips, palette %s (%d colours), props %s' % (e['name'], w, h, mips, pname, len(pal) if pal else 0,
          {k: v for k, v in props.items() if k in ('USize', 'VSize', 'UClamp', 'VClamp', 'bMasked')}))
    if len(data) < w * h: print('  short mip data'); continue
    im = Image.frombytes('P', (w, h), bytes(data[:w * h]))
    if pal:
        flat = []
        for c in pal: flat += list(c)
        im.putpalette(flat + [0] * (768 - len(flat)))
    im.convert('RGB').save(os.path.join(out, e['name'] + '.png'))
