"""make_metalhud_spr.py REWOLF_DIR: the metal frame behind health and armour as GoldSrc sprites, for the Pinedra build.

Rewolf's client shows the frame as a VGUI image (gfx/vgui/640_metalhud.tga, 640_metalhud_small.tga), which FreeVGUI
did not show on the MiSTer; the open SDK's client has a sprite fallback (sprites/metalhud.spr, metalhud_small.spr)
that the retail data never had. This writes those two sprites from your own copy's TGAs: 8-bit, alpha-tested
(palette index 255 is see-through), one frame. patch_arm.py makes the client always draw them.
The sprites are game art made from your game data: they stay out of the repository.
WindyCityJess, 2026-12-19. Written with the assistance of AI."""
import os, struct, sys
from PIL import Image

rw = sys.argv[1]


def write_spr(tga, out):
    im = Image.open(tga).convert('RGBA')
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
    write_spr(os.path.join(rw, 'gfx', 'vgui', '640_%s.tga' % name), os.path.join(rw, 'sprites', '%s.spr' % name))
