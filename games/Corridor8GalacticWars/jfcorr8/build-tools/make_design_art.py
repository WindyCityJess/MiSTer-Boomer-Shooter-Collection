"""Corridor 8: the art for the design-document features (c8design.c), drawn
here from scratch, plus the status bar with the new fields and the weapon
names of the design packet in corr8.ini. usage: make_design_art.py <set folder>
Runs after replace_doom_fx.py; it rewrites only the tiles below, so running it
again gives the same result. The packet's sketches are third-party art and are
NOT copied: every picture here is plain geometry.
WindyCityJess, 2026-12-14, developed with the assistance of AI.
Tiles (tiles001.art, free before): 256 invulnerability sphere, 257 adrenaline
boost, 258 cloaking device, 259 personal shield, 260 surface area mapper,
261 night vision battery, 262 proximity map, 263 armor, 264 heavy armor,
265 armor shard, 266-270 pass cards blue red gold green silver, 271 MIA tags,
272 artifact fragment, 273 prisoner cell, 274/275 shield generator on/off,
276/277 terminal locked/done, 278 camera eye, 279/280 ammo bay full/empty,
281 first aid empty, 282 energy cell, 283 missiles, 284 ammo backpack,
285 energy backpack, 286-291 weapon pickups (weapons 2, 3, 4, 5, 6, 7).
tiles015: 3830 the status bar (AMMO HEALTH ARMOR ENEMIES, a panel for kills,
score, shield, pass cards and power-ups)."""
import os, sys, struct, re, math
from PIL import Image, ImageDraw, ImageFont, ImageFilter
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from arttiles import Art
c = sys.argv[1]
a = Art(c, orig15=False)
pal = Image.new('P', (1, 1)); pal.putpalette(a.flat[:765] + [0, 0, 0])
changed = {}
SS = 4   # supersampling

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

def canvas(w, h):
    im = Image.new('RGBA', (w * SS, h * SS), (0, 0, 0, 0)); return im, ImageDraw.Draw(im)

def done(n, im, w, h):
    im = im.resize((w, h), Image.Resampling.LANCZOS)
    changed[n] = (to_tile(im), b'\0\0\0\0')

def S(*v): return [x * SS for x in v]

def rgba(n):
    w, h, d = a.tiles[n]
    im = Image.frombytes('P', (h, w), d).transpose(Image.Transpose.TRANSPOSE); im.putpalette(a.flat)
    rgb = im.convert('RGB'); px = im.load()
    al = Image.new('L', im.size, 255); ap = al.load()
    for y in range(im.height):
        for x in range(im.width):
            if px[x, y] == 255: ap[x, y] = 0
    rgb.putalpha(al); return rgb

def glow_ball(n, core, rim):
    im, d = canvas(32, 32)
    for r in range(15, 0, -1):
        t = r / 15; col = tuple(int(core[i] * (1 - t) + rim[i] * t) for i in range(3)) + (255,)
        d.ellipse(S(16 - r, 16 - r, 16 + r, 16 + r), fill=col)
    d.ellipse(S(9, 7, 15, 12), fill=(255, 255, 255, 220))
    done(n, im, 32, 32)

# 256 invulnerability sphere: a glowing gold globe
glow_ball(256, (255, 250, 200), (200, 120, 20))
# 257 adrenaline boost: an auto-injector
im, d = canvas(32, 32)
d.rounded_rectangle(S(4, 13, 22, 19), radius=2 * SS, fill=(200, 205, 215, 255), outline=(60, 64, 72, 255), width=SS)
d.rectangle(S(8, 14, 18, 18), fill=(220, 40, 40, 255))
d.rectangle(S(22, 15, 26, 17), fill=(150, 155, 165, 255)); d.line(S(26, 16, 30, 16), fill=(230, 230, 240, 255), width=SS)
d.rectangle(S(1, 12, 4, 20), fill=(90, 95, 105, 255))
done(257, im, 32, 32)
# 258 cloaking device: a dark disc with a shimmering ring
im, d = canvas(32, 32)
d.ellipse(S(3, 9, 29, 25), fill=(40, 44, 60, 255), outline=(120, 200, 255, 255), width=2 * SS)
d.ellipse(S(11, 13, 21, 21), fill=(90, 160, 230, 255)); d.ellipse(S(14, 15, 18, 19), fill=(220, 245, 255, 255))
done(258, im, 32, 32)
# 259 personal shield: a wrist band with a blue emitter
im, d = canvas(32, 32)
d.rounded_rectangle(S(3, 10, 29, 24), radius=4 * SS, fill=(70, 74, 84, 255), outline=(30, 32, 38, 255), width=SS)
d.rectangle(S(9, 12, 23, 22), fill=(25, 30, 45, 255)); d.ellipse(S(12, 13, 20, 21), fill=(60, 140, 255, 255))
d.arc(S(5, 2, 27, 30), 200, 340, fill=(140, 200, 255, 255), width=SS)
done(259, im, 32, 32)
# 260 surface area mapper: a handheld with a grid screen
im, d = canvas(32, 32)
d.rounded_rectangle(S(6, 3, 26, 29), radius=3 * SS, fill=(150, 140, 110, 255), outline=(60, 55, 40, 255), width=SS)
d.rectangle(S(9, 6, 23, 18), fill=(10, 40, 20, 255))
for k in range(10, 23, 4): d.line(S(k, 6, k, 18), fill=(40, 160, 80, 255), width=1)
for k in range(8, 18, 4): d.line(S(9, k, 23, k), fill=(40, 160, 80, 255), width=1)
d.line(S(10, 16, 14, 10, 18, 13, 22, 8), fill=(160, 255, 160, 255), width=SS)
for k in range(3): d.ellipse(S(9 + 5 * k, 21, 12 + 5 * k, 24), fill=(200, 60, 40, 255))
done(260, im, 32, 32)
# 261 night vision battery: a cylinder with a green band
im, d = canvas(32, 32)
d.rounded_rectangle(S(4, 11, 26, 21), radius=2 * SS, fill=(50, 52, 58, 255), outline=(20, 20, 24, 255), width=SS)
d.rectangle(S(12, 11, 17, 21), fill=(60, 220, 80, 255)); d.rectangle(S(26, 13, 29, 19), fill=(190, 190, 200, 255))
done(261, im, 32, 32)
# 262 proximity map: a scanner with a radar sweep
im, d = canvas(32, 32)
d.rounded_rectangle(S(4, 4, 28, 28), radius=4 * SS, fill=(90, 96, 110, 255), outline=(30, 32, 40, 255), width=SS)
d.ellipse(S(8, 8, 24, 24), fill=(10, 30, 10, 255), outline=(60, 200, 60, 255), width=SS)
d.pieslice(S(8, 8, 24, 24), 300, 350, fill=(60, 200, 60, 255)); d.ellipse(S(18, 12, 20, 14), fill=(255, 60, 60, 255))
done(262, im, 32, 32)
# 263/264 armor: a vest, green and blue; 265 armor shard
def vest(n, col, dark):
    im, d = canvas(32, 32)
    d.polygon(S(8, 4, 13, 4, 16, 8, 19, 4, 24, 4, 28, 10, 26, 28, 6, 28, 4, 10), fill=col + (255,), outline=dark + (255,))
    d.line(S(16, 9, 16, 27), fill=dark + (255,), width=SS); d.rectangle(S(9, 14, 13, 18), fill=dark + (255,))
    done(n, im, 32, 32)
vest(263, (60, 170, 70), (20, 70, 25)); vest(264, (60, 110, 220), (20, 40, 100))
im, d = canvas(32, 32)
d.polygon(S(16, 4, 26, 12, 22, 28, 10, 28, 6, 12), fill=(90, 200, 220, 255), outline=(20, 70, 90, 255))
d.line(S(16, 4, 16, 28), fill=(200, 250, 255, 255), width=SS)
done(265, im, 32, 32)
# 266-270 pass cards
for n, col in zip(range(266, 271), ((40, 90, 230), (220, 40, 40), (230, 180, 30), (40, 180, 60), (200, 205, 215))):
    im, d = canvas(32, 32)
    d.rounded_rectangle(S(4, 8, 28, 24), radius=2 * SS, fill=col + (255,), outline=(20, 20, 24, 255), width=SS)
    d.rectangle(S(6, 12, 13, 18), fill=(230, 200, 60, 255)); d.rectangle(S(15, 12, 26, 13), fill=(255, 255, 255, 255))
    d.rectangle(S(15, 16, 23, 17), fill=(255, 255, 255, 255)); d.rectangle(S(4, 20, 28, 22), fill=(20, 20, 24, 255))
    done(n, im, 32, 32)
# 271 MIA tags: two dog tags on a chain
im, d = canvas(32, 32)
d.arc(S(6, 2, 26, 22), 200, 340, fill=(180, 180, 190, 255), width=SS)
for ox, oy in ((7, 12), (14, 14)):
    d.rounded_rectangle(S(ox, oy, ox + 10, oy + 14), radius=3 * SS, fill=(190, 195, 205, 255), outline=(70, 72, 80, 255), width=SS)
    for k in range(3): d.line(S(ox + 2, oy + 4 + 3 * k, ox + 8, oy + 4 + 3 * k), fill=(90, 92, 100, 255), width=SS // 2)
done(271, im, 32, 32)
# 272 artifact fragment: a broken ring with a glowing core
im, d = canvas(32, 32)
d.arc(S(3, 6, 29, 28), 30, 300, fill=(120, 90, 150, 255), width=4 * SS)
d.polygon(S(16, 10, 22, 17, 16, 24, 10, 17), fill=(255, 120, 255, 255), outline=(120, 20, 120, 255))
d.ellipse(S(14, 15, 18, 19), fill=(255, 230, 255, 255))
done(272, im, 32, 32)
# 273 prisoner cell: a stasis capsule with a figure
im, d = canvas(32, 48)
d.rounded_rectangle(S(6, 2, 26, 46), radius=8 * SS, fill=(40, 90, 110, 255), outline=(150, 160, 170, 255), width=2 * SS)
d.ellipse(S(13, 9, 19, 15), fill=(20, 30, 35, 255)); d.rounded_rectangle(S(11, 16, 21, 36), radius=3 * SS, fill=(20, 30, 35, 255))
d.line(S(9, 20, 23, 20), fill=(150, 230, 255, 160), width=SS); d.line(S(9, 30, 23, 30), fill=(150, 230, 255, 160), width=SS)
done(273, im, 32, 48)
# 274/275 shield generator: a pylon with a blue (on) or dark (off) crystal
def pylon(n, on):
    im, d = canvas(32, 48)
    d.polygon(S(8, 46, 24, 46, 20, 16, 12, 16), fill=(100, 104, 116, 255), outline=(40, 42, 50, 255))
    d.rectangle(S(6, 42, 26, 46), fill=(60, 62, 70, 255))
    cc = (90, 190, 255) if on else (40, 44, 56)
    d.polygon(S(16, 2, 22, 10, 16, 18, 10, 10), fill=cc + (255,), outline=(20, 30, 50, 255))
    if on: d.arc(S(4, 0, 28, 22), 200, 340, fill=(160, 220, 255, 255), width=SS)
    done(n, im, 32, 48)
pylon(274, True); pylon(275, False)
# 276/277 terminal: a console with a red (locked) or green (done) screen
def terminal(n, col):
    im, d = canvas(32, 48)
    d.polygon(S(4, 46, 28, 46, 26, 20, 6, 20), fill=(110, 114, 124, 255), outline=(40, 42, 50, 255))
    d.rectangle(S(6, 2, 26, 20), fill=(80, 84, 94, 255), outline=(40, 42, 50, 255))
    d.rectangle(S(8, 4, 24, 17), fill=col + (255,))
    for k in range(6, 16, 3): d.line(S(10, k, 21, k), fill=(255, 255, 255, 200), width=SS // 2)
    for k in range(3): d.rectangle(S(9 + 5 * k, 26, 12 + 5 * k, 28), fill=(30, 30, 34, 255))
    done(n, im, 32, 48)
terminal(276, (170, 30, 30)); terminal(277, (30, 150, 50))
# 278 camera eye: a grey sphere with one lens and an antenna
im, d = canvas(32, 32)
d.line(S(20, 6, 24, 0), fill=(160, 160, 170, 255), width=SS); d.ellipse(S(23, 0, 26, 3), fill=(255, 60, 60, 255))
for r in range(12, 0, -1):
    g = int(70 + 110 * (1 - r / 12)); d.ellipse(S(16 - r, 18 - r, 16 + r, 18 + r), fill=(g, g, g + 8, 255))
d.ellipse(S(10, 12, 22, 24), fill=(20, 20, 26, 255)); d.ellipse(S(12, 14, 20, 22), fill=(60, 140, 255, 255))
d.ellipse(S(14, 15, 17, 18), fill=(230, 245, 255, 255)); d.line(S(5, 18, 27, 18), fill=(50, 50, 56, 255), width=SS // 2)
done(278, im, 32, 32)
# 279/280 ammo bay wall panels (88x128, the size of the game's FIRST AID panel 1032)
def panel(n, lit):
    im = Image.new('RGBA', (88, 128), (0, 0, 0, 255)); d = ImageDraw.Draw(im)
    d.rectangle((0, 0, 87, 127), fill=(178, 182, 186, 255)); d.rectangle((6, 6, 81, 121), fill=(44, 52, 64, 255))
    try: f = ImageFont.truetype('C:/Windows/Fonts/arialbd.ttf', 19)
    except Exception: f = ImageFont.load_default()
    col = (235, 235, 240, 255) if lit else (90, 96, 106, 255)
    d.text((12, 12), 'AMMO', font=f, fill=col); d.text((12, 32), 'BAY', font=f, fill=col)
    for k in range(4):
        x = 18 + k * 14; bc = (230, 190, 60, 255) if lit else (80, 80, 84, 255)
        d.rectangle((x, 78, x + 8, 108), fill=bc); d.polygon((x, 78, x + 4, 66, x + 8, 78), fill=(200, 120, 40, 255) if lit else (70, 70, 74, 255))
    changed[n] = (to_tile(im), b'\0\0\0\0')
panel(279, True); panel(280, False)
# 281 FIRST AID empty: the game's panel 1032, darkened
im = rgba(1032); px = im.load()
for y in range(im.height):
    for x in range(im.width):
        r, g, b, al = px[x, y]; px[x, y] = (r * 2 // 5, g * 2 // 5, b * 2 // 5, al)
changed[281] = (to_tile(im), b'\0\0\0\0')
# 282 energy cell, 283 missiles, 284 ammo backpack, 285 energy backpack
im, d = canvas(32, 32)
d.rounded_rectangle(S(6, 8, 26, 28), radius=3 * SS, fill=(60, 64, 76, 255), outline=(20, 20, 26, 255), width=SS)
d.rectangle(S(10, 12, 22, 24), fill=(80, 220, 255, 255)); d.polygon(S(17, 12, 12, 19, 16, 19, 14, 24, 20, 16, 16, 16), fill=(255, 255, 255, 255))
done(282, im, 32, 32)
im, d = canvas(32, 32)
for k in range(3):
    x = 6 + k * 8; d.rectangle(S(x, 12, x + 5, 28), fill=(170, 175, 185, 255)); d.polygon(S(x, 12, x + 2.5, 5, x + 5, 12), fill=(210, 60, 40, 255))
done(283, im, 32, 32)
def pack(n, col, strap):
    im, d = canvas(32, 32)
    d.rounded_rectangle(S(6, 6, 26, 29), radius=4 * SS, fill=col + (255,), outline=(20, 20, 24, 255), width=SS)
    d.rectangle(S(9, 15, 23, 25), fill=tuple(v * 2 // 3 for v in col) + (255,)); d.arc(S(9, 0, 23, 12), 180, 360, fill=strap + (255,), width=2 * SS)
    done(n, im, 32, 32)
pack(284, (110, 100, 60), (60, 50, 30)); pack(285, (60, 80, 120), (80, 200, 255))
# 286-291 weapon pickups: the game's own first-person weapons, small (and tinted for the variants)
def gun(n, src, scale, tint=None):
    im = rgba(src); im = im.resize((max(1, round(im.width * scale)), max(1, round(im.height * scale))), Image.Resampling.BOX)
    if tint:
        px = im.load()
        for y in range(im.height):
            for x in range(im.width):
                r, g, b, al = px[x, y]; l = (r * 30 + g * 59 + b * 11) // 100
                px[x, y] = (min(255, l * tint[0] // 255), min(255, l * tint[1] // 255), min(255, l * tint[2] // 255), al)
    changed[n] = (to_tile(im), b'\0\0\0\0')
gun(286, 1276, 0.33); gun(287, 1276, 0.33, (255, 200, 140)); gun(288, 1295, 0.3)
gun(289, 1305, 0.3); gun(290, 1305, 0.3, (170, 255, 190)); gun(291, 1305, 0.3, (200, 170, 255))

# 3830 the status bar: four number cells (centres 23 73 123 173, as c8design.c draws them) and a panel
bar = Image.new('RGB', (320, 32), (0, 0, 0)); px = bar.load()
for y in range(32):
    for x in range(320):
        g = 52 + int(26 * (1 - abs(y - 14) / 16)); px[x, y] = (g, g + 2, g + 6)
dr = ImageDraw.Draw(bar)
try: f9 = ImageFont.truetype('C:/Windows/Fonts/consolab.ttf', 9)
except Exception: f9 = ImageFont.load_default()
for x in (48, 98, 148, 198): dr.line((x, 2, x, 29), fill=(28, 30, 36)); dr.line((x + 1, 2, x + 1, 29), fill=(96, 100, 110))
dr.rectangle((0, 0, 319, 31), outline=(110, 114, 124))
for txt, cx in (('AMMO', 23), ('HEALTH', 73), ('ARMOR', 123), ('ENEMIES', 173)):
    w = dr.textlength(txt, font=f9); dr.text((cx - w / 2, 21), txt, font=f9, fill=(220, 220, 230))
for cx in (23, 73, 123, 173): dr.rectangle((cx - 22, 3, cx + 22, 20), fill=(10, 10, 14))
dr.rectangle((203, 3, 316, 28), fill=(10, 10, 14))
bq = bar.quantize(palette=pal, dither=Image.Dither.NONE); d = bytearray(bq.tobytes())
for i, v in enumerate(d):
    if v == 255: d[i] = 254
col = bytearray(320 * 32)
for y in range(32):
    for x in range(320): col[x * 32 + y] = d[y * 320 + x]
changed[3830] = ((320, 32, bytes(col)), b'\0\0\0\0')

# write the ART files
byfile = {}
for t in changed: byfile.setdefault(a.files[t], []).append(t)
for f, ts in sorted(byfile.items()):
    p = os.path.join(c, 'tiles%03d.art' % f)
    with open(p, 'rb') as fh:
        ver, num, start, end = struct.unpack('<iiii', fh.read(16)); cnt = end - start + 1
        xs = list(struct.unpack('<%dh' % cnt, fh.read(2 * cnt))); ys = list(struct.unpack('<%dh' % cnt, fh.read(2 * cnt)))
        pa = bytearray(fh.read(4 * cnt)); data = [fh.read(xs[t] * ys[t]) for t in range(cnt)]
    for t in ts:
        (w, h, dd), an = changed[t]; i = t - start; xs[i], ys[i], data[i] = w, h, dd; pa[4 * i:4 * i + 4] = an
    with open(p, 'wb') as fh:
        fh.write(struct.pack('<iiii', ver, num, start, end)); fh.write(struct.pack('<%dh' % cnt, *xs))
        fh.write(struct.pack('<%dh' % cnt, *ys)); fh.write(bytes(pa))
        for dd in data: fh.write(dd)
    print('tiles%03d.art: %d tiles' % (f, len(ts)))

# corr8.ini: the weapon names of the design packet (c8doc1a p11-12); weapon 9 is the packet's secret Cosmic Ray Gun
p = os.path.join(c, 'corr8.ini'); s = open(p, encoding='latin1', newline='').read()
names = {1: 'Semi-Auto Handgun', 2: 'M-12 Pump Blaster', 3: 'M-343 Tribarrel Blaster', 4: 'M-25 Machine Gun',
         5: 'M-120 Mini Missile Launcher', 6: 'Lazer Rifle', 7: 'Photon Cannon', 8: 'Reflex Particle Launcher',
         9: 'Cosmic Ray Gun', 10: 'M-40 Proximity Mines'}
for k, v in names.items():
    m = re.search(r'(?s)(\[WEAPON%d\].*?)(?=\n\[|\Z)' % k, s); body = m.group(1)
    new = re.sub(r'(?m)^(WEAPNAME[ \t]*=[ \t]*)[^\r\n]*', lambda mm: mm.group(1) + v, body, count=1)
    s = s.replace(body, new)
# the alien weapon set (2026-12-15, patch_c8weapsets.py): [ALIENWEAPONn] = [WEAPONn] with the packet's alien name
# and its own handling. TYPE stays the human weapon's, so both sides share the ammo pickups; a bullet weapon
# gets no PROJPIC (that would make it a missile, another ammo). Weapons 8-10 have no section: the human ones.
ALIEN = {
    1: {'WEAPNAME': 'Ion Pistol', 'FIRERATE': '6', 'MINDAMAGE': '40', 'MAXDAMAGE': '120', 'SAMPLE': 'DSFIRSHT.WAV'},
    2: {'WEAPNAME': 'Particle Beam Dual Blaster', 'FIRERATE': '6', 'PROJECTILES': '2', 'DISPERSETYPE': 'FIXED',
        'DISPERSEMENT': '4', 'MINDAMAGE': '200', 'MAXDAMAGE': '400', 'SAMPLE': 'DSPLASMA.WAV'},
    3: {'WEAPNAME': 'Particle Stream Cannon', 'FIRERATE': '7', 'PROJECTILES': '8', 'MINDAMAGE': '90',
        'MAXDAMAGE': '220', 'SAMPLE': 'DSPLASMA.WAV'},
    4: {'WEAPNAME': 'Gravatonic Gatling Gun', 'FIRERATE': '10', 'PROJECTILES': '2', 'DISPERSEMENT': '6',
        'MINDAMAGE': '30', 'MAXDAMAGE': '100', 'SAMPLE': 'DSFIRSHT.WAV'},
    5: {'WEAPNAME': 'Plasma Rocket Gun', 'GUIDANCE': 'HEATSEEKER', 'TRACKERFREQ': '5', 'TRACKERFOV': '60',
        'TRACKERTURN': '3', 'SAMPLE': 'DSFIRSHT.WAV'},
    6: {'WEAPNAME': 'Phonon Pistol', 'FIRERATE': '8', 'MINDAMAGE': '120', 'MAXDAMAGE': '120', 'SAMPLE': 'DSFIRSHT.WAV'},
    7: {'WEAPNAME': 'Ion Assault Cannon', 'FIRERATE': '2', 'PROJECTILES': '3', 'DISPERSETYPE': 'FIXED',
        'DISPERSEMENT': '6', 'MINDAMAGE': '100', 'MAXDAMAGE': '150', 'SAMPLE': 'DSBFG.WAV'},
}
s = re.sub(r'(?s)\r?\n\[ALIENWEAPON\d+\].*?(?=\r?\n\[)', '', s)   # again from the human sections
blocks = []
for k, over in sorted(ALIEN.items()):
    body = re.search(r'(?s)\[WEAPON%d\](.*?)(?=\r?\n\[|\Z)' % k, s).group(1)
    nl = '\r\n' if '\r\n' in body else '\n'
    for key, v in over.items():
        body, n = re.subn(r'(?m)^(%s[ \t]*=[ \t]*)[^\r\n]*' % key, lambda mm, v=v: mm.group(1) + v, body, count=1)
        if n != 1: raise SystemExit('corr8.ini: [WEAPON%d] has no %s' % (k, key))
    blocks.append(nl + '[ALIENWEAPON%d]' % k + body)
m = re.search(r'(?s)\[WEAPON10\].*?(?=\r?\n\[|\Z)', s)
s = s[:m.end()] + ''.join(blocks) + s[m.end():]
open(p, 'w', encoding='latin1', newline='').write(s); print('corr8.ini: weapon names, %d alien weapons' % len(ALIEN))
