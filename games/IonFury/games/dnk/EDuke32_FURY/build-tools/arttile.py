"""Build-engine ART tiles out of a GRP (or loose files) as PNGs with the
game's palette, index 255 transparent.
usage: arttile.py <grp-or-dir> list <from> <to>
       arttile.py <grp-or-dir> dump <tile> <out.png>"""
import sys, os, struct
from PIL import Image

src = sys.argv[1]

def read_file(name):
    if os.path.isdir(src):
        for f in os.listdir(src):
            if f.lower() == name.lower():
                return open(os.path.join(src, f), 'rb').read()
        return None
    d = open(src, 'rb').read()
    n = struct.unpack('<I', d[12:16])[0]
    off = 16 + 16 * n
    for i in range(n):
        nm, sz = struct.unpack('<12sI', d[16 + 16 * i:32 + 16 * i])
        if nm.rstrip(b'\0').decode('latin1').lower() == name.lower():
            return d[off:off + sz]
        off += sz
    return None

pal = read_file('PALETTE.DAT')
palette = [min(255, (pal[i] << 2) | (pal[i] >> 4)) for i in range(768)]

def art(tile):
    for k in range(32):
        a = read_file('TILES%03d.ART' % k)
        if not a:
            continue
        ver, num, start, end = struct.unpack('<iiii', a[:16])
        if start <= tile <= end:
            n = end - start + 1
            sx = struct.unpack('<%dh' % n, a[16:16 + 2 * n])
            sy = struct.unpack('<%dh' % n, a[16 + 2 * n:16 + 4 * n])
            off = 16 + 8 * n
            for i in range(n):
                if start + i == tile:
                    return sx[i], sy[i], a[off:off + sx[i] * sy[i]], k
                off += sx[i] * sy[i]
    return None

cmd = sys.argv[2]
if cmd == 'list':
    for t in range(int(sys.argv[3]), int(sys.argv[4]) + 1):
        r = art(t)
        if r and r[0] and r[1]:
            print(t, '%dx%d' % (r[0], r[1]), 'TILES%03d' % r[3])
else:
    t = int(sys.argv[3]); r = art(t)
    w, h, px, _ = r
    img = Image.new('RGBA', (w, h))
    p = img.load()
    for x in range(w):
        for y in range(h):
            c = px[x * h + y]
            p[x, y] = (0, 0, 0, 0) if c == 255 else (palette[c * 3], palette[c * 3 + 1], palette[c * 3 + 2], 255)
    img.save(sys.argv[4]); print('saved', sys.argv[4], w, h)
