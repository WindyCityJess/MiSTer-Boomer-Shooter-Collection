"""Corridor 8: the menus in Freedoom's look (Jess, 2026-12-15: "Make Corridor 8's menu work like Freedoom's ... I don't
want to change the menu items, I want to follow Freedoom's look"; Freedoom's assets are redistributable, BSD licence,
games/Freedoom/COPYING.txt, copied beside the art as FREEDOOM-COPYING.txt). From freedoom2.wad:
  DBIGFONT (Freedoom's big red menu font, FON2)  -> tiles 132..157 (A-Z) and 158..167 (0-9), empty before, which
                                                     only the menus' big-font text draws (patch_c8menufd.py, spaced
                                                     by their widths as Doom does). LETTERAPIC / NUM0PIC (3961..3996)
                                                     stay the game's own: the status bar and the mission report use
                                                     them in fixed cells (claude-ac, 2026-12-16: the wide red glyphs
                                                     ran into each other there and 0 read as Freedoom's diamond O)
  M_SKULL1 / M_SKULL2 (the blinking pointer)      -> the menu marker's frames (MENUMARKERBEGPIC 3997..4004),
                                                     alternating, so the marker blinks as Doom's does
  M_THERML/M_THERMM/M_THERMR, M_THERMO            -> the slider (SLIDERBARPIC 4024, SLIDERKNOBPIC 4025)
  the title bar (MENUBARPIC 4006)                 -> transparent, same size (the menus keep their layout; the page's
                                                     title is drawn in the big font alone, as Doom's titles)
Colours are matched to Corridor 8's palette. Idempotent (rewrites only these tiles).
usage: make_freedoom_menu.py <set folder> <freedoom2.wad>
WindyCityJess, 2026-12-15, developed with the assistance of AI."""
import os, sys, struct, shutil
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from arttiles import Art

folder, wadpath = sys.argv[1], sys.argv[2]
a = Art(folder, orig15=False)
PAL = [tuple(a.flat[i * 3:i * 3 + 3]) for i in range(256)]

# --- the WAD ----------------------------------------------------------------------------------------------------
w = open(wadpath, 'rb').read()
ident, n, off = struct.unpack_from('<4sii', w, 0)
lumps = {}
for i in range(n):
    pos, size, name = struct.unpack_from('<ii8s', w, off + 16 * i)
    lumps[name.rstrip(b'\0').decode('ascii')] = w[pos:pos + size]
playpal = lumps['PLAYPAL'][:768]
DPAL = [tuple(playpal[i * 3:i * 3 + 3]) for i in range(256)]

def doom_patch(name):   # a Doom picture -> RGBA
    d = lumps[name]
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

def fon2(name):   # ZDoom's FON2 font -> {char: RGBA}
    d = lumps[name]
    assert d[:4] == b'FON2'
    height, first, last, const_w, shading, palsize, flags = struct.unpack_from('<HBBBBBB', d, 4)
    p = 12
    if flags & 1: p += 2
    count = last - first + 1
    if const_w:
        widths = [struct.unpack_from('<H', d, p)[0]] * count; p += 2
    else:
        widths = list(struct.unpack_from('<%dH' % count, d, p)); p += 2 * count
    pal = [tuple(d[p + 3 * i:p + 3 * i + 3]) for i in range(palsize + 1)]; p += 3 * (palsize + 1)
    out = {}
    for ci in range(count):
        wd = widths[ci]
        if wd == 0: continue
        need = wd * height; pix = bytearray()
        while len(pix) < need:   # byte-packed (PackBits)
            c = d[p]; p += 1
            if c < 128:
                pix += d[p:p + c + 1]; p += c + 1
            elif c > 128:
                pix += bytes([d[p]]) * (257 - c); p += 1
        im = Image.new('RGBA', (wd, height), (0, 0, 0, 0)); px = im.load()
        for y in range(height):
            for x in range(wd):
                v = pix[y * wd + x]
                if v: c = pal[v]; px[x, y] = (c[0], c[1], c[2], 255)
        out[chr(first + ci)] = im
    return out

# --- to Corridor 8's tiles ----------------------------------------------------------------------------------------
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

def red(im):   # DBIGFONT is grey; Freedoom's menu items (M_NGAME, M_OPTION...) are its letters in Doom's red ramp
    ramp = [DPAL[i] for i in range(176, 192)]   # PLAYPAL 176 the brightest red .. 191 the darkest
    lum = [sum(c) for c in (im.getpixel((x, y))[:3] for y in range(im.height) for x in range(im.width))]
    hi = max(lum) or 1
    out = im.copy(); px = out.load()
    for y in range(im.height):
        for x in range(im.width):
            r, g, b, al = px[x, y]
            if al:
                k = int((1 - (r + g + b) / hi) * 15 + 0.5)
                c = ramp[min(15, max(0, k))]; px[x, y] = (c[0], c[1], c[2], 255)
    return out

changed = {}
font = {k: red(v) for k, v in fon2('DBIGFONT').items()}
FDLET, FDNUM = 132, 158   # patch_c8menufd.py draws the menus' big font from here
for i, ch in enumerate('ABCDEFGHIJKLMNOPQRSTUVWXYZ'):
    assert a.tiles[FDLET + i][0] * a.tiles[FDLET + i][1] == 0 or FDLET + i in a.tiles, FDLET + i
    changed[FDLET + i] = to_tile(font[ch])
for i, ch in enumerate('0123456789'):
    changed[FDNUM + i] = to_tile(font[ch])
s1, s2 = to_tile(doom_patch('M_SKULL1')), to_tile(doom_patch('M_SKULL2'))
for i in range(8):   # MENUMARKERBEGPIC..ENDPIC: the game steps through them, so they alternate
    changed[3997 + i] = s1 if (i // 2) % 2 == 0 else s2
# the slider: left end, 8 middles, right end as the bar; the knob M_THERMO
L, M, R = doom_patch('M_THERML'), doom_patch('M_THERMM'), doom_patch('M_THERMR')
bar = Image.new('RGBA', (L.width + 8 * M.width + R.width, max(L.height, M.height, R.height)), (0, 0, 0, 0))
bar.paste(L, (0, 0)); [bar.paste(M, (L.width + k * M.width, 0)) for k in range(8)]; bar.paste(R, (L.width + 8 * M.width, 0))
changed[4024] = to_tile(bar)
changed[4025] = to_tile(doom_patch('M_THERMO'))
tw, th, _ = a.tiles[4006]
changed[4006] = (tw, th, b'\xff' * (tw * th))

# --- write the ART files (as make_design_art.py) -----------------------------------------------------------------
byfile = {}
for t in changed: byfile.setdefault(a.files[t], []).append(t)
for f, ts in sorted(byfile.items()):
    p = os.path.join(folder, 'tiles%03d.art' % f)
    with open(p, 'rb') as fh:
        ver, num, start, end = struct.unpack('<iiii', fh.read(16)); cnt = end - start + 1
        xs = list(struct.unpack('<%dh' % cnt, fh.read(2 * cnt))); ys = list(struct.unpack('<%dh' % cnt, fh.read(2 * cnt)))
        pa = bytearray(fh.read(4 * cnt)); data = [fh.read(xs[k] * ys[k]) for k in range(cnt)]
    for t in ts:
        k = t - start; wd, ht, dd = changed[t]
        xs[k], ys[k], data[k] = wd, ht, dd
        pa[4 * k:4 * k + 4] = b'\0\0\0\0'   # no offsets, no animation
    with open(p, 'wb') as fh:
        fh.write(struct.pack('<iiii', ver, num, start, end)); fh.write(struct.pack('<%dh' % cnt, *xs))
        fh.write(struct.pack('<%dh' % cnt, *ys)); fh.write(bytes(pa))
        for dd in data: fh.write(dd)
    print('tiles%03d.art: %d tiles' % (f, len(ts)))
# Freedoom's licence beside its art
shutil.copyfile(os.path.join(os.path.dirname(wadpath), 'COPYING.txt'), os.path.join(folder, 'FREEDOOM-COPYING.txt'))
print('FREEDOOM-COPYING.txt')
