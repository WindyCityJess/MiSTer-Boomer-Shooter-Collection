# artdump.py DATADIR OUTDIR [MINW MINH]: every Build-engine tile (TILES###.ART) at least MINW x MINH, as PNG with the
# game's PALETTE.DAT, named <tile>.png; plus sheet.png of them all, labeled.
import glob, os, struct, sys
from PIL import Image, ImageDraw
src, out = sys.argv[1], sys.argv[2]
minw, minh = (int(sys.argv[3]), int(sys.argv[4])) if len(sys.argv) > 4 else (240, 120)
os.makedirs(out, exist_ok=True)
pf = [f for f in os.listdir(src) if f.lower() == 'palette.dat'][0]
raw = open(os.path.join(src, pf), 'rb').read()[:768]
pal = [min(255, b * 4 + (b >> 4)) for b in raw]
found = []
for art in sorted(glob.glob(os.path.join(src, '*.[Aa][Rr][Tt]'))):
    b = open(art, 'rb').read()
    ver, num, first, last = struct.unpack_from('<4i', b, 0)
    n = last - first + 1
    o = 16
    xs = struct.unpack_from(f'<{n}h', b, o); o += 2 * n
    ys = struct.unpack_from(f'<{n}h', b, o); o += 2 * n
    o += 4 * n
    for i in range(n):
        w, h = xs[i], ys[i]
        if w <= 0 or h <= 0:
            continue
        if w >= minw and h >= minh:
            im = Image.frombytes('P', (h, w), b[o:o + w * h]).transpose(Image.Transpose.TRANSPOSE)
            im.putpalette(pal)
            im.convert('RGB').save(os.path.join(out, f'{first + i}.png'))
            found.append((first + i, w, h))
        o += w * h
print(len(found), 'tiles:', ' '.join(f'{t}:{w}x{h}' for t, w, h in found))
if found:
    W, H, C = 220, 150, 5
    R = (len(found) + C - 1) // C
    s = Image.new('RGB', (W * C, (H + 14) * R), 'white'); d = ImageDraw.Draw(s)
    for k, (t, w, h) in enumerate(found):
        im = Image.open(os.path.join(out, f'{t}.png')); im.thumbnail((W - 4, H))
        x, y = (k % C) * W, (k // C) * (H + 14)
        s.paste(im, (x, y + 14)); d.text((x + 2, y + 1), f'{t} {w}x{h}', fill='black')
    s.save(os.path.join(out, 'sheet.png'))
