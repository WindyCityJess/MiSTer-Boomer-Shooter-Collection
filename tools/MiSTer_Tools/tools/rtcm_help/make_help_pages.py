#!/usr/bin/env python3
"""In-game help pages from the RTCM Knowledge Base (WindyCityJess, written with AI assistance, 2026-12-04;
WindyCityJess: "Update TekWar / Duke Nukem 3D menu item help with information from https://rtcmsite.neocities.org/...,
give attribution credit" and "Include image files from the supplied URLs in the help").

Every page is a 320x200 picture in the game's own palette: the facts of the RTCM page in our own words,
drawn in Cozette (Hybrid_MiSTer/assets/cozette.bdf, MIT), with RTCM's screenshots and sprites
(images/<game>/, downloaded from the page) and RTCM's credit on every page. The game loads them into spare
tiles and pages through them after its own Help screen (EDuke32/build-tools/patch_rtcmhelp.py,
TekWar/build-tools/patch_tekhelp.py).

Output: <out>/rtcm_NN.pg, each "MHPG", u16 width, u16 height (little-endian), then width*height palette
indices column by column (the Build engine's tile layout); and <preview>/rtcm_NN.png to look at.

usage: make_help_pages.py <game: tekwar|duke3d> <PALETTE.DAT of the game> <out dir> [preview dir]"""
import os
import struct
import sys

from PIL import BdfFontFile, Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
W, H = 320, 200
HEAD, FOOT = 14, 12          # the title bar and the credit line
LINE = 12                    # Cozette's line, tight


def load_font():
    cache = os.path.join(HERE, "build", "cozette")
    if not os.path.exists(cache + ".pil"):
        os.makedirs(os.path.dirname(cache), exist_ok=True)
        bdf = os.path.join(HERE, "..", "..", "..", "Hybrid_MiSTer", "assets", "cozette.bdf")
        with open(bdf, "rb") as f:
            BdfFontFile.BdfFontFile(f).save(cache)
    return ImageFont.load(cache + ".pil")


class Palette:
    def __init__(self, path, game):
        raw = open(path, "rb").read(768)
        if max(raw) > 63:      # an 8-bit palette (Blood's BLOOD.PAL), not the VGA's 6-bit one
            self.rgb = [tuple(raw[i * 3:i * 3 + 3]) for i in range(256)]
        else:
            self.rgb = [tuple(min(255, raw[i * 3 + c] * 4 + raw[i * 3 + c] // 16) for c in range(3))
                        for i in range(256)]
        # 255 is the transparent colour of most Build games; keep every page off it
        self.banned = {255}
        flat = []
        for i in range(256):
            flat += self.rgb[0 if i in self.banned else i]
        self.img = Image.new("P", (1, 1))
        self.img.putpalette(flat)

    def nearest(self, rgb):
        best, bi = None, 0
        for i, c in enumerate(self.rgb):
            if i in self.banned:
                continue
            d = (c[0] - rgb[0]) ** 2 * 3 + (c[1] - rgb[1]) ** 2 * 4 + (c[2] - rgb[2]) ** 2 * 2
            if best is None or d < best:
                best, bi = d, i
        return bi

    def quantize(self, im, bg):
        """an RGBA picture over the background colour, in the palette, dithered"""
        im = im.convert("RGBA")
        base = Image.new("RGBA", im.size, self.rgb[bg] + (255,))
        base.alpha_composite(im)
        q = base.convert("RGB").quantize(palette=self.img, dither=Image.Dither.FLOYDSTEINBERG)
        if self.banned:
            q = q.point(lambda v: 0 if v in self.banned else v)
        return q


class Page:
    def __init__(self, pal, font, colors, title, credit):
        self.pal, self.font, self.c = pal, font, colors
        self.im = Image.new("P", (W, H), colors["bg"])
        self.im.putpalette(pal.img.getpalette())
        self.d = ImageDraw.Draw(self.im)
        self.title, self.credit = title, credit
        self.y = HEAD + 3

    def text_w(self, s):
        return int(self.font.getlength(s))

    def wrap(self, s, width):
        out = []
        for para in s.split("\n"):
            line = ""
            for word in para.split(" "):
                t = (line + " " + word) if line else word
                if self.text_w(t) <= width:
                    line = t
                else:
                    out.append(line)
                    line = word
            out.append(line)
        return out

    def put(self, x, y, s, color):
        self.d.text((x, y - 1), s, font=self.font, fill=self.c[color])

    def paste(self, im, box, fit=True):
        """the picture scaled to fit the box (x, y, w, h), centred in it; returns its rectangle"""
        x, y, w, h = box
        im = im.convert("RGBA")
        if fit:
            s = min(w / im.width, h / im.height)
            if s > 1:
                s = min(s, 2.0)          # small sprites at most twice their size
            nw, nh = max(1, round(im.width * s)), max(1, round(im.height * s))
            if (nw, nh) != im.size:
                im = im.resize((nw, nh), Image.LANCZOS)
        q = self.pal.quantize(im, self.c["bg"])
        px, py = x + (w - q.width) // 2, y + (h - q.height) // 2
        self.im.paste(q, (px, py))
        return px, py, q.width, q.height

    def para(self, s, color="text", x=6, width=W - 12, gap=3):
        for line in self.wrap(s, width):
            self.check(LINE)
            self.put(x, self.y, line, color)
            self.y += LINE
        self.y += gap

    def check(self, h):
        if self.y + h > H - FOOT - 1:
            raise SystemExit("page %r overflows (y %d + %d)" % (self.title, self.y, h))

    def rows(self, items, img_w=64, row_h=None, gap=4):
        """a picture on the left, its name and what it does on the right"""
        for img, name, desc in items:
            lines = self.wrap(desc, W - img_w - 18)
            h = max(row_h or 0, LINE * (1 + len(lines)))
            self.check(h)
            if img is not None:
                self.paste(img, (4, self.y, img_w, h))
            tx = img_w + 10
            self.put(tx, self.y, name, "name")
            for i, l in enumerate(lines):
                self.put(tx, self.y + LINE * (i + 1), l, "text")
            self.y += h + gap

    def grid(self, items, cols, cell_h, img_h=None):
        """pictures with a caption under each, cols to a row"""
        cw = (W - 8) // cols
        img_h = img_h or cell_h - LINE - 1
        for n, (img, cap) in enumerate(items):
            if n % cols == 0:
                if n:
                    self.y += cell_h
                self.check(cell_h)
            x = 4 + (n % cols) * cw
            if img is not None:
                self.paste(img, (x + 1, self.y, cw - 2, img_h))
            l = cap
            while l and self.text_w(l) > cw - 2:
                l = l[:-1]
            self.put(x + (cw - self.text_w(l)) // 2, self.y + img_h + 1, l, "name")
        self.y += cell_h

    def finish(self, n, total):
        d, c = self.d, self.c
        d.rectangle((0, 0, W - 1, HEAD - 1), fill=c["bar"])
        self.put(4, 2, self.title, "title")
        num = "%d/%d" % (n, total)
        self.put(W - 4 - self.text_w(num), 2, num, "title")
        d.rectangle((0, H - FOOT, W - 1, H - 1), fill=c["bar"])
        hint = "< >  page"
        self.put(4, H - FOOT + 1, self.credit, "dim")
        self.put(W - 4 - self.text_w(hint), H - FOOT + 1, hint, "dim")
        return self.im


def write_pg(im, path):
    data = bytearray(b"MHPG" + struct.pack("<HH", im.width, im.height))
    px = im.load()
    for x in range(im.width):
        data += bytes(px[x, y] for y in range(im.height))
    open(path, "wb").write(data)


def main():
    if len(sys.argv) < 4:
        raise SystemExit(__doc__)
    game, palpath, out = sys.argv[1:4]
    preview = sys.argv[4] if len(sys.argv) > 4 else None
    sys.path.insert(0, HERE)
    content = __import__("pages_" + game)
    pal = Palette(palpath, game)
    font = load_font()
    colors = {k: pal.nearest(v) for k, v in {
        "bg": (10, 10, 18), "bar": (44, 44, 72), "title": (255, 214, 72), "name": (120, 210, 255),
        "text": (232, 232, 232), "dim": (168, 168, 176), "warn": (255, 110, 90)}.items()}
    imgdir = os.path.join(HERE, "images", content.IMAGES)

    def img(name):
        return Image.open(os.path.join(imgdir, name))

    pages = []
    for spec in content.pages(img):
        p = Page(pal, font, colors, spec[0], content.CREDIT)
        spec[1](p)
        pages.append(p)
    os.makedirs(out, exist_ok=True)
    for f in os.listdir(out):
        if f.startswith("rtcm_") and f.endswith(".pg"):
            os.remove(os.path.join(out, f))
    if preview:
        os.makedirs(preview, exist_ok=True)
    for i, p in enumerate(pages):
        im = p.finish(i + 1, len(pages))
        write_pg(im, os.path.join(out, "rtcm_%02d.pg" % i))
        if preview:
            im.convert("RGB").resize((W * 2, H * 2), Image.NEAREST).save(os.path.join(preview, "rtcm_%02d.png" % i))
    print("%s: %d pages -> %s" % (game, len(pages), out))


if __name__ == "__main__":
    main()
