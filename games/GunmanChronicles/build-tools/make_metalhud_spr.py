"""make_metalhud_spr.py REWOLF_DIR: the metal frame behind health and armour as GoldSrc sprites, for the Pinedra build.

Rewolf's client shows the frame as a VGUI image (gfx/vgui/640_metalhud.tga, 640_metalhud_small.tga), which FreeVGUI
did not show on the MiSTer; the open SDK's client has a sprite fallback (sprites/metalhud.spr, metalhud_small.spr)
that the retail data never had. This writes those two sprites from your own copy's TGAs: 8-bit, alpha-tested
(palette index 255 is see-through), one frame; and the solid black backing of their windows (metalhud_back.spr,
metalhud_small_back.spr), which the client draws before the numbers and the pulse graph, the casing after them.
patch_arm.py makes the client always draw them.
The sprites are game art made from your game data: they stay out of the repository.
WindyCityJess, 2026-12-19. Written with the assistance of AI."""
import os, struct, sys
from PIL import Image

rw = sys.argv[1]


def windows_back(im):
    """The casing's windows are as see-through in the TGA as the area around it (alpha 0, black), and the casing is
    drawn over the numbers and the pulse graph: so a second picture, drawn first, holds the windows alone, solid black
    (Jess, 2026-12-19: a see-through HUD background is not right). Only what is reached from the picture's edge
    through see-through pixels is outside; the see-through pixels the frame encloses are its windows."""
    w, h = im.size
    a = im.getchannel('A').load()
    outside = bytearray(w * h)
    stack = [(x, y) for x in range(w) for y in (0, h - 1)] + [(x, y) for y in range(h) for x in (0, w - 1)]
    while stack:
        x, y = stack.pop()
        if x < 0 or y < 0 or x >= w or y >= h or outside[y * w + x] or a[x, y] >= 128:
            continue
        outside[y * w + x] = 1
        stack += [(x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)]
    back = Image.new('RGBA', (w, h), (0, 0, 0, 0))
    bp = back.load()
    n = 0
    for y in range(h):
        for x in range(w):
            if a[x, y] < 128 and not outside[y * w + x]:
                bp[x, y] = (0, 0, 0, 255)
                n += 1
    print('  %d window pixels in the backing' % n)
    return back


def write_spr(im, out):
    w, h = im.size
    alpha = im.getchannel('A')
    rgb = im.convert('RGB')
    # 255 colours for the opaque pixels, index 255 for the see-through ones
    q = rgb.quantize(colors=255, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    pal = q.getpalette()[:255 * 3]
    pal += [0] * (255 * 3 - len(pal)) + [0, 0, 255]  # index 255: the transparent colour (blue, as Valve's tools)
    px = bytearray(q.tobytes())
    a = alpha.tobytes()
    for i in range(w * h):
        if a[i] < 128:
            px[i] = 255
    radius = ((w / 2) ** 2 + (h / 2) ** 2) ** 0.5
    hdr = struct.pack('<4siiifiiifi', b'IDSP', 2, 2, 3, radius, w, h, 1, 0.0, 0)  # VP_PARALLEL, ALPHTEST
    frame = struct.pack('<iiiii', 0, -(w // 2), h // 2, w, h)  # SPR_SINGLE, origin, size
    with open(out, 'wb') as f:
        f.write(hdr + struct.pack('<H', 256) + bytes(pal) + frame + bytes(px))
    print('%s: %dx%d' % (out, w, h))


os.makedirs(os.path.join(rw, 'sprites'), exist_ok=True)
for name in ('metalhud', 'metalhud_small'):
    im = Image.open(os.path.join(rw, 'gfx', 'vgui', '640_%s.tga' % name)).convert('RGBA')
    write_spr(im, os.path.join(rw, 'sprites', '%s.spr' % name))                 # the casing, drawn last
    write_spr(windows_back(im), os.path.join(rw, 'sprites', '%s_back.spr' % name))  # its windows, drawn first
