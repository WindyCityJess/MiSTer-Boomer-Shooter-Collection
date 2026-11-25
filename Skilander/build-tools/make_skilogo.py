"""Skilander's loader logo (2026-11-19): the game's own title lettering, ART tile 301 (the
menu draws it over a darker copy as its shadow), scaled to 420 wide into the 440x200 logo
picture with a soft shadow, transparent elsewhere. Then make_logo.py (IonFury build-tools)
turns the PNG into logos/SKILANDER.mhl. The first logo was a ragged cut-out with holes.
usage: make_skilogo.py <tile301.png from arttile.py> <SKILANDER.png>"""
import sys
from PIL import Image, ImageFilter
src = Image.open(sys.argv[1]).convert("RGBA")
W, H = 440, 200
tw = 420; th = round(src.height * tw / src.width)
art = src.resize((tw, th), Image.LANCZOS)
out = Image.new("RGBA", (W, H), (0, 0, 0, 0))
x = (W - tw) // 2; y = H - th - 24
shadow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
sh = Image.new("RGBA", art.size, (20, 8, 40, 200)); sh.putalpha(art.split()[3].point(lambda a: a * 200 // 255))
shadow.paste(sh, (x + 5, y + 6)); shadow = shadow.filter(ImageFilter.GaussianBlur(2))
out = Image.alpha_composite(out, shadow)
out.paste(art, (x, y), art)
out.save(sys.argv[2]); print("logo", out.size, "art", art.size, "at", x, y)
