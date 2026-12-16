"""Electric Highways on the MiSTer (2026-11-19): the game is an OpenGL (Polymost) EDuke32 game
with 234 PNG textures in duke3d.def; the MiSTer core draws 8-bit ART only. 166 of them have
lower-resolution ART tiles, 68 (dummytilerange 4973..5040, 5242) have none. This packs every
texture PNG into ART tiles (nearest color of the game's PALETTE.DAT for an opaque pixel,
255 for the rest), one ART file per run of consecutive tiles in <set>/mister/art/, and writes
<set>/mister/ehighways_mister.def with the artfile lines (the launcher passes it with -mh).
The ART replaces the lower-resolution tiles too, so the textures look as the PNGs do.
usage: pack_art.py <set folder>   (idempotent; PALETTE.DAT and duke3d.def in the set; runs patch_ehoptions.py after)"""
import os, re, struct, sys, glob
import numpy as np
from PIL import Image

setdir = sys.argv[1]
pal = (np.frombuffer(open(os.path.join(setdir, 'PALETTE.DAT'), 'rb').read()[:768], np.uint8).reshape(256, 3).astype(np.int32) << 2)[:255]
# the tiles' picanm (offsets) from the game's ART, where it has the tile
picanm = {}
for p in sorted(glob.glob(os.path.join(setdir, 'TILES*.ART'))):
    a = open(p, 'rb').read(); hdr = 8 if a[:8] == b'BUILDART' else 0
    v, n, s, e = struct.unpack_from('<iiii', a, hdr); c = e - s + 1
    pa = np.frombuffer(a, '<i4', c, hdr + 16 + 4 * c)
    for i in range(c): picanm[s + i] = int(pa[i])
d = open(os.path.join(setdir, 'duke3d.def'), encoding='latin1').read()
tex = {}
for t, f in re.findall(r'(?m)^\s*texture\s+(\d+)\s*\{\s*pal\s+0\s*\{\s*file\s+"([^"]+)"', d):
    tex[int(t)] = os.path.join(setdir, f.replace('/', os.sep))
tiles = sorted(tex)
print('texture tiles:', len(tiles))
mdir = os.path.join(setdir, 'mister'); adir = os.path.join(mdir, 'art'); os.makedirs(adir, exist_ok=True)
for f in os.listdir(adir):
    if f.endswith('.art'): os.remove(os.path.join(adir, f))

def match(rgb):
    u, inv = np.unique(rgb, axis=0, return_inverse=True)
    idx = np.empty(len(u), np.uint8)
    for i in range(0, len(u), 2048):
        dd = ((u[i:i + 2048, None, :].astype(np.int32) - pal[None, :, :]) ** 2).sum(2)
        idx[i:i + 2048] = dd.argmin(1)
    return idx[inv.ravel()]

runs = []; s0 = p0 = tiles[0]
for t in tiles[1:]:
    if t != p0 + 1: runs.append((s0, p0)); s0 = t
    p0 = t
runs.append((s0, p0))
lines, total = [], 0
for a, b in runs:
    sx, sy, pa, data = [], [], [], []
    for t in range(a, b + 1):
        im = np.asarray(Image.open(tex[t]).convert('RGBA')); h, w = im.shape[:2]
        ix = match(im[:, :, :3].reshape(-1, 3))
        ix[im[:, :, 3].reshape(-1) < 128] = 255         # 3592.png is empty (all zero): an invisible tile, as in OpenGL
        data.append(np.ascontiguousarray(ix.reshape(h, w).T).tobytes())
        sx.append(w); sy.append(h); pa.append(picanm.get(t, 0)); total += w * h
    n = b - a + 1
    with open(os.path.join(adir, '%d.art' % a), 'wb') as f:
        f.write(struct.pack('<iiii', 1, n, a, b))
        f.write(struct.pack('<%dh' % n, *sx)); f.write(struct.pack('<%dh' % n, *sy)); f.write(struct.pack('<%di' % n, *pa))
        for x in data: f.write(x)
    lines.append('artfile { file "mister/art/%d.art" }' % a)
print('%d tiles in %d ART files, %.1f MB' % (len(tiles), len(runs), total / 1e6))
with open(os.path.join(mdir, 'ehighways_mister.def'), 'w', encoding='latin1', newline='\n') as f:
    f.write('// MiSTer: the game\'s PNG textures as 8-bit ART (build-tools/pack_art.py), read straight into the\n'
            '// tile cache; passed to the game with -mh by danik_hybrid_launch.sh. The game\'s duke3d.def is\n'
            '// loaded as it is before this.\n' + '\n'.join(lines) + '\n')
print('wrote', os.path.join(mdir, 'ehighways_mister.def'))
# The def written above replaced the menu-font lines of patch_ehoptions.py (the OPTIONS item's EDuke32 pages would
# be invisible again): run it again (2026-12-16; it is idempotent for the CON files).
_opt = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'patch_ehoptions.py')
if os.path.isfile(_opt):
    import subprocess
    subprocess.run([sys.executable, _opt, setdir], check=True)
