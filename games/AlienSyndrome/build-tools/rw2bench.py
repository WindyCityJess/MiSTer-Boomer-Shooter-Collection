#!/usr/bin/env python3
"""Pack a stage's world geometry and textures into the simple scene file read by bench/swr_bench.c
(in this folder).

Usage: rw2bench.py <out.bin> <file.rp2> [...]
Layout (little endian): "ASB1", u32 ntex, u32 nmesh;
  per texture: u32 w, h, then w*h u16 RGB565; a texture with transparent texels (the grating floors of stages
  1 to 5, which the game blends over what lies below) has bit 31 of w set and w*h bytes of alpha after the colors;
  per mesh: u32 nverts, ntris, f32 bbox[6], nverts * {f32 x,y,z,u,v; u8 r,g,b,0}, ntris * {u16 a,b,c; s16 texture}.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import rwps2  # noqa: E402


def main():
    out = sys.argv[1]
    texs, ms = [], []
    index = {}
    for p in rwps2.gather(sys.argv[2:]):
        with open(p, "rb") as f:
            d = f.read()
        for t in rwps2.textures(d):
            rwps2.decode_texture(t)
            index[t.name.lower()] = len(texs)
            texs.append(t)
        ms += [m for m in rwps2.meshes(d, os.path.basename(p)) if m.verts and m.tris]
    with open(out, "wb") as f:
        f.write(b"ASB1" + struct.pack("<II", len(texs), len(ms)))
        for t in texs:
            alpha = bytes(t.rgba[3::4])
            has_alpha = min(alpha) < 255
            f.write(struct.pack("<II", t.w | (0x80000000 if has_alpha else 0), t.h))
            px = bytearray(t.w * t.h * 2)
            for i in range(t.w * t.h):
                r, g, b = t.rgba[i * 4], t.rgba[i * 4 + 1], t.rgba[i * 4 + 2]
                struct.pack_into("<H", px, i * 2, ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3))
            f.write(px)
            if has_alpha:
                f.write(alpha)
        ntri = 0
        for m in ms:
            xs, ys, zs = zip(*m.verts)
            f.write(struct.pack("<II6f", len(m.verts), len(m.tris), min(xs), min(ys), min(zs), max(xs), max(ys), max(zs)))
            for i, v in enumerate(m.verts):
                u, w = m.uvs[i] if m.uvs else (0.0, 0.0)
                c = m.colors[i] if m.colors else (128, 128, 128, 255)
                f.write(struct.pack("<5f4B", v[0], v[1], v[2], u, w, c[0], c[1], c[2], 0))
            for a, b, c, mat in m.tris:
                tex = index.get(m.mats[mat][1].lower(), -1) if mat < len(m.mats) else -1
                f.write(struct.pack("<3Hh", a, b, c, tex))
            ntri += len(m.tris)
    print("wrote %s: %d textures, %d meshes, %d triangles, %d bytes" % (out, len(texs), len(ms), ntri, os.path.getsize(out)))


if __name__ == "__main__":
    main()
