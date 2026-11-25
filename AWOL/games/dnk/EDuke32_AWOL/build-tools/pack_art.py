"""AWOL on the MiSTer (2026-11-18 16:00, Jess: "AWOL now takes a long time to
start"): the 447 PNG tiles of mister/tiles (render_models.py) took 14 s of the
35 s start, each decoded and matched to the palette pixel by pixel on the ARM
(DEF tilefromtexture). This packs them into ART files, one per run of
consecutive tile numbers (60 files, 14 MB), which the engine reads straight
into its tile cache, and puts `artfile` lines in mister/awol_mister.def in
place of the tilefromtexture ones. The conversion is the engine's: nearest
palette color (indexes 0..254) for every fully opaque pixel, index 255 for
the rest (alphacut 255), the tile's original picanm (offsets, animation)
kept where the GRP's ART has the tile.
usage: pack_art.py <awol.grp> <set folder>   (after render_models.py; idempotent)"""
import os, re, struct, sys, zipfile
import numpy as np
from PIL import Image

grp, setdir = sys.argv[1], sys.argv[2]
z = zipfile.ZipFile(grp)
def find(n): return [x for x in z.namelist() if x.lower() == n.lower()][0]
pal = (np.frombuffer(z.read(find('palette.dat'))[:768], np.uint8).reshape(256, 3).astype(np.int32) << 2)[:255]
art = z.read(find('tiles000.art')); hdr = 8 if art[:8] == b'BUILDART' else 0
_v, _n, _s, _e = struct.unpack_from('<iiii', art, hdr); _c = _e - _s + 1
opicanm = np.frombuffer(art, '<i4', _c, hdr + 16 + 4 * _c)

mdir = os.path.join(setdir, 'mister'); tdir = os.path.join(mdir, 'tiles'); adir = os.path.join(mdir, 'art')
os.makedirs(adir, exist_ok=True)
for f in os.listdir(adir):
    if f.endswith('.art'): os.remove(os.path.join(adir, f))
tiles = sorted(int(f[:-4]) for f in os.listdir(tdir) if re.match(r'\d+\.png$', f))

def match(rgb):
    """nearest palette index 0..254 of every row of an (n, 3) uint8 array"""
    u, inv = np.unique(rgb, axis=0, return_inverse=True)
    idx = np.empty(len(u), np.uint8)
    for i in range(0, len(u), 2048):
        d = ((u[i:i + 2048, None, :].astype(np.int32) - pal[None, :, :]) ** 2).sum(2)
        idx[i:i + 2048] = d.argmin(1)
    return idx[inv.ravel()]

runs = []; s = p = tiles[0]
for t in tiles[1:]:
    if t != p + 1: runs.append((s, p)); s = t
    p = t
runs.append((s, p))

lines, total = [], 0
for a, b in runs:
    sx, sy, pa, data = [], [], [], []
    for t in range(a, b + 1):
        im = np.asarray(Image.open(os.path.join(tdir, '%d.png' % t)).convert('RGBA'))
        h, w = im.shape[:2]
        ix = match(im[:, :, :3].reshape(-1, 3))
        ix[im[:, :, 3].reshape(-1) < 255] = 255          # alphacut 255, as the DEF line had it
        data.append(np.ascontiguousarray(ix.reshape(h, w).T).tobytes())   # ART is column-major
        sx.append(w); sy.append(h); pa.append(int(opicanm[t - _s]) if _s <= t <= _e else 0)
        total += w * h
    n = b - a + 1
    with open(os.path.join(adir, '%d.art' % a), 'wb') as f:
        f.write(struct.pack('<iiii', 1, n, a, b))
        f.write(struct.pack('<%dh' % n, *sx)); f.write(struct.pack('<%dh' % n, *sy)); f.write(struct.pack('<%di' % n, *pa))
        for d in data: f.write(d)
    lines.append('artfile { file "mister/art/%d.art" }' % a)
print('%d tiles in %d ART files, %.1f MB' % (len(tiles), len(runs), total / 1e6))

dp = os.path.join(mdir, 'awol_mister.def'); s = open(dp, encoding='latin1', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
pat = re.compile(r'(?m)^(?:tilefromtexture \d+ \{ file "mister/tiles/\d+\.png" \}|artfile \{ file "mister/art/\d+\.art" \}|// (?:the tiles as ART|ART files: ).*)\r?\n')
m = pat.search(s); assert m, 'no tile lines in the def'
block = nl.join(['// the tiles as ART (build-tools/pack_art.py from mister/tiles/*.png): read straight into the',
                 '// tile cache, where the PNGs took 14 s of palette matching at every start (2026-11-18)'] + lines) + nl
s = pat.sub('', s)
s = s[:m.start()] + block + s[m.start():]
open(dp, 'w', encoding='latin1', newline='').write(s)
print('def rewritten:', dp, '(%d artfile lines)' % len(lines))
