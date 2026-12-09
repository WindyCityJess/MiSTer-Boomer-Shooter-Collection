"""The start logos (440x200 PNGs, docs/game_logo.md) of the add-on sets, from
the games' own title art: scaled to fit, centered on a transparent canvas.
usage: make_logos.py <logos dir>"""
import os, sys
from PIL import Image, ImageDraw, ImageFont

D = sys.argv[1]
W, H = 440, 200

def canvas():
    return Image.new('RGBA', (W, H), (0, 0, 0, 0))

def fit(img, maxw, maxh, resample=Image.LANCZOS):
    r = min(maxw / img.width, maxh / img.height)
    return img.resize((max(1, round(img.width * r)), max(1, round(img.height * r))), resample)

def place(c, img, cy=None):
    x = (W - img.width) // 2
    y = (H - img.height) // 2 if cy is None else cy - img.height // 2
    c.alpha_composite(img, (x, y))

def save(c, name):
    p = os.path.join(D, name + '.png'); c.save(p); print(p)

# NAM: the title logo tile 2499 (101x38), four times its size
nam = Image.open(os.path.join(D, 'nam_2499.png')).convert('RGBA')
c = canvas(); place(c, fit(nam, 420, 180)); save(c, 'NAM')

# WWII GI: the title logo tile 2499 (161x35)
ww = Image.open(os.path.join(D, 'ww2gi_2499.png')).convert('RGBA')
c = canvas(); place(c, fit(ww, 420, 110)); save(c, 'WW2GI')

# Platoon Leader: the same logo with its name under it
c = canvas(); logo = fit(ww, 420, 95); place(c, logo, cy=60)
font = None
for f in ('C:/Windows/Fonts/impact.ttf', 'C:/Windows/Fonts/arialbd.ttf'):
    if os.path.exists(f):
        font = ImageFont.truetype(f, 54); break
d = ImageDraw.Draw(c)
text = 'PLATOON LEADER'
bbox = d.textbbox((0, 0), text, font=font)
tw, th = bbox[2] - bbox[0], bbox[3] - bbox[1]
x, y = (W - tw) // 2 - bbox[0], 170 - th - bbox[1]
for dx, dy in ((-2, -2), (2, -2), (-2, 2), (2, 2), (0, 3), (3, 0), (-3, 0), (0, -3)):
    d.text((x + dx, y + dy), text, font=font, fill=(20, 20, 10, 255))
d.text((x, y), text, font=font, fill=(214, 196, 90, 255))
save(c, 'PLATOONL')

# Zombie Crisis: the title logo tile 2499 (200x75)
zc = Image.open(os.path.join(D, 'zc_2499.png')).convert('RGBA')
c = canvas(); place(c, fit(zc, 430, 180)); save(c, 'ZOMBIECRISIS')

# AWOL: the game's own logo picture (tiles/logo.png in awol.grp, 1345x597)
aw = Image.open(os.path.join(D, 'awol_logo.png')).convert('RGBA')
c = canvas(); place(c, fit(aw, 440, 200)); save(c, 'AWOL')
