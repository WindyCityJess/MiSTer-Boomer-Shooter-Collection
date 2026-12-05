"""A.W.O.L. on the MiSTer: the view tiles as an ART file (WindyCityJess, written with AI assistance, 2026-12-04).
render_models.py writes one PNG per view tile and a `tilefromtexture` line each in mister/awol_mister.def: 1364
PNGs, 175 MB, which the game decodes at every start, minutes on the SS1's ARM (Jess, 2026-12-04 evening: "AWOL not
loading"). This packs every tile numbered above the game's own art (tiles000.art ends at 12000) into
<set>/tiles001.art, which the engine loads after the game's tiles000.art without decoding anything, and rewrites the
def to keep only the low tiles (the game's own panels, 1247 and the like) as PNGs. Pixels go to the game's palette
(PALETTE.DAT) by nearest colour; a PNG's transparent pixels are index 255.
usage: views_to_art.py <awol.grp> <set folder>   (after render_models.py; idempotent)"""
import os, re, struct, sys, zipfile
import numpy as np
from PIL import Image

grp, setdir = sys.argv[1], sys.argv[2]
mister = os.path.join(setdir, 'mister')
z = zipfile.ZipFile(grp)
names = {n.lower(): n for n in z.namelist()}
pal = np.frombuffer(z.read(names['palette.dat'])[:768], dtype=np.uint8).reshape(256, 3).astype(np.int32) << 2
hdr = z.open(names['tiles000.art']).read(16)
_, _, game_start, game_end = struct.unpack('<4i', hdr)
FIRST = game_end + 1          # the first tile the game's art does not define
print('the game art ends at tile %d; the view ART starts at %d' % (game_end, FIRST))

# the nearest palette colour for every 5-bit RGB cell (index 255 is the transparent one, never a colour)
cube = np.stack(np.meshgrid(np.arange(32), np.arange(32), np.arange(32), indexing='ij'), -1).reshape(-1, 3) * 8 + 4
d = ((cube[:, None, :] - pal[None, :255, :]) ** 2).sum(-1)
lut = d.argmin(1).astype(np.uint8).reshape(32, 32, 32)

def to_indices(im):
    a = np.asarray(im.convert('RGBA'))
    idx = lut[a[..., 0] >> 3, a[..., 1] >> 3, a[..., 2] >> 3]
    idx[a[..., 3] < 128] = 255
    return idx

deflines = open(os.path.join(mister, 'awol_mister.def'), encoding='utf-8').read().split('\n')
tiles = {}
keep = []
for l in deflines:
    m = re.match(r'tilefromtexture (\d+) \{ file "(mister/tiles/\d+\.png)" \}', l)
    if m and int(m.group(1)) >= FIRST:
        tiles[int(m.group(1))] = os.path.join(setdir, m.group(2).replace('/', os.sep))
    else:
        keep.append(l)
if not tiles:
    print('nothing to pack (the def has no PNG tiles above %d)' % game_end); sys.exit(0)
start, end = min(tiles), max(tiles)
print('%d tiles, %d..%d, %d low tiles stay as PNG' % (len(tiles), start, end, sum(1 for l in keep if l.startswith('tilefromtexture'))))
n = end - start + 1
xs = np.zeros(n, np.int16); ys = np.zeros(n, np.int16); anm = np.zeros(n, np.int32)
blobs = []
for t in range(start, end + 1):
    if t in tiles:
        idx = to_indices(Image.open(tiles[t]))
        h, w = idx.shape
        xs[t - start] = w; ys[t - start] = h
        blobs.append(np.ascontiguousarray(idx.T).tobytes())    # ART is column-major: x outer, y inner
out = os.path.join(setdir, 'tiles001.art')
with open(out, 'wb') as f:
    f.write(struct.pack('<4i', 1, n, start, end))
    f.write(xs.tobytes()); f.write(ys.tobytes()); f.write(anm.tobytes())
    for b in blobs: f.write(b)
print('%s: %d bytes' % (out, os.path.getsize(out)))

# The stand-ins inside the game's own art range (12001..12187 and the like, render_models.py's "dummy tiles and
# art-less model tiles") go to tiles002.art the same way; the game's tiles in between are copied from tiles000.art
# so the file replaces nothing it should not (an ART entry of 0 x 0 would wipe the game's tile).
low = {}
rest = []
for l in keep:
    m = re.match(r'tilefromtexture (\d+) \{ file "(mister/tiles/\d+\.png)" \}', l)
    if m and game_start <= int(m.group(1)) <= game_end and int(m.group(1)) >= 12000:
        low[int(m.group(1))] = os.path.join(setdir, m.group(2).replace('/', os.sep))
    else:
        rest.append(l)
if low:
    s2, e2 = min(low), max(low)
    af = z.open(names['tiles000.art'])
    ghdr = af.read(16); gn = game_end - game_start + 1
    gxs = np.frombuffer(af.read(2 * gn), np.int16); gys = np.frombuffer(af.read(2 * gn), np.int16); ganm = np.frombuffer(af.read(4 * gn), np.int32)
    goff = 16 + 8 * gn + np.concatenate(([0], np.cumsum(gxs.astype(np.int64) * gys.astype(np.int64))))
    n2 = e2 - s2 + 1
    xs2 = np.zeros(n2, np.int16); ys2 = np.zeros(n2, np.int16); anm2 = np.zeros(n2, np.int32); blobs2 = []
    pos = af.tell(); copied = 0
    for t in range(s2, e2 + 1):
        i = t - s2
        if t in low:
            idx = to_indices(Image.open(low[t])); h, w = idx.shape
            xs2[i] = w; ys2[i] = h; blobs2.append(np.ascontiguousarray(idx.T).tobytes())
        else:
            g = t - game_start; size = int(gxs[g]) * int(gys[g])
            xs2[i] = gxs[g]; ys2[i] = gys[g]; anm2[i] = ganm[g]
            if size:
                af.seek(int(goff[g])); blobs2.append(af.read(size)); copied += 1
    out2 = os.path.join(setdir, 'tiles002.art')
    with open(out2, 'wb') as f:
        f.write(struct.pack('<4i', 1, n2, s2, e2))
        f.write(xs2.tobytes()); f.write(ys2.tobytes()); f.write(anm2.tobytes())
        for b in blobs2: f.write(b)
    print('%s: %d stand-ins %d..%d, %d game tiles copied between them, %d bytes' % (out2, len(low), s2, e2, copied, os.path.getsize(out2)))
    keep = rest
    note2 = '// The stand-ins %d..%d are in tiles002.art (views_to_art.py), with the game\'s own tiles between them copied in.' % (s2, e2)
    if note2 not in keep:
        keep.insert(0, note2)
note = '// The view tiles %d..%d are in tiles001.art (views_to_art.py, 2026-12-04): the engine loads it after the game\'s art.' % (start, end)
if note not in keep:
    keep.insert(0, note)
open(os.path.join(mister, 'awol_mister.def'), 'w', newline='\n').write('\n'.join(keep).rstrip('\n') + '\n')
print('awol_mister.def rewritten: %d lines' % len(keep))
