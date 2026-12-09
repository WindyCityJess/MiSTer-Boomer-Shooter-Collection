"""The start logos (440x200 PNGs, shared/Hybrid_MiSTer/docs/game_logo.md) of the games whose logo is our own
typesetting: the title in a freely licensed display font (tools/logos/fonts/, SIL Open Font License 1.1, each
font's OFL.txt next to it; ATTRIBUTION.md) with a color treatment, an outline, a bevel and a drop shadow, on
transparency. Original work: no game data. WindyCityJess, written with AI assistance, 2026-12-08.

usage: make_typeset_logos.py [--out <dir>] [<id> ...]
  without --out each PNG goes to its game's package/logos/<id>.png in this repository; all logos without ids.
Then shared/Hybrid_MiSTer/tools/make_logo.py turns each into the set's logos/<id>.mhl."""
import os
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
FONTS = os.path.join(HERE, 'fonts')
W, H = 440, 200
SS = 2  # drawn at twice the size, then scaled down: smoother edges and bevels


def font(name, size, weight=None):
    f = ImageFont.truetype(os.path.join(FONTS, name), size * SS)
    if weight is not None:
        try:
            f.set_variation_by_axes([weight])
        except (OSError, ValueError):
            pass
    return f


def text_mask(text, f, tracking=0):
    """the text's coverage (L), cropped to its ink; tracking: extra pixels between letters"""
    probe = ImageDraw.Draw(Image.new('L', (1, 1)))
    widths = [probe.textlength(c, font=f) for c in text]
    total = int(sum(widths) + tracking * SS * (len(text) - 1)) + 40 * SS
    asc, desc = f.getmetrics()
    m = Image.new('L', (total, asc + desc + 40 * SS), 0)
    d = ImageDraw.Draw(m)
    x = 20 * SS
    if tracking == 0:
        d.text((x, 20 * SS), text, font=f, fill=255)
    else:
        for c, w in zip(text, widths):
            d.text((x, 20 * SS), c, font=f, fill=255)
            x += w + tracking * SS
    return m.crop(m.getbbox())


def skew(mask, k):
    """slanted to the right by k (pixels across per pixel down), as an italic"""
    if k == 0:
        return mask
    extra = int(abs(k) * mask.height) + 2
    wide = Image.new('L', (mask.width + extra, mask.height), 0)
    wide.paste(mask, (extra if k > 0 else 0, 0))
    out = wide.transform(wide.size, Image.AFFINE, (1, k, 0, 0, 1, 0), Image.BICUBIC)
    return out.crop(out.getbbox())


def gradient(size, stops):
    """a vertical gradient through stops [(pos 0..1, (r, g, b))]"""
    w, h = size
    col = Image.new('RGB', (1, h))
    for y in range(h):
        t = y / max(1, h - 1)
        for (p0, c0), (p1, c1) in zip(stops, stops[1:]):
            if p0 <= t <= p1:
                u = 0 if p1 == p0 else (t - p0) / (p1 - p0)
                col.putpixel((0, y), tuple(round(a + (b - a) * u) for a, b in zip(c0, c1)))
                break
    return col.resize((w, h))


def dilate(mask, r):
    for _ in range(r // 3):
        mask = mask.filter(ImageFilter.MaxFilter(7))
    if r % 3:
        mask = mask.filter(ImageFilter.MaxFilter(2 * (r % 3) + 1))
    return mask


def shift(mask, dx, dy):
    out = Image.new('L', mask.size, 0)
    out.paste(mask, (dx, dy))
    return out


def style(mask, fill, outline=None, outline2=None, bevel=3, shadow=(5, 6, 170), glow=None, texture=0):
    """the styled word (RGBA) from its mask; outline/outline2: (color, width) inner and outer rims"""
    pad = 24 * SS
    m = Image.new('L', (mask.width + 2 * pad, mask.height + 2 * pad), 0)
    m.paste(mask, (pad, pad))
    layers = []
    rims = [r for r in (outline, outline2) if r]
    widths = []
    acc = 0
    for color, w in rims:
        acc += w * SS
        widths.append((color, acc))
    outer = dilate(m, widths[-1][1]) if widths else m
    out = Image.new('RGBA', m.size, (0, 0, 0, 0))
    if glow:
        color, r = glow
        g = outer.filter(ImageFilter.GaussianBlur(r * SS))
        layer = Image.new('RGBA', m.size, color + (0,))
        layer.putalpha(g)
        out = Image.alpha_composite(out, layer)
    if shadow:
        dx, dy, a = shadow
        s = shift(outer, dx * SS, dy * SS).filter(ImageFilter.GaussianBlur(2 * SS))
        layer = Image.new('RGBA', m.size, (16, 4, 24, 0))
        layer.putalpha(s.point(lambda v: v * a // 255))
        out = Image.alpha_composite(out, layer)
    for color, w in reversed(widths):
        layer = Image.new('RGBA', m.size, color + (0,))
        layer.putalpha(dilate(m, w))
        out = Image.alpha_composite(out, layer)
    bbox = m.getbbox()
    face = Image.new('RGB', m.size, (0, 0, 0))
    face.paste(gradient((bbox[2] - bbox[0], bbox[3] - bbox[1]), fill), bbox[:2])
    if texture:
        # a fine grain, as of cast metal or stone: the same every run
        import random
        rnd = random.Random(7)
        noise = Image.new('L', m.size)
        noise.putdata([128 + rnd.randint(-texture, texture) for _ in range(m.width * m.height)])
        noise = noise.filter(ImageFilter.GaussianBlur(SS * 0.8))
        face = ImageChops.overlay(face, Image.merge('RGB', (noise, noise, noise)))
    if bevel:
        b = bevel * SS
        lit = ImageChops.subtract(m, shift(m, b, b)).filter(ImageFilter.GaussianBlur(SS))
        dark = ImageChops.subtract(m, shift(m, -b, -b)).filter(ImageFilter.GaussianBlur(SS))
        face = Image.composite(Image.new('RGB', m.size, (255, 255, 240)), face, lit.point(lambda v: v * 150 // 255))
        face = Image.composite(Image.new('RGB', m.size, (0, 0, 0)), face, dark.point(lambda v: v * 140 // 255))
    layer = face.convert('RGBA')
    layer.putalpha(m)
    out = Image.alpha_composite(out, layer)
    return out.crop(out.getbbox())


def fit(img, maxw, maxh):
    r = min(maxw / img.width, maxh / img.height)
    return img.resize((max(1, round(img.width * r)), max(1, round(img.height * r))), Image.LANCZOS)


def compose(rows, gap=4, bottom=196):
    """rows [(styled word at SS, max width, max height)] stacked and centered, the last row's bottom at `bottom`"""
    imgs = [fit(img, mw, mh) for img, mw, mh in rows]
    total = sum(i.height for i in imgs) + gap * (len(imgs) - 1)
    canvas = Image.new('RGBA', (W, H), (0, 0, 0, 0))
    y = max(0, bottom - total)
    for i in imgs:
        canvas.alpha_composite(i, ((W - i.width) // 2, y))
        y += i.height + gap
    return canvas


# colors
GOLD = [(0, (255, 244, 186)), (0.45, (240, 186, 72)), (0.55, (196, 128, 36)), (1, (110, 60, 16))]
STONE_GOLD = [(0, (255, 236, 160)), (0.5, (214, 152, 58)), (1, (96, 54, 18))]
BONE = [(0, (255, 250, 232)), (1, (196, 176, 136))]
CHROME = [(0, (255, 255, 255)), (0.42, (196, 208, 224)), (0.5, (70, 84, 104)), (0.62, (150, 166, 186)),
          (1, (236, 242, 250))]
STEEL = [(0, (240, 240, 244)), (0.5, (150, 156, 168)), (1, (210, 214, 222))]
FIRE = [(0, (255, 238, 120)), (0.45, (255, 140, 20)), (1, (170, 12, 6))]
BLOOD = [(0, (255, 110, 96)), (0.5, (200, 16, 16)), (1, (96, 0, 4))]
RED = [(0, (255, 96, 80)), (0.5, (220, 20, 20)), (1, (120, 0, 0))]
SAND = [(0, (255, 240, 196)), (0.5, (230, 170, 80)), (1, (140, 80, 24))]
SUNSET = [(0, (255, 248, 140)), (0.4, (255, 176, 40)), (0.75, (255, 72, 64)), (1, (210, 20, 110))]
YELLOW = [(0, (255, 252, 170)), (0.5, (255, 214, 0)), (1, (232, 120, 0))]
DUKE = [(0, (255, 226, 120)), (0.5, (240, 150, 20)), (1, (160, 70, 0))]

DARK = (24, 12, 6)
NAVY = (14, 14, 52)


def turok():
    a = style(text_mask('TUROK', font('cinzeldecorative_CinzelDecorative-Black.ttf', 150), 4), STONE_GOLD,
              outline=((58, 30, 8), 3), outline2=((14, 8, 4), 3), bevel=4, texture=26)
    b = style(text_mask('DINOSAUR HUNTER', font('cinzel_Cinzel[wght].ttf', 60, 900), 6), BONE,
              outline=((40, 22, 8), 3), bevel=2, shadow=(3, 4, 170))
    return compose([(a, 430, 128), (b, 380, 44)], gap=2)


def rott():
    a = style(text_mask('RISE OF THE', font('russoone_RussoOne-Regular.ttf', 70), 10), STEEL,
              outline=(DARK, 3), bevel=2, shadow=(3, 4, 170))
    b = style(text_mask('TRIAD', font('blackopsone_BlackOpsOne-Regular.ttf', 170), 6), FIRE,
              outline=((60, 0, 0), 2), outline2=((10, 2, 2), 3), bevel=4, texture=14)
    return compose([(a, 300, 40), (b, 430, 138)], gap=2)


def terminator(sub):
    a = style(text_mask('TERMINATOR', font('orbitron_Orbitron[wght].ttf', 120, 900), 2), CHROME,
              outline=((16, 20, 30), 3), bevel=3, glow=((255, 30, 20), 6), texture=8)
    b = style(text_mask(sub, font('orbitron_Orbitron[wght].ttf', 90, 800), 14), RED,
              outline=((20, 0, 0), 3), bevel=2, shadow=(3, 4, 180))
    return compose([(a, 430, 92), (b, 360, 58)], gap=10)


def dune2():
    a = style(text_mask('DUNE II', font('cinzel_Cinzel[wght].ttf', 170, 900), 14), SAND,
              outline=((70, 36, 8), 3), outline2=((18, 8, 2), 2), bevel=4, texture=20)
    b = style(text_mask('THE BUILDING OF A DYNASTY', font('cinzel_Cinzel[wght].ttf', 56, 800), 4), BONE,
              outline=((50, 26, 6), 3), bevel=1, shadow=(3, 4, 170))
    return compose([(a, 420, 126), (b, 420, 34)], gap=6)


def outrun():
    a = skew(text_mask('OUT RUN', font('racingsansone_RacingSansOne-Regular.ttf', 190), 4), 0.12)
    a = style(a, SUNSET, outline=((255, 255, 255), 3), outline2=(NAVY, 4), bevel=3)
    # speed lines under it
    lines = Image.new('RGBA', (a.width, 34 * SS), (0, 0, 0, 0))
    d = ImageDraw.Draw(lines)
    for i, c in enumerate(((255, 210, 40), (255, 120, 40), (240, 40, 110))):
        y, t, x0 = 11 * SS * i, 8 * SS, (30 + i * 50) * SS
        x1 = lines.width - (10 + i * 40) * SS
        d.polygon([(x0 + t, y), (x1, y), (x1 - t, y + t), (x0, y + t)], fill=c + (255,))
    return compose([(a, 430, 150), (lines, 400, 30)], gap=4)


def fate():
    a = style(text_mask('FATE', font('metalmania_MetalMania-Regular.ttf', 220), 12), BLOOD,
              outline=((30, 0, 0), 3), outline2=((6, 0, 0), 2), bevel=4, texture=18, glow=((255, 60, 0), 5))
    return compose([(a, 420, 176)])


def shaolin():
    # the English release's title (fgsfds's translation): Rock'n Shaolin, Legend of the Seven Paladins 3D
    a = style(text_mask("ROCK'N", font('bangers_Bangers-Regular.ttf', 130), 8), YELLOW,
              outline=((120, 20, 0), 3), outline2=((10, 4, 0), 3), bevel=3)
    b = style(text_mask('SHAOLIN', font('bangers_Bangers-Regular.ttf', 170), 10), RED,
              outline=((255, 230, 120), 3), outline2=((10, 4, 0), 3), bevel=3)
    c = style(text_mask('LEGEND OF THE SEVEN PALADINS', font('bangers_Bangers-Regular.ttf', 60), 6), YELLOW,
              outline=((10, 4, 0), 3), bevel=1, shadow=(3, 4, 170))
    return compose([(a, 260, 56), (b, 400, 96), (c, 400, 30)], gap=0)


def dukeplus():
    a = style(text_mask('DUKE', font('bungee_Bungee-Regular.ttf', 160), 2), DUKE,
              outline=((60, 24, 0), 3), outline2=((12, 6, 0), 3), bevel=4, texture=22)
    b = style(text_mask('PLUS', font('bungee_Bungee-Regular.ttf', 110), 10), RED,
              outline=((255, 236, 170), 2), outline2=((12, 6, 0), 3), bevel=3)
    return compose([(a, 400, 112), (b, 300, 70)], gap=2)


# id: (draw, the game's folder in games/ whose package/logos/ it goes to)
LOGOS = {
    'TurokDinosaurHunter': (turok, 'Turok'),
    'ROTT': (rott, 'RiseoftheTriad'),
    'SKYNET': (lambda: terminator('SKYNET'), 'Terminator'),
    'FSHOCK': (lambda: terminator('FUTURE SHOCK'), 'Terminator'),
    'DUNE2': (dune2, 'Dune2'),
    'OUTRUN': (outrun, 'OutRun'),
    'FATE': (fate, 'Fate'),
    'SHAOLIN': (shaolin, 'RocknRollShaolin'),
    'DUKEPLUS': (dukeplus, 'DukePlus'),
}


def main(args):
    out = None
    if args[:1] == ['--out']:
        out, args = args[1], args[2:]
    for id_ in args or list(LOGOS):
        draw, game = LOGOS[id_]
        img = draw()
        assert img.size == (W, H)
        d = out or os.path.join(ROOT, 'games', game, 'package', 'logos')
        os.makedirs(d, exist_ok=True)
        p = os.path.join(d, id_ + '.png')
        img.save(p)
        print(p)


if __name__ == '__main__':
    main(sys.argv[1:])
