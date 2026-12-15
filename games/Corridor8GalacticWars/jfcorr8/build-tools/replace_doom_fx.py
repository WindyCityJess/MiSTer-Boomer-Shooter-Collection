"""Corridor 8: the last DOOM pictures in tiles015 replaced by the prototype's own
art (the tiles collected in "Misc Corridor 8 Tiles": SMOKE1 1531-1539 and the
MBLAST missile blasts 1540-1545 of tiles006). usage: replace_doom_fx.py <set folder>
Runs after replace_doom.py; it rewrites only the tiles below, from fixed sources,
so running it again gives the same result. WindyCityJess, 2026-12-14, developed
with the assistance of AI.
- BULLETPUFF 3932-3935 (DOOM's bullet puff): the game's sparks 1531, 1532 and two
  smoke puffs at half size
- ENERGYPROJPIC 3936 (DOOM's plasma ball): the round missile blast 1545 at 40%
- EXPLOSION 3937-3941 (DOOM's imp fireball and its burst): blast 1540, clouds
  1541 and 1543, then smoke 1536 and 1537 fading out
- WARP 3951-3960 (DOOM's green teleport fog): the game's sparks and smoke 1531-1539
  turned blue-white
- BIGNUM 4007-4017 (DOOM's red status bar digits and %): new 14x16 digits in the
  status bar's steel colors
- corr8.ini: weapon 7's name BFG9000 -> Plasma Cannon; weapons 8-10 showed the
  blanked DOOM rocket launcher (GUN2HOLDPIC) and now hold the G laser gun"""
import os, sys, struct, re
from PIL import Image, ImageDraw, ImageFont
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from arttiles import Art
c = sys.argv[1]
a = Art(c, orig15=False)
pal = Image.new('P', (1, 1)); pal.putpalette(a.flat[:765] + [0, 0, 0])
picanm = {}
for f in set(a.files.values()):
    with open(os.path.join(c, 'tiles%03d.art' % f), 'rb') as fh:
        ver, num, start, end = struct.unpack('<iiii', fh.read(16)); cnt = end - start + 1
        fh.read(4 * cnt); d = fh.read(4 * cnt)
        for t in range(cnt): picanm[start + t] = d[4 * t:4 * t + 4]
changed = {}

def offsets_only(an, scale=1.0):
    # keep the source's x/y offsets (bytes 1, 2), never its animation (bytes 0, 3)
    x, y = struct.unpack('bb', an[1:3])
    return bytes([0]) + struct.pack('bb', int(round(x * scale)), int(round(y * scale))) + bytes([0])

def to_tile(img):   # RGBA -> (w, h, column-major indices), transparent -> 255
    w, h = img.size
    q = img.convert('RGB').quantize(palette=pal, dither=Image.Dither.NONE).tobytes()
    al = img.getchannel('A').tobytes()
    col = bytearray(w * h)
    for y in range(h):
        for x in range(w):
            v = q[y * w + x]
            col[x * h + y] = 255 if al[y * w + x] < 128 else (254 if v == 255 else v)
    return (w, h, bytes(col))

def rgba(n):
    w, h, d = a.tiles[n]
    im = Image.frombytes('P', (h, w), d).transpose(Image.Transpose.TRANSPOSE)
    im.putpalette(a.flat)
    rgb = im.convert('RGB'); px = im.load()
    al = Image.new('L', im.size, 255); ap = al.load()
    for y in range(im.height):
        for x in range(im.width):
            if px[x, y] == 255: ap[x, y] = 0
    rgb.putalpha(al); return rgb

def copy(dst, src):
    changed[dst] = (a.tiles[src], offsets_only(picanm[src]))

def scaled(dst, src, s, recolor=None):
    im = rgba(src)
    if s != 1.0:
        im = im.resize((max(1, round(im.width * s)), max(1, round(im.height * s))), Image.Resampling.BOX)
    if recolor:
        px = im.load()
        for y in range(im.height):
            for x in range(im.width):
                r, g, b, al = px[x, y]; px[x, y] = recolor(r, g, b) + (al,)
    changed[dst] = (to_tile(im), offsets_only(picanm[src], s))

# bullet puffs
copy(3932, 1531); copy(3933, 1532); scaled(3934, 1533, 0.5); scaled(3935, 1535, 0.5)
# energy projectile
scaled(3936, 1545, 0.4)
# explosion
for dst, src in zip(range(3937, 3942), (1540, 1541, 1543, 1536, 1537)): copy(dst, src)
# teleport: sparks and smoke, blue-white
def blue(r, g, b):
    l = (r * 30 + g * 59 + b * 11) // 100
    return (min(255, l * 6 // 10), min(255, l * 85 // 100 + 10), min(255, l + 40))
for dst, src in zip(range(3951, 3961), (1531, 1532, 1533, 1534, 1535, 1536, 1537, 1537, 1538, 1539)):
    scaled(dst, src, 1.0, blue)
# status bar digits 0-9 and %
try: font = ImageFont.truetype('C:/Windows/Fonts/consolab.ttf', 17)
except Exception: font = ImageFont.load_default()
for i, ch in enumerate('0123456789%'):
    im = Image.new('RGBA', (14, 16), (0, 0, 0, 0)); dr = ImageDraw.Draw(im)
    bb = dr.textbbox((0, 0), ch, font=font); w = bb[2] - bb[0]; h = bb[3] - bb[1]
    ox = (14 - w) // 2 - bb[0]; oy = (16 - h) // 2 - bb[1]
    dr.text((ox + 1, oy + 1), ch, font=font, fill=(20, 22, 28, 255))      # shadow
    dr.text((ox, oy), ch, font=font, fill=(210, 216, 232, 255))
    changed[4007 + i] = (to_tile(im), b'\0\0\0\0')

# write tiles015 (all targets live there)
p = os.path.join(c, 'tiles015.art')
with open(p, 'rb') as fh:
    ver, num, start, end = struct.unpack('<iiii', fh.read(16)); cnt = end - start + 1
    xs = list(struct.unpack('<%dh' % cnt, fh.read(2 * cnt))); ys = list(struct.unpack('<%dh' % cnt, fh.read(2 * cnt)))
    pa = bytearray(fh.read(4 * cnt)); data = [fh.read(xs[t] * ys[t]) for t in range(cnt)]
for t, ((w, h, d), an) in changed.items():
    i = t - start; xs[i], ys[i], data[i] = w, h, d; pa[4 * i:4 * i + 4] = an
with open(p, 'wb') as fh:
    fh.write(struct.pack('<iiii', ver, num, start, end)); fh.write(struct.pack('<%dh' % cnt, *xs))
    fh.write(struct.pack('<%dh' % cnt, *ys)); fh.write(bytes(pa))
    for d in data: fh.write(d)
print('tiles015.art: %d tiles replaced' % len(changed))

# corr8.ini
p = os.path.join(c, 'corr8.ini'); s = open(p, encoding='latin1', newline='').read()
def section(name, repl):
    global s
    m = re.search(r'(?s)(\[' + name + r'\].*?)(?=\n\[|\Z)', s); body = m.group(1); new = body
    for k, v in repl.items(): new = re.sub(r'(?m)^(' + k + r'[ \t]*=[ \t]*)[^\r\n]*', lambda mm: mm.group(1) + v, new)
    s = s.replace(body, new)
section('WEAPON7', {'WEAPNAME': 'Plasma Cannon'})
for w in ('WEAPON8', 'WEAPON9', 'WEAPON10'):
    section(w, {'HOLDPIC1': 'GHOLDPIC', 'FIREPIC1': 'GFIREAPIC', 'FIREPIC2': 'GFIREBPIC'})
open(p, 'w', encoding='latin1', newline='').write(s); print('corr8.ini written')
