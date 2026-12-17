"""Corridor 8: the text fonts from a Doom font WAD (WindyCityJess, 2026-12-16: "Replace the font in Corridor 8 with
this wad"). The WAD holds Doom's message font lumps, STCFN048..057 (0-9) and STCFN065..090 (A-Z), as Doom patches;
their colours are the palette given (a WAD with PLAYPAL, or a 768-byte file).

  the menus' big font       tiles 132..157 (A-Z) and 158..167 (0-9)   (make_freedoom_menu.py put Freedoom's there;
                            patch_c8menufd.py spaces them by their widths)
  the fixed-cell font       tiles 3961..3970 (0-9) and 3971..3996 (A-Z): the status panel's lines (drawn at half
                            size), the mission report and the small menu text (at three quarters), cells of 12 x 15

With a second, small font WAD (glyphs about 8 high) the status bar is done too (WindyCityJess, 2026-12-16: "Replace
the status bar numbers and labels too"):
  the fixed-cell font       from the small font at twice its size, so that the half-size lines of the status panel
                            (KILLS, SCORE, SHIELD, the power-up timers) are its own pixels
  the big numbers           tiles 4007..4016 (0-9) from the first WAD's digits, centered in their 14 x 16 cells,
                            and 4017 (%) from the small font
  the labels                AMMO, HEALTH, ARMOR and ENEMIES, which are part of the status bar's picture (tile
                            3830, make_design_art.py): that strip is drawn again with the small font

Each glyph keeps its own pixels (no scaling) and is centered in the height of the tiles it replaces, and for the
fixed cells in their width too. Colours are matched to Corridor 8's palette. The marker, slider and title bar of
the menus are not touched. Idempotent. Before the first change each ART file is copied to <file>.prefont.

The font WAD itself is whatever the user has: a font taken from another game is that game's data, so neither the
WAD nor the ART files made from it belong in a public repository.

usage: make_wad_font.py <set folder> <font.wad> <palette: a WAD with PLAYPAL, or a 768-byte file> [<small font.wad>]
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
small = wad_lumps(sys.argv[4]) if len(sys.argv) > 4 else None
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

if small:
    def sg(ch):
        return doom_patch(small['STCFN%03d' % ord(ch)])
    for i, ch in enumerate('ABCDEFGHIJKLMNOPQRSTUVWXYZ'):
        g = sg(ch); changed[3971 + i] = to_tile(placed(g.resize((g.width * 2, g.height * 2), Image.NEAREST), CELL_W, 16))   # a narrow glyph (I) in the middle of its cell: the lines advance by a fixed cell
    for i, ch in enumerate('0123456789'):
        g = sg(ch); changed[3961 + i] = to_tile(placed(g.resize((g.width * 2, g.height * 2), Image.NEAREST), CELL_W, 16))
        changed[4007 + i] = to_tile(placed(glyph[ch], 14, 16))
    # the percent sign: Alien Resurrection's small font has its glyph at the code of '$'
    pct = 'STCFN037' if 'STCFN037' in small else 'STCFN036' if 'STCFN036' in small else None
    if pct:
        changed[4017] = to_tile(placed(doom_patch(small[pct]), 14, 16))
    # the status bar's labels: the strip under the number cells, as make_design_art.py shades it, and the text
    bar = a.image(3830).convert('RGBA')
    for y in range(21, 31):
        g = 52 + int(26 * (1 - abs(y - 14) / 16))
        for x in range(1, 202):
            if x not in (48, 49, 98, 99, 148, 149, 198, 199):
                bar.putpixel((x, y), (g, g + 2, g + 6, 255))
    for txt, cx in (('AMMO', 23), ('HEALTH', 73), ('ARMOR', 123), ('ENEMIES', 173)):
        gs = [sg(c) for c in txt]
        width = sum(g.width - 1 for g in gs) + 1          # the glyphs' outlines share a column
        x = cx - width // 2
        for g in gs:
            bar.alpha_composite(g, (x, 22)); x += g.width - 1
    changed[3830] = to_tile(bar)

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
