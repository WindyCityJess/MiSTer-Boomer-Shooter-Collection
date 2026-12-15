"""Alien Trilogy's start-up logo (2026-12-14): the game's own title lettering ("ALIEN" and "TRILOGY", bright metal)
cut from a 640x480 screenshot of its title page, the dark wall behind it made transparent (alpha from the
brightness), scaled into the 440x200 logo picture with a soft shadow. Then the Hybrid library's make_logo.py turns
the PNG into logos/ALIENTRI.mhl in games/dnk/jfSW_ALIENTRI. Game art: the PNG and the .mhl stay out of the repo.
usage: make_atlogo.py <title screenshot 640x480> <ALIENTRI.png>"""
import sys
from PIL import Image, ImageFilter
shot = Image.open(sys.argv[1]).convert('RGB')
art = shot.crop((100, 140, 590, 336))                 # ALIEN(TM) and TRILOGY, above the menu entries
grey = art.convert('L')
# ALIEN is bright; TRILOGY (from y 130 of the crop) is darker metal: a lower cut there, and lifted
alpha = Image.new('L', art.size)
alpha.paste(grey.crop((0, 0, art.width, 130)).point(lambda v: 0 if v < 70 else 255 if v > 120 else (v - 70) * 255 // 50), (0, 0))
alpha.paste(grey.crop((0, 130, art.width, art.height)).point(lambda v: 0 if v < 52 else 255 if v > 85 else (v - 52) * 255 // 33), (0, 130))
low = art.crop((0, 130, art.width, art.height)).point(lambda v: min(255, v * 2))
art.paste(low, (0, 130))
art = art.convert('RGBA'); art.putalpha(alpha)
W, H = 440, 200
tw = 420; th = round(art.height * tw / art.width)
art = art.resize((tw, th), Image.LANCZOS)
out = Image.new('RGBA', (W, H), (0, 0, 0, 0))
x = (W - tw) // 2; y = H - th - 8
sh = Image.new('RGBA', art.size, (10, 4, 20, 200)); sh.putalpha(art.split()[3].point(lambda a: a * 200 // 255))
shadow = Image.new('RGBA', (W, H), (0, 0, 0, 0)); shadow.paste(sh, (x + 4, y + 5))
out = Image.alpha_composite(out, shadow.filter(ImageFilter.GaussianBlur(2)))
out.paste(art, (x, y), art)
out.save(sys.argv[2]); print('logo', out.size, 'art', art.size, 'at', x, y)
