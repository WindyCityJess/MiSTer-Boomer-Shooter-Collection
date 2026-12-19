#!/usr/bin/env python3
"""Skinned characters of Alien Syndrome (PS2): skeleton, skin and animations from RenderWare 3.6 streams.

  rwchar.py info <model.dff>                              skeleton and skin summary
  rwchar.py anim <file.anm> [...]                         one line per animation
  rwchar.py preview <out.png> <model.dff> <file.anm> [t]  picture of the posed model at time t (0..1 of the length)
  rwchar.py pack <out.bin> <model.dff> <textures.rp2> <anm file or folder> [...]
                                                          character file for pinedra/as_view.c

Character file "ASC1" (little endian):
  "ASC1", u32 ntex, nverts, ntris, nbones, nanims
  per texture: u32 w, h, hasAlpha; w*h RGBA8
  per vertex:  f32 x,y,z,u,v; u8 r,g,b,a; u8 bone[4]; f32 weight[4]
  per triangle (sorted by texture): u16 a,b,c; s16 texture
  per bone:    s32 id, u32 flags (1 = pop, 2 = push), f32 inverse bind matrix[16] (rows: right, up, at, pos)
  per animation: char name[32], f32 duration, u32 nkeys[nbones], then for each bone its keys {f32 time, quat x,y,z,w, pos x,y,z}
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import rwps2  # noqa: E402
from rwps2 import chunks, find, STRUCT, EXTENSION, FRAMELIST, GEOMETRY, CLUMP, GEOMLIST  # noqa: E402

HANIM, SKIN, ANIM = 0x11E, 0x116, 0x1B
KEY = 36    # bytes per standard keyframe: time, quat xyzw, pos xyz, previous-frame offset


class Bone:
    def __init__(self, node_id, flags):
        self.id, self.flags, self.inv = node_id, flags, None


def read_skeleton(d, cs, ce):
    """Bones in hierarchy order from the first frame whose HAnim data lists the nodes."""
    fl = find(d, cs, ce, FRAMELIST)
    for cid, s, e, _ in chunks(d, *fl):
        if cid != EXTENSION:
            continue
        h = find(d, s, e, HANIM)
        if not h:
            continue
        ver, node_id, n = struct.unpack_from("<3i", d, h[0])
        if n:
            o = h[0] + 20
            return [Bone(*struct.unpack_from("<i4xI", d, o + i * 12)) for i in range(n)]
    return []


def read_skin(d, gs, ge, nverts):
    """(bone indices, weights, inverse bind matrices) of a Geometry, or None."""
    ex = find(d, gs, ge, EXTENSION)
    sk = find(d, *ex, SKIN) if ex else None
    if not sk:
        return None
    o = sk[0]
    nbones, nused, maxw = d[o], d[o + 1], d[o + 2]
    o += 4 + nused
    idx = [tuple(d[o + i * 4:o + i * 4 + 4]) for i in range(nverts)]
    o += nverts * 4
    wts = [struct.unpack_from("<4f", d, o + i * 16) for i in range(nverts)]
    o += nverts * 16
    inv = []
    for i in range(nbones):
        if nused == 0:
            o += 4
        mt = list(struct.unpack_from("<16f", d, o))
        mt[3], mt[7], mt[11], mt[15] = 0.0, 0.0, 0.0, 1.0     # the file leaves the last column unset
        inv.append(tuple(mt))
        o += 64
    return idx, wts, inv


def read_model(path):
    """The first skinned geometry of the first clump: (mesh, skin, bones)."""
    with open(path, "rb") as f:
        d = f.read()
    for cid, cs, ce, _ in chunks(d, 0, len(d)):
        if cid != CLUMP:
            continue
        bones = read_skeleton(d, cs, ce)
        gl = find(d, cs, ce, GEOMLIST)
        for c2, gs, ge, _ in chunks(d, *gl):
            if c2 != GEOMETRY:
                continue
            m = rwps2.read_geometry(d, gs, ge, os.path.basename(path))
            skin = read_skin(d, gs, ge, len(m.verts))
            if skin:
                for b, inv in zip(bones, skin[2]):
                    b.inv = inv
                return m, skin, bones
    raise SystemExit("no skinned geometry in " + path)


def read_anim(path):
    """(duration, [keys per node]) with keys = [(time, quat xyzw, pos xyz)], nodes in hierarchy order.

    Keys are stored in the order the player needs them. The first N keys (one per node, time 0) set the node
    count: N is the number of leading keys with time 0. Every later key carries the byte offset of the
    previous key of the same node.
    """
    with open(path, "rb") as f:
        d = f.read()
    a = find(d, 0, len(d), ANIM)
    ver, typ, nkeys, flags, dur = struct.unpack_from("<4if", d, a[0])
    if typ != 1:
        raise SystemExit("%s: keyframe type %d not supported" % (path, typ))
    o = a[0] + 20
    keys = [struct.unpack_from("<8fI", d, o + i * KEY) for i in range(nkeys)]
    n = 0
    while n < nkeys and keys[n][0] == 0.0:
        n += 1
    node = list(range(n))
    out = [[] for _ in range(n)]
    for i, k in enumerate(keys):
        if i >= n:
            node.append(node[k[8] // KEY])
        out[node[i]].append((k[0], k[1:5], k[5:8]))
    return dur, out


# ---------------------------------------------------------------- posing (the same math as as_view.c)

def quat_mat(q, t):
    """RenderWare matrix (rows right, up, at, pos; row vectors) from a unit quaternion and a translation."""
    x, y, z, w = q
    return [
        [1 - 2 * (y * y + z * z), 2 * (x * y + w * z), 2 * (x * z - w * y), 0.0],
        [2 * (x * y - w * z), 1 - 2 * (x * x + z * z), 2 * (y * z + w * x), 0.0],
        [2 * (x * z + w * y), 2 * (y * z - w * x), 1 - 2 * (x * x + y * y), 0.0],
        [t[0], t[1], t[2], 1.0]]


def mul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(4)) for j in range(4)] for i in range(4)]


def sample(keys, t):
    for i in range(1, len(keys)):
        if keys[i][0] >= t:
            k0, k1 = keys[i - 1], keys[i]
            f = (t - k0[0]) / (k1[0] - k0[0]) if k1[0] > k0[0] else 0.0
            q0, q1 = k0[1], k1[1]
            if sum(a * b for a, b in zip(q0, q1)) < 0:
                q1 = [-c for c in q1]
            q = [a + (b - a) * f for a, b in zip(q0, q1)]
            l = sum(c * c for c in q) ** 0.5 or 1.0
            return [c / l for c in q], [a + (b - a) * f for a, b in zip(k0[2], k1[2])]
    return keys[-1][1], keys[-1][2]


def pose(bones, anim, t, transposed=False):
    """World matrix of every bone at time t."""
    ident = [[float(i == j) for j in range(4)] for i in range(4)]
    parent, stack, out = ident, [], []
    for b, keys in zip(bones, anim):
        q, p = sample(keys, t)
        if transposed:
            q = [-q[0], -q[1], -q[2], q[3]]
        local = quat_mat(q, p)
        if b.flags & 2:
            stack.append(parent)
        m = mul(local, parent)
        out.append(m)
        parent = (stack.pop() if stack else ident) if b.flags & 1 else m
    return out


def skin_verts(m, skin, bones, mats):
    idx, wts, _ = skin
    final = [mul([list(b.inv[i * 4:i * 4 + 4]) for i in range(4)], w) for b, w in zip(bones, mats)]
    out = []
    for v, bi, bw in zip(m.verts, idx, wts):
        x = y = z = 0.0
        for k in range(4):
            if bw[k] == 0.0:
                continue
            f = final[bi[k]]
            x += bw[k] * (v[0] * f[0][0] + v[1] * f[1][0] + v[2] * f[2][0] + f[3][0])
            y += bw[k] * (v[0] * f[0][1] + v[1] * f[1][1] + v[2] * f[2][1] + f[3][1])
            z += bw[k] * (v[0] * f[0][2] + v[1] * f[1][2] + v[2] * f[2][2] + f[3][2])
        out.append((x, y, z))
    return out


def preview(out, model, anm, t):
    from PIL import Image, ImageDraw
    m, skin, bones = read_model(model)
    dur, anim = read_anim(anm)
    img = Image.new("RGB", (1200, 420), (20, 20, 30))
    dr = ImageDraw.Draw(img)
    views = [("bind pose", m.verts, 0), ("posed, front", None, 0), ("posed, side", None, 2), ("other quat sign", None, 0)]
    for n, (label, verts, axis) in enumerate(views):
        if verts is None:
            verts = skin_verts(m, skin, bones, pose(bones, anim, t * dur, transposed=(n == 3)))
        tris = sorted(m.tris, key=lambda tr: sum(verts[i][2 - axis] for i in tr[:3]))
        ox = 150 + n * 300
        for a, b, c, mat in tris:
            pts = [(ox + verts[i][axis] * 1.6, 380 - verts[i][1] * 1.6) for i in (a, b, c)]
            shade = 90 + (mat * 37) % 140
            dr.polygon(pts, fill=(shade, shade, 255 - shade), outline=None)
        dr.text((ox - 120, 5), label, fill=(255, 255, 255))
    img.save(out)
    print("wrote", out)


def pack(out, model, texfile, anms):
    m, skin, bones = read_model(model)
    idx, wts, _ = skin
    with open(texfile, "rb") as f:
        texs = list(rwps2.textures(f.read()))
    index = {}
    for i, t in enumerate(texs):
        rwps2.decode_texture(t)
        index[t.name.lower()] = i
    files = []
    for a in anms:
        if os.path.isdir(a):
            files += sorted(os.path.join(a, n) for n in os.listdir(a) if n.lower().endswith(".anm"))
        else:
            files.append(a)
    tris = []
    for a, b, c, mat in m.tris:
        tex = index.get(m.mats[mat][1].lower(), -1) if mat < len(m.mats) else -1
        tris.append((tex, a, b, c))
    tris.sort()
    with open(out, "wb") as f:
        f.write(b"ASC1" + struct.pack("<5I", len(texs), len(m.verts), len(tris), len(bones), len(files)))
        for t in texs:
            has_alpha = any(t.rgba[i] < 255 for i in range(3, len(t.rgba), 4))
            f.write(struct.pack("<3I", t.w, t.h, int(has_alpha)))
            f.write(bytes(t.rgba))
        for i, v in enumerate(m.verts):
            u, w = m.uvs[i] if m.uvs else (0.0, 0.0)
            c = m.colors[i] if m.colors else (255, 255, 255, 255)
            f.write(struct.pack("<5f4B4B4f", v[0], v[1], v[2], u, w, c[0], c[1], c[2], c[3], *idx[i], *wts[i]))
        for tex, a, b, c in tris:
            f.write(struct.pack("<3Hh", a, b, c, tex))
        for b in bones:
            f.write(struct.pack("<iI16f", b.id, b.flags, *b.inv))
        for p in files:
            dur, anim = read_anim(p)
            if len(anim) != len(bones):
                raise SystemExit("%s: %d nodes, the model has %d bones" % (p, len(anim), len(bones)))
            name = os.path.splitext(os.path.basename(p))[0].encode()[:31]
            f.write(name.ljust(32, b"\0") + struct.pack("<f", dur))
            f.write(struct.pack("<%dI" % len(anim), *[len(k) for k in anim]))
            for keys in anim:
                for t, q, pos in keys:
                    f.write(struct.pack("<8f", t, *q, *pos))
    print("wrote %s: %d textures, %d vertices, %d triangles, %d bones, %d animations, %d bytes"
          % (out, len(texs), len(m.verts), len(tris), len(bones), len(files), os.path.getsize(out)))


def main():
    a = sys.argv[1:]
    if len(a) >= 2 and a[0] == "info":
        m, skin, bones = read_model(a[1])
        idx, wts, inv = skin
        cols = m.colors or [(0, 0, 0, 0)]
        print("%d vertices, %d triangles, %d bones, %d materials" % (len(m.verts), len(m.tris), len(bones), len(m.mats)))
        print("bones (id flags):", " ".join("%d:%d" % (b.id, b.flags) for b in bones))
        print("max weights per vertex:", max(sum(1 for w in ws if w > 0) for ws in wts),
              " weight sums: %.3f..%.3f" % (min(map(sum, wts)), max(map(sum, wts))))
        print("max bone index:", max(max(i) for i in idx))
        print("vertex color range: r %d-%d g %d-%d b %d-%d a %d-%d" % tuple(
            f(c[k] for c in cols) for k in range(4) for f in (min, max)))
        xs, ys, zs = zip(*m.verts)
        print("bounds: x %.1f..%.1f  y %.1f..%.1f  z %.1f..%.1f" % (min(xs), max(xs), min(ys), max(ys), min(zs), max(zs)))
        print("materials:", [(tuple(c), t) for c, t in m.mats])
    elif len(a) >= 2 and a[0] == "anim":
        for p in a[1:]:
            dur, anim = read_anim(p)
            print("%-28s %.3f s (%.0f frames at 60), %d nodes, %d keys" % (
                os.path.basename(p), dur, dur * 60, len(anim), sum(map(len, anim))))
    elif len(a) >= 4 and a[0] == "preview":
        preview(a[1], a[2], a[3], float(a[4]) if len(a) > 4 else 0.0)
    elif len(a) >= 5 and a[0] == "pack":
        pack(a[1], a[2], a[3], a[4:])
    else:
        print(__doc__)


if __name__ == "__main__":
    main()
