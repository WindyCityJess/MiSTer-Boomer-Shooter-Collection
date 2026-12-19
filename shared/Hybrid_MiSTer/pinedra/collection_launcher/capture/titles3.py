# titles3.py THUMBS PICTURES : the two pictures of 2026-12-19 into THUMBS/final
#   doom_sigil_ii.png      the WAD's own TITLEPIC (THUMBS/raw/SIGIL_II_title.png, wadtitle.py), scaled like the other
#                          320x200 titles
#   electric_highways.png  typeset: the game's own menu frame and grain (the capture in PICTURES, its menu text
#                          blanked) with the title set in a blocky pixel face drawn here, as its menu letters are
import os, sys
from PIL import Image, ImageDraw
T, PICS = sys.argv[1], sys.argv[2]
W, H = 640, 480

im = Image.open(os.path.join(T, 'raw', 'SIGIL_II_title.png')).convert('RGB')
k = 1920 // im.width
im.resize((im.width * k, im.height * k), Image.NEAREST).resize((W, H), Image.LANCZOS).save(
    os.path.join(T, 'final', 'doom_sigil_ii.png'))

G = {  # 5 x 7
    'E': '11111 10000 10000 11110 10000 10000 11111', 'L': '10000 10000 10000 10000 10000 10000 11111',
    'C': '01111 10000 10000 10000 10000 10000 01111', 'T': '11111 00100 00100 00100 00100 00100 00100',
    'R': '11110 10001 10001 11110 10100 10010 10001', 'I': '11111 00100 00100 00100 00100 00100 11111',
    'H': '10001 10001 10001 11111 10001 10001 10001', 'G': '01111 10000 10000 10111 10001 10001 01111',
    'W': '10001 10001 10001 10101 10101 11011 10001', 'A': '01110 10001 10001 11111 10001 10001 10001',
    'Y': '10001 10001 01010 00100 00100 00100 00100', 'S': '01111 10000 10000 01110 00001 00001 11110',
}
cap = Image.open(os.path.join(PICS, 'electric_highways.png')).convert('RGB')
px = cap.load()
# the frame: the bright pixels' bounding box; everything inside it, clear of the line itself, goes black
bright = cap.convert('L').point(lambda v: 255 if v > 200 else 0)
row = [sum(1 for x in range(W) if bright.getpixel((x, y))) for y in range(H)]
col = [sum(1 for y in range(H) if bright.getpixel((x, y))) for x in range(W)]
ys = [y for y in range(H) if row[y] > 300]
xs = [x for x in range(W) if col[x] > 250]
x0, x1, y0, y1 = min(xs), max(xs), min(ys), max(ys)
print('frame', x0, y0, x1, y1)
d = ImageDraw.Draw(cap)
d.rectangle((x0 + 14, y0 + 14, x1 - 14, y1 - 14), fill=(0, 0, 0))


def line(text, cy, cell, color):
    wid = len(text) * 6 * cell - cell
    x = (x0 + x1 + 1 - wid) // 2
    y = cy - 7 * cell // 2
    for ch in text:
        for r, bits in enumerate(G[ch].split()):
            for c, b in enumerate(bits):
                if b == '1':
                    d.rectangle((x + c * cell, y + r * cell, x + (c + 1) * cell - 1, y + (r + 1) * cell - 1), fill=color)
        x += 6 * cell


mid = (y0 + y1) // 2
line('ELECTRIC', mid - 52, 9, (255, 255, 255))
line('HIGHWAYS', mid + 52, 9, (255, 255, 255))
cap.save(os.path.join(T, 'final', 'electric_highways.png'))
