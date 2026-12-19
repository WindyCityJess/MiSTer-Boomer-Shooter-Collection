#!/usr/bin/env python3
"""make_stvlogo.py <title without logo.ppm> <title with logo.ppm> <SMASHTV.png> [thumbnail.png]

Smash T.V.'s start-up logo, from the player's own game: two frames of the attract mode's title page in the machine's
own pixels (the front end's STV_NATIVESHOT, classic playfield: frame 1950 has the picture alone, frame 2250 the
SMASH T.V. lettering over it). What differs between them is the lettering; it is cut out, its small holes closed,
brought to square pixels (the arcade's are 5/6 as wide as high) and set into the 440x200 logo picture with a soft
shadow. The Hybrid library's tools/make_logo.py then turns the PNG into logos/SMASHTV.mhl for the set's folder.
With a fourth argument the whole title page (with the lettering) is saved as a 4:3 picture, for a launcher.

Game art: the PNGs and the .mhl stay out of the repository.
WindyCityJess 2026-12-18. Developed with the assistance of AI.
"""
import sys

from PIL import Image, ImageChops, ImageFilter


def main():
    plain = Image.open(sys.argv[1]).convert("RGB")
    title = Image.open(sys.argv[2]).convert("RGB")
    diff = ImageChops.difference(plain, title).convert("L").point(lambda v: 255 if v else 0)
    # the lettering is one big blob: close pinholes (pixels that happen to match the picture behind), drop specks
    mask = diff.filter(ImageFilter.MaxFilter(5)).filter(ImageFilter.MinFilter(5))
    mask = mask.filter(ImageFilter.MinFilter(3)).filter(ImageFilter.MaxFilter(3))
    # the title page's border lights blink between the two frames: small dots far from the lettering. The box is
    # that of the mask's solid part (what survives a strong erosion), a little wider; nothing outside it counts.
    core = mask.filter(ImageFilter.MinFilter(9)).getbbox()
    if not core:
        sys.exit("the two frames are the same: no lettering found")
    box = (max(0, core[0] - 10), max(0, core[1] - 10), min(mask.width, core[2] + 10), min(mask.height, core[3] + 10))
    inside = Image.new("L", mask.size, 0)
    inside.paste(mask.crop(box), box)
    mask = inside
    box = mask.getbbox()
    art = title.crop(box).convert("RGBA")
    art.putalpha(mask.crop(box))
    W, H = 440, 200
    scale = min((W - 16) / (art.width * 5 / 6), (H - 12) / art.height)
    size = (round(art.width * 5 / 6 * scale), round(art.height * scale))
    art = art.resize(size, Image.LANCZOS)
    out = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    x, y = (W - size[0]) // 2, H - size[1] - 6
    shade = Image.new("RGBA", size, (10, 4, 20, 255))
    shade.putalpha(art.split()[3].point(lambda a: a * 200 // 255))
    shadow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    shadow.paste(shade, (x + 4, y + 5))
    out = Image.alpha_composite(out, shadow.filter(ImageFilter.GaussianBlur(2)))
    out.paste(art, (x, y), art)
    out.save(sys.argv[3])
    print("logo", out.size, "lettering", box, "->", size)
    if len(sys.argv) > 4:
        title.resize((640, 480), Image.LANCZOS).save(sys.argv[4])


main()
