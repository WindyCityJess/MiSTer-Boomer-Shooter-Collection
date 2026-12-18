#!/usr/bin/env python3
"""Render a top-down (or tilted) orthographic preview PNG of the worlds/clumps in RenderWare files.
A check that the geometry, texture coordinates, materials and textures are read correctly.
Needs numpy and Pillow (PC only; not part of the port).

Usage: rw_preview.py [-s size] [-t tilt_degrees] [-a up_axis xyz] [-n] <out.png> <file> [...]
  Textures are taken from every texture dictionary found in the given files.
  -n   no textures (vertex colors / material colors only)
"""
import math
import os
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import rwps2  # noqa: E402


def main():
    argv = sys.argv[1:]
    size, tilt, up, notex = 1024, 0.0, None, False
    while argv and argv[0].startswith("-"):
        o = argv.pop(0)
        if o == "-s":
            size = int(argv.pop(0))
        elif o == "-t":
            tilt = float(argv.pop(0))
        elif o == "-a":
            up = "xyz".index(argv.pop(0))
        elif o == "-n":
            notex = True
    out = argv.pop(0)
    texs, ms = {}, []
    for p in rwps2.gather(argv):
        with open(p, "rb") as f:
            d = f.read()
        if not notex:
            for t in rwps2.textures(d):
                rwps2.decode_texture(t)
                texs[t.name.lower()] = np.frombuffer(bytes(t.rgba), np.uint8).reshape(t.h, t.w, 4)
        ms += [m for m in rwps2.meshes(d, os.path.basename(p)) if m.verts and m.tris]
    allv = np.concatenate([np.array(m.verts, np.float32) for m in ms])
    lo, hi = allv.min(0), allv.max(0)
    ext = hi - lo
    if up is None:
        up = int(np.argmin(ext))
    ax = [a for a in range(3) if a != up]
    print("bounds min=%s max=%s  up axis=%s  meshes=%d tris=%d"
          % (lo.round(1), hi.round(1), "xyz"[up], len(ms), sum(len(m.tris) for m in ms)))

    ct, st = math.cos(math.radians(tilt)), math.sin(math.radians(tilt))

    def project(v):
        x, y, h = v[:, ax[0]], v[:, ax[1]], v[:, up]
        return np.stack([x, y * ct - h * st, h * ct + y * st], 1)   # screen x, screen y, depth (bigger = nearer)

    pall = project(allv)
    pmin, pmax = pall.min(0), pall.max(0)
    scale = (size - 8) / max(pmax[0] - pmin[0], pmax[1] - pmin[1])
    W = int((pmax[0] - pmin[0]) * scale) + 8
    H = int((pmax[1] - pmin[1]) * scale) + 8
    img = np.zeros((H, W, 3), np.float32)
    zbuf = np.full((H, W), -1e30, np.float32)

    for m in ms:
        v = project(np.array(m.verts, np.float32))
        sx = (v[:, 0] - pmin[0]) * scale + 4
        sy = (v[:, 1] - pmin[1]) * scale + 4
        sz = v[:, 2]
        uv = np.array(m.uvs, np.float32) if m.uvs else None
        # PS2 convention: a vertex color of 128 is full brightness
        col = (np.array(m.colors, np.float32)[:, :3] / 128.0) if m.colors else None
        for a, b, c, mat in m.tris:
            x0, x1, x2 = sx[a], sx[b], sx[c]
            y0, y1, y2 = sy[a], sy[b], sy[c]
            area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0)
            if abs(area) < 1e-6:
                continue
            xa, xb = max(int(min(x0, x1, x2)), 0), min(int(max(x0, x1, x2)) + 1, W - 1)
            ya, yb = max(int(min(y0, y1, y2)), 0), min(int(max(y0, y1, y2)) + 1, H - 1)
            if xa > xb or ya > yb:
                continue
            gx, gy = np.meshgrid(np.arange(xa, xb + 1) + 0.5, np.arange(ya, yb + 1) + 0.5)
            w1 = ((gx - x0) * (y2 - y0) - (x2 - x0) * (gy - y0)) / area
            w2 = ((x1 - x0) * (gy - y0) - (gx - x0) * (y1 - y0)) / area
            w0 = 1 - w1 - w2
            z = w0 * sz[a] + w1 * sz[b] + w2 * sz[c]
            zv = zbuf[ya:yb + 1, xa:xb + 1]
            inside = (w0 >= -1e-4) & (w1 >= -1e-4) & (w2 >= -1e-4) & (z > zv)
            if not inside.any():
                continue
            mcol, mtex = m.mats[mat] if mat < len(m.mats) else (b"\xff\xff\xff\xff", "")
            rgb = np.ones(gx.shape + (3,), np.float32) * (np.frombuffer(mcol[:3], np.uint8) / 255.0)
            tex = texs.get(mtex.lower()) if mtex else None
            alpha_ok = np.ones(gx.shape, bool)
            if tex is not None and uv is not None:
                u = w0 * uv[a, 0] + w1 * uv[b, 0] + w2 * uv[c, 0]
                t = w0 * uv[a, 1] + w1 * uv[b, 1] + w2 * uv[c, 1]
                th, tw = tex.shape[:2]
                tx = np.floor(u * tw).astype(int) % tw
                ty = np.floor(t * th).astype(int) % th
                texel = tex[ty, tx]
                rgb = rgb * (texel[..., :3] / 255.0)
                alpha_ok = texel[..., 3] > 32
            if col is not None:
                rgb = rgb * (w0[..., None] * col[a] + w1[..., None] * col[b] + w2[..., None] * col[c])
            inside &= alpha_ok
            sub = img[ya:yb + 1, xa:xb + 1]
            sub[inside] = rgb[inside]
            zv[inside] = z[inside]

    Image.fromarray((np.clip(img, 0, 1) * 255).astype(np.uint8)).save(out)
    print("wrote %s (%dx%d)" % (out, W, H))


if __name__ == "__main__":
    main()
