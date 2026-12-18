# compose.py OUT ART_TEK ART_FATE MENUS: the launcher pictures made from the games' own art: TekWar (its title tile),
# Fate (its logo), the Duke add-ons (their logos over their menus). ART_TEK and ART_FATE: artdump.py's output for
# TekWar's and Fate's TILES###.ART (tiles 319 and 2104); MENUS: the add-ons' menus as pnd_titles.sh captured them
# (<slug>.png). Writes OUT/<slug>.png (640 x 480) and OUT/sheet.png. WindyCityJess, 2026-12-18.
import os, sys
from PIL import Image, ImageEnhance, ImageFilter
R = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', '..'))
OUT, ART_TEK, ART_FATE, MENUS = sys.argv[1:5]
os.makedirs(OUT, exist_ok=True)
W, H = 640, 480


def cover(im):
    """im scaled to cover 640x480 and cut to it"""
    k = max(W / im.width, H / im.height)
    im = im.resize((round(im.width * k), round(im.height * k)), Image.LANCZOS)
    x, y = (im.width - W) // 2, (im.height - H) // 2
    return im.crop((x, y, x + W, y + H))


def backdrop(im, dark=0.35, blur=6):
    return ImageEnhance.Brightness(cover(im.convert('RGB')).filter(ImageFilter.GaussianBlur(blur))).enhance(dark)


def over(bg, fg, width):
    fg = fg.convert('RGBA')
    k = width / fg.width
    fg = fg.resize((width, round(fg.height * k)), Image.LANCZOS)
    bg = bg.convert('RGBA')
    bg.alpha_composite(fg, ((W - fg.width) // 2, (H - fg.height) // 2))
    return bg.convert('RGB')


made = {}
# TekWar: tile 319 (640x241, drawn at double height): the logo part, 4:3
t = Image.open(os.path.join(ART_TEK, '319.png')).convert('RGB')
made['tekwar'] = t.crop((82, 0, 558, 178)).resize((W, H), Image.LANCZOS)
# Fate: tile 2104's logo band (no "Coming Soon", no address) over the same art, dark
f = Image.open(os.path.join(ART_FATE, '2104.png')).convert('RGB')
band = f.crop((8, 42, 312, 142))
made['fate'] = over(backdrop(band, 0.45, 8), band, 600)
# the Duke add-ons: their logos (shared/EDuke32/package/logos) over their own menus (the first capture run)
for slug, logo in (('dn3d_duke_in_d_c', 'DC'), ("dn3d_life_s_a_beach", 'VACA'), ('dn3d_duke_zone_ii', 'DZ2'),
                   ('dn3d_penthouse', 'PP'), ('dn3d_nuclear_winter', 'NW')):
    menu = Image.open(os.path.join(MENUS, slug + '.png'))
    lg = Image.open(os.path.join(R, 'shared', 'EDuke32', 'package', 'logos', logo + '.png'))
    made[slug] = over(backdrop(menu, 0.4, 10), lg, 540)
for k, im in made.items():
    im.save(os.path.join(OUT, k + '.png'))
s = Image.new('RGB', (W * 4 // 2, H * 2 // 2))
for i, (k, im) in enumerate(made.items()):
    if i < 8:
        s.paste(im.resize((W // 2, H // 2)), ((i % 4) * W // 2, (i // 4) * H // 2))
s.save(os.path.join(OUT, 'sheet.png'))
print(' '.join(made))
