"""Corridor 8: the text fonts from a Doom font WAD (WindyCityJess, 2026-12-16: "Replace the font in Corridor 8 with
this wad"). The WAD holds Doom's message font lumps, STCFN048..057 (0-9) and STCFN065..090 (A-Z), as Doom patches;
their colours are the palette given (a WAD with PLAYPAL, or a 768-byte file).

  the menus' big font       tiles 132..157 (A-Z) and 158..167 (0-9)   (make_freedoom_menu.py put Freedoom's there;
                            patch_c8menufd.py spaces them by their widths)
  the fixed-cell font       tiles 3961..3970 (0-9) and 3971..3996 (A-Z): the status bar and the mission report,
                            cells of 12 x 15

Each glyph keeps its own pixels (no scaling) and is centered in the height of the tiles it replaces, and for the
fixed cells in their width too. Colours are matched to Corridor 8's palette. The marker, slider and title bar of
the menus are not touched. Idempotent. Before the first change each ART file is copied to <file>.prefont.

The font WAD itself is whatever the user has: a font taken from another game is that game's data, so neither the
WAD nor the ART files made from it belong in a public repository.

usage: make_wad_font.py <set folder> <font.wad> <palette: a WAD with PLAYPAL, or a 768-byte file>
WindyCityJess, 2026-12-16, developed with the assistance of AI."""
import os, shutil, struct, sys
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from arttiles import Art

folder, wadpath, palpath = sys.argv[1], sys.argv[2], sys.argv[3]


def wad_lumps(path):
    w = open(path, 'rb').read()
    ident, n, off = struct.unpack_from('<4sii', w, 0)
    out = {}
    for i in range(n):
        pos, size, name = struct.unpack_from('<ii8s', w, off + 16 * i)
        out[name.rstrip(bytes(1)).decode('ascii')] = w[pos:pos + size]
    return out


pal = open(palpath, 'rb').read()
if pal[:4] in (b'IWAD', b'PWAD'):
    pal = wad_lumps(palpath)['PLAYPAL']
DPAL = [tuple(pal[i * 3:i * 3 + 3]) for i in range(256)]
lumps = wad_lumps(wadpath)
a = Art(folder, orig15=False)
PAL = [tuple(a.flat[i * 3:i * 3 + 3]) for i in range(256)]


def doom_patch(d):   # a Doom picture -> RGBA
    wd, ht, lo, to = struct.unpack_from('<hhhh', d, 0)
    im = Image.new('RGBA', (wd, ht), (0, 0, 0, 0)); px = im.load()
    for x in range(wd):
        p = struct.unpack_from('<i', d, 8 + 4 * x)[0]
        while d[p] != 0xFF:
            top, cnt = d[p], d[p + 1]
            for k in range(cnt):
                c = DPAL[d[p + 3 + k]]; px[x, top + k] = (c[0], c[1], c[2], 255)
            p += cnt + 4
    return im


cache = {}
def nearest(c):
    if c not in cache:
        best, bi = 1 << 30, 0
        for i, q in enumerate(PAL[:255]):
            dd = (q[0] - c[0]) ** 2 + (q[1] - c[1]) ** 2 + (q[2] - c[2]) ** 2
            if dd < best: best, bi = dd, i
        cache[c] = bi
    return cache[c]


def to_tile(im):   # RGBA -> (w, h, column-major indices), transparent 255
    wd, ht = im.size; px = im.load(); col = bytearray(wd * ht)
    for x in range(wd):
        for y in range(ht):
            r, g, b, al = px[x, y]
            col[x * ht + y] = 255 if al < 128 else nearest((r, g, b))
    return (wd, ht, bytes(col))


def placed(im, wd, ht):   # the glyph centered in a cell of wd x ht (its own width when wd is 0)
    wd = wd or im.width
    cell = Image.new('RGBA', (max(wd, im.width), max(ht, im.height)), (0, 0, 0, 0))
    cell.paste(im, ((cell.width - im.width) // 2, (cell.height - im.height) // 2))
    return cell


glyph = {}
for ch in 'ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789':
    name = 'STCFN%03d' % ord(ch)
    if name not in lumps:
        sys.exit('%s has no %s' % (wadpath, name))
    glyph[ch] = doom_patch(lumps[name])
MENU_H = 15                       # the height of the tiles the menus' big font had (Freedoom's)
CELL_W, CELL_H = 12, 15           # the status bar's and the report's cells
changed = {}
for i, ch in enumerate('ABCDEFGHIJKLMNOPQRSTUVWXYZ'):
    changed[132 + i] = to_tile(placed(glyph[ch], 0, MENU_H))
    changed[3971 + i] = to_tile(placed(glyph[ch], CELL_W, CELL_H))
for i, ch in enumerate('0123456789'):
    changed[158 + i] = to_tile(placed(glyph[ch], 0, MENU_H))
    changed[3961 + i] = to_tile(placed(glyph[ch], CELL_W, CELL_H))

byfile = {}
for t in changed: byfile.setdefault(a.files[t], []).append(t)
for f, ts in sorted(byfile.items()):
    p = os.path.join(folder, 'tiles%03d.art' % f)
    if not os.path.exists(p + '.prefont'):
        shutil.copy2(p, p + '.prefont')
    with open(p, 'rb') as fh:
        ver, num, start, end = struct.unpack('<iiii', fh.read(16)); cnt = end - start + 1
        xs = list(struct.unpack('<%dh' % cnt, fh.read(2 * cnt))); ys = list(struct.unpack('<%dh' % cnt, fh.read(2 * cnt)))
        pa = bytearray(fh.read(4 * cnt)); data = [fh.read(xs[k] * ys[k]) for k in range(cnt)]
    for t in ts:
        k = t - start; wd, ht, dd = changed[t]
        xs[k], ys[k], data[k] = wd, ht, dd
        pa[4 * k:4 * k + 4] = bytes(4)   # no offsets, no animation
    with open(p, 'wb') as fh:
        fh.write(struct.pack('<iiii', ver, num, start, end)); fh.write(struct.pack('<%dh' % cnt, *xs))
        fh.write(struct.pack('<%dh' % cnt, *ys)); fh.write(bytes(pa))
        for dd in data: fh.write(dd)
    print('tiles%03d.art: %d tiles' % (f, len(ts)))
