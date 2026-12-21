#!/usr/bin/env python3
"""Pack a stage's world geometry and textures into the simple scene file read by bench/swr_bench.c
(in this folder).

Usage: rw2bench.py <out.bin> <file.rp2> [...]
Layout (little endian): "ASB1", u32 ntex, u32 nmesh;
  per texture: u32 w, h, then w*h u16 RGB565; a texture with transparent texels (the grating floors of stages
  1 to 5, which the game blends over what lies below) has bit 31 of w set and w*h bytes of alpha after the colors;
  per mesh: u32 nverts, ntris, f32 bbox[6], nverts * {f32 x,y,z,u,v; u8 r,g,b,0}, ntris * {u16 a,b,c; s16 texture};
  then, when a world's materials have UV animations (RenderWare's rpUVAnim: the running lamps of stage 2, the pools
  of the stage 5 boss room, ...): "UVA1", u32 count, per animation: u32 texture number, f32 duration, u32 nkeys,
  nkeys * {f32 time, angle, scale u, scale v, move u, move v}. A material with an animation gets a texture number
  of its own (written as width 0 and, in place of the height, the number of the texture whose picture it shares),
  so that two materials can move the same picture differently.
  Older programs stop reading after the meshes.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import rwps2  # noqa: E402
import rwchar  # noqa: E402


def uv_anims(d):
    """{name: (duration, [(time, angle, scale u, scale v, move u, move v)])} of a file's UV animation dictionary:
    the keys of the base texture's channel (see rwchar.read_uvanims for the layout)."""
    out = {}
    for cid, s, e, _ in rwchar.chunks(d, 0, len(d)):
        if cid != rwchar.UVANIMDICT:
            continue
        for c2, s2, e2, _ in rwchar.chunks(d, s, e):
            if c2 != rwchar.ANIM:
                continue
            _ver, typ, nkeys, _flags, dur = struct.unpack_from("<4if", d, s2)
            name = d[s2 + 24:s2 + 56].split(b"\0")[0].decode("latin-1")
            chan = struct.unpack_from("<8I", d, s2 + 56)
            if typ != 0x1C1:
                continue
            keys = [struct.unpack_from("<7fI", d, s2 + 88 + i * 32) for i in range(nkeys)]
            n = 0
            while n < nkeys and keys[n][0] == 0.0:
                n += 1
            node = list(range(n))
            per = [[] for _ in range(n)]
            for i, k in enumerate(keys):
                if i >= n:
                    node.append(node[k[7]] if k[7] < len(node) else 0)
                per[node[i]].append((k[0], k[1], k[2], k[3], k[5], k[6]))
            for i in range(n):
                if (chan[i] if i < 8 else i) == 0:
                    out[name] = (dur, per[i])
    return out


def world_anim_names(d):
    """the UV animation's name (or "") of every material of the file's first world, in the material list's order"""
    for cid, s, e, _ in rwchar.chunks(d, 0, len(d)):
        if cid == 0x0B:
            return [(x["anim"] if x and x["kind"] == rwchar.FX_UV else "") for x in rwchar.read_matfx(d, s, e)]
    return []


def main():
    out = sys.argv[1]
    texs, ms = [], []
    index = {}
    anims = []                      # (texture number, duration, keys)
    for p in rwps2.gather(sys.argv[2:]):
        with open(p, "rb") as f:
            d = f.read()
        for t in rwps2.textures(d):
            rwps2.decode_texture(t)
            index[t.name.lower()] = len(texs)
            texs.append(t)
        new = [m for m in rwps2.meshes(d, os.path.basename(p)) if m.verts and m.tris]
        ua = uv_anims(d)
        names = world_anim_names(d) if ua else []
        for m in new:
            m.anim_slot = {}        # material number -> texture number of its own
            for mat, an in enumerate(names):
                if an in ua and mat < len(m.mats) and m.mats[mat][1].lower() in index:
                    key = (m.mats[mat][1].lower(), an)
                    if key not in index:
                        index[key] = len(texs)
                        texs.append(texs[index[key[0]]])
                        anims.append((index[key], ua[an][0], ua[an][1]))
                    m.anim_slot[mat] = index[key]
        ms += new
    # an animated material's texture number refers to the picture's own number: width 0, that number, no texels
    refers = {index[k]: index[k[0]] for k in index if isinstance(k, tuple)}
    with open(out, "wb") as f:
        f.write(b"ASB1" + struct.pack("<II", len(texs), len(ms)))
        for ti, t in enumerate(texs):
            if ti in refers:
                f.write(struct.pack("<II", 0, refers[ti]))
                continue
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
                tex = getattr(m, "anim_slot", {}).get(mat, tex)
                f.write(struct.pack("<3Hh", a, b, c, tex))
            ntri += len(m.tris)
        if anims:
            f.write(b"UVA1" + struct.pack("<I", len(anims)))
            for slot, dur, keys in anims:
                f.write(struct.pack("<IfI", slot, dur, len(keys)))
                for k in keys:
                    f.write(struct.pack("<6f", *k))
            print("   %d UV animations (texture numbers %s)" % (len(anims), ", ".join(str(a[0]) for a in anims)))
    print("wrote %s: %d textures, %d meshes, %d triangles, %d bytes" % (out, len(texs), len(ms), ntri, os.path.getsize(out)))


if __name__ == "__main__":
    main()
