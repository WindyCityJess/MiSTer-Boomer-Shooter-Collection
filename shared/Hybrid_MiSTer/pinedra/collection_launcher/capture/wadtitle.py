# wadtitle.py WAD OUT.png [PALETTE.WAD] : the WAD's title picture (TITLEPIC, or the lump named in arg 4) as a PNG
# in its own size; lists the WAD's graphic-looking lumps when there is none. The palette is the WAD's PLAYPAL, or
# the one of PALETTE.WAD.
import struct, sys
from PIL import Image


def lumps(path):
    d = open(path, 'rb').read()
    n, off = struct.unpack_from('<ii', d, 4)
    out = {}
    for i in range(n):
        p, s, name = struct.unpack_from('<ii8s', d, off + 16 * i)
        out.setdefault(name.rstrip(b'\0').decode('ascii', 'replace').upper(), d[p:p + s])
    return out


w = lumps(sys.argv[1])
want = sys.argv[4].upper() if len(sys.argv) > 4 else 'TITLEPIC'
pal = w.get('PLAYPAL') or (lumps(sys.argv[3]).get('PLAYPAL') if len(sys.argv) > 3 else None)
if want not in w:
    print('no', want, '; lumps:', ' '.join(k for k in w if len(w[k]) > 20000))
    sys.exit(1)
if not pal:
    sys.exit('no PLAYPAL: give a palette WAD')
d = w[want]
if d[:8] == b'\x89PNG\r\n\x1a\n':
    open(sys.argv[2], 'wb').write(d)
    print('PNG lump', Image.open(sys.argv[2]).size)
    sys.exit(0)
W, H, _, _ = struct.unpack_from('<hhhh', d, 0)
im = Image.new('RGB', (W, H))
px = im.load()
for x in range(W):
    p = struct.unpack_from('<i', d, 8 + 4 * x)[0]
    while d[p] != 0xFF:
        top, n = d[p], d[p + 1]
        for i in range(n):
            c = d[p + 3 + i]
            if top + i < H:
                px[x, top + i] = (pal[3 * c], pal[3 * c + 1], pal[3 * c + 2])
        p += n + 4
im.save(sys.argv[2])
print(want, im.size, 'palette from', 'the WAD' if 'PLAYPAL' in w else sys.argv[3])
