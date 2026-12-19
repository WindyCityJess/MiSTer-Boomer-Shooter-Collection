#!/usr/bin/env python3
"""Launcher picture for the Pinedra entry: the game's own title logo over a screenshot of the port.

  make_thumbnail.py <screenshot.png> <title_logo_01.png> <out.png>

The screenshot is a 640x480 picture taken on the MiSTer (pinedra_shot.py); the logo is the texture
title_logo_01 of TITLE/Title.txd (rwps2.py png). The result is 640x480, the size the launcher's pictures have.
"""
import sys

from PIL import Image


def main():
    shot, logo, out = sys.argv[1:4]
    im = Image.open(shot).convert("RGBA").resize((640, 480))
    lg = Image.open(logo).convert("RGBA")
    box = lg.getbbox()
    if box:
        lg = lg.crop(box)
    w = 470
    lg = lg.resize((w, lg.height * w // lg.width), Image.LANCZOS)
    im.alpha_composite(lg, ((640 - w) // 2, 480 - lg.height - 4))
    im.convert("RGB").save(out, optimize=True)
    print("wrote", out, im.size)


if __name__ == "__main__":
    main()
