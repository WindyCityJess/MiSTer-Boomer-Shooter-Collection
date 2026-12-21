#!/usr/bin/env python3
"""Reader for the RenderWare 3.6 (PS2) streams used by Alien Syndrome (Sega Classics Collection).

Library part: chunk walking, PS2 native textures, geometry (clumps) and worlds (BSP).
Command line:
  rwps2.py info <file> [...]            one line per texture / geometry / world sector found
  rwps2.py png  <outdir> <file> [...]   write every texture as <outdir>/<name>.png
  rwps2.py obj  <outdir> <file> [...]   write every world and clump as <outdir>/<file>.obj (+ .mtl)
Folders are searched for .rp2 .txd .dff .bsp files.
"""
import os
import struct
import sys
import zlib

STRUCT, STRING, EXTENSION, TEXTURE, MATERIAL, MATLIST = 0x01, 0x02, 0x03, 0x06, 0x07, 0x08
ATOMICSECT, PLANESECT, WORLD, FRAMELIST, GEOMETRY, CLUMP = 0x09, 0x0A, 0x0B, 0x0E, 0x0F, 0x10
ATOMIC, TEXNATIVE, TEXDICT, GEOMLIST = 0x14, 0x15, 0x16, 0x1A

# geometry / world format flags
F_TRISTRIP, F_POSITIONS, F_TEXTURED, F_PRELIT, F_NORMALS, F_LIGHT, F_MODULATE, F_TEXTURED2 = (
    0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80)
F_NATIVE = 0x01000000


# ---------------------------------------------------------------- chunks

def chunks(d, start, end):
    """Yield (id, payload_start, payload_end, version) for the chunks in d[start:end]."""
    o = start
    while o + 12 <= end:
        cid, size, ver = struct.unpack_from("<3I", d, o)
        if o + 12 + size > end:
            return
        yield cid, o + 12, o + 12 + size, ver
        o += 12 + size


def find(d, start, end, cid):
    for c, s, e, _ in chunks(d, start, end):
        if c == cid:
            return s, e
    return None


def cstr(d, s, e):
    return d[s:e].split(b"\0")[0].decode("latin-1")


# ---------------------------------------------------------------- PNG

def write_png(path, w, h, rgba):
    def chunk(tag, data):
        c = struct.pack(">I", len(data)) + tag + data
        return c + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
    raw = bytearray()
    row = w * 4
    for y in range(h):
        raw.append(0)
        raw += rgba[y * row:(y + 1) * row]
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)))
        f.write(chunk(b"IDAT", zlib.compress(bytes(raw), 6)))
        f.write(chunk(b"IEND", b""))


# ---------------------------------------------------------------- PS2 textures

# The paletted textures are stored the way the game uploads them: as a 32-bit image of
# (w/2 x h/2) for 8-bit or (w/2 x h/4) for 4-bit, which the GS then reads back as PSMT8/PSMT4.
# To decode, replay that: place the 32-bit words in GS memory, then read with the paletted layout.
_BT32 = ((0, 1, 4, 5, 16, 17, 20, 21), (2, 3, 6, 7, 18, 19, 22, 23),
         (8, 9, 12, 13, 24, 25, 28, 29), (10, 11, 14, 15, 26, 27, 30, 31))
_BT4 = ((0, 2, 8, 10), (1, 3, 9, 11), (4, 6, 12, 14), (5, 7, 13, 15),
        (16, 18, 24, 26), (17, 19, 25, 27), (20, 22, 28, 30), (21, 23, 29, 31))
_WA = (0, 1, 4, 5, 8, 9, 12, 13)      # words of the even pixel rows of a column
_WB = (2, 3, 6, 7, 10, 11, 14, 15)    # words of the odd pixel rows


def _gs_upload32(src, w32, h32, bw):
    """Return GS memory (bytes) after writing src as a w32 x h32 PSMCT32 image."""
    pages = bw * ((h32 + 31) >> 5)
    mem = bytearray(pages * 8192)
    n = len(src) // 4
    for y in range(h32):
        prow = (y >> 5) * bw
        bt = _BT32[(y >> 3) & 3]
        wt = _WB if (y & 1) else _WA
        col = ((y >> 1) & 3) * 16
        for x in range(w32):
            i = y * w32 + x
            if i >= n:
                break
            a = (((prow + (x >> 6)) * 32 + bt[(x >> 3) & 7]) * 64 + col + wt[x & 7]) * 4
            mem[a:a + 4] = src[i * 4:i * 4 + 4]
    return mem


def _col_word(x8, yy, column):
    """Word (0-15) and odd-byte flag for a paletted pixel inside a column."""
    lower = yy >= 2
    rot = lower != bool(column & 1)
    i = (x8 + 4) & 7 if rot else x8
    return (_WB if (yy & 1) else _WA)[i], 1 if lower else 0


def unswizzle8(src, w, h):
    bw = max(1, w >> 7)
    mem = _gs_upload32(src, max(1, w >> 1), max(1, h >> 1), bw)
    dst = bytearray(w * h)
    n = len(mem)
    for y in range(h):
        prow = (y >> 6) * bw
        bt = _BT32[(y >> 4) & 3]
        column = (y >> 2) & 3
        for x in range(w):
            word, odd = _col_word(x & 7, y & 3, column)
            a = (((prow + (x >> 7)) * 32 + bt[(x >> 4) & 7]) * 64 + column * 16 + word) * 4 \
                + odd + (2 if (x & 8) else 0)
            if a < n:
                dst[y * w + x] = mem[a]
    return dst


def _gs_upload16(src, w16, h16, bw):
    """Return GS memory after writing src as a w16 x h16 PSMCT16 image (page 64x64, blocks 16x8)."""
    pages = bw * ((h16 + 63) >> 6)
    mem = bytearray(pages * 8192)
    n = len(src) // 2
    for y in range(h16):
        prow = (y >> 6) * bw
        bt = _BT4[(y >> 3) & 7]
        wt = _WB if (y & 1) else _WA
        col = ((y >> 1) & 3) * 16
        for x in range(w16):
            i = y * w16 + x
            if i >= n:
                break
            a = (((prow + (x >> 6)) * 32 + bt[(x >> 4) & 3]) * 64 + col + wt[x & 7]) * 4 + (2 if (x & 8) else 0)
            mem[a:a + 2] = src[i * 2:i * 2 + 2]
    return mem


def unswizzle4(src, w, h):
    """4-bit texels are stored as the (w/2 x h/2) 16-bit image the game uploads.
    Returns one palette index per byte."""
    bw = max(1, w >> 7)
    mem = _gs_upload16(src, max(1, w >> 1), max(1, h >> 1), bw)
    dst = bytearray(w * h)
    n = len(mem)
    for y in range(h):
        prow = (y >> 7) * bw
        bt = _BT4[(y >> 4) & 7]
        column = (y >> 2) & 3
        for x in range(w):
            word, odd = _col_word(x & 7, y & 3, column)
            nib = ((x >> 3) & 3) * 2 + odd
            a = (((prow + (x >> 7)) * 32 + bt[(x >> 5) & 3]) * 64 + column * 16 + word) * 4 + (nib >> 1)
            if a < n:
                dst[y * w + x] = (mem[a] >> 4) if (nib & 1) else (mem[a] & 15)
    return dst


def alpha(a):
    return 255 if a >= 0x80 else a * 2


class Texture:
    def __init__(self):
        self.name = self.mask = ""
        self.w = self.h = self.depth = self.format = 0
        self.texel_size = self.pal_size = 0
        self.rgba = None
        self.note = ""


def read_texture_native(d, s, e):
    t = Texture()
    it = list(chunks(d, s, e))
    # Struct(platform, filter), String name, String mask, Struct{Struct header, Struct data}, Extension
    structs = [(a, b) for c, a, b, _ in it if c == STRUCT]
    strings = [(a, b) for c, a, b, _ in it if c == STRING]
    t.platform = d[structs[0][0]:structs[0][0] + 4]
    t.name = cstr(d, *strings[0])
    t.mask = cstr(d, *strings[1]) if len(strings) > 1 else ""
    inner = [(a, b) for c, a, b, _ in chunks(d, *structs[1]) if c == STRUCT]
    hs, he = inner[0]
    ds, de = inner[1]
    t.w, t.h, t.depth, t.format = struct.unpack_from("<4I", d, hs)
    t.tex0, t.tex1, t.miptbp1, t.miptbp2 = struct.unpack_from("<4Q", d, hs + 16)
    t.texel_size, t.pal_size, t.gpu_size, t.sky = struct.unpack_from("<4I", d, hs + 48)
    t.data = d[ds:de]
    return t


def decode_texture(t):
    """Fill t.rgba with the top mip level as RGBA8888."""
    w, h, depth = t.w, t.h, t.depth
    data = t.data
    # 0x20000: every level and the palette carry an 0x50-byte GIF header, and paletted texels
    # are in upload (swizzled) order. 0x10000 (one texture): no headers, plain order.
    has_hdr = bool(t.format & 0x20000)
    swizzled = has_hdr
    o = 0
    if has_hdr:
        o = 0x50
    npix = w * h
    tex = data[o:o + (npix * depth + 7) // 8]
    pal = None
    if depth <= 8:
        po = t.texel_size + (0x50 if has_hdr else 0)
        ncol = 256 if depth == 8 else 16
        praw = data[po:po + ncol * 4]
        pal = [praw[i * 4:i * 4 + 4] for i in range(len(praw) // 4)]
        pal += [b"\xff\x00\xff\xff"] * (ncol - len(pal))
        if depth == 8:  # CSM1 clut order: swap entries 8-15 with 16-23 in every block of 32
            for i in range(256):
                if (i & 0x18) == 8:
                    pal[i], pal[i + 8] = pal[i + 8], pal[i]
    out = bytearray(npix * 4)
    if depth == 8:
        if swizzled:
            tex = unswizzle8(tex, w, h)
        for i in range(min(npix, len(tex))):
            p = pal[tex[i]]
            out[i * 4:i * 4 + 4] = bytes((p[0], p[1], p[2], alpha(p[3])))
    elif depth == 4:
        if swizzled:
            idx = unswizzle4(tex, w, h)
        else:
            idx = bytearray(npix)
            for i in range(npix):
                b = tex[i >> 1] if (i >> 1) < len(tex) else 0
                idx[i] = (b >> 4) if (i & 1) else (b & 15)
        for i in range(npix):
            p = pal[idx[i]]
            out[i * 4:i * 4 + 4] = bytes((p[0], p[1], p[2], alpha(p[3])))
    elif depth == 32:
        for i in range(min(npix, len(tex) // 4)):
            out[i * 4:i * 4 + 4] = bytes((tex[i * 4], tex[i * 4 + 1], tex[i * 4 + 2], alpha(tex[i * 4 + 3])))
    elif depth == 24:
        for i in range(min(npix, len(tex) // 3)):
            out[i * 4:i * 4 + 4] = bytes((tex[i * 3], tex[i * 3 + 1], tex[i * 3 + 2], 255))
    elif depth == 16:
        for i in range(min(npix, len(tex) // 2)):
            v = tex[i * 2] | (tex[i * 2 + 1] << 8)
            out[i * 4:i * 4 + 4] = bytes((((v & 31) * 255) // 31, (((v >> 5) & 31) * 255) // 31,
                                          (((v >> 10) & 31) * 255) // 31, 255 if v & 0x8000 else 0))
    else:
        t.note += " depth-%d-not-handled" % depth
    t.rgba = out
    return t


def textures(d):
    """Yield every Texture in every texture dictionary of the stream."""
    for cid, s, e, _ in chunks(d, 0, len(d)):
        if cid == TEXDICT:
            for c2, s2, e2, _ in chunks(d, s, e):
                if c2 == TEXNATIVE:
                    yield read_texture_native(d, s2, e2)


# ---------------------------------------------------------------- materials

def read_matlist(d, s, e):
    """Return [(rgba, texture_name)] for a MaterialList."""
    mats = []
    for cid, s2, e2, _ in chunks(d, s, e):
        if cid != MATERIAL:
            continue
        st = find(d, s2, e2, STRUCT)
        col = d[st[0] + 4:st[0] + 8]
        tex = ""
        tx = find(d, s2, e2, TEXTURE)
        if tx:
            sn = find(d, tx[0], tx[1], STRING)
            tex = cstr(d, *sn) if sn else ""
        mats.append((col, tex))
    return mats


# ---------------------------------------------------------------- geometry

class Mesh:
    def __init__(self, name):
        self.name = name
        self.verts = []      # (x, y, z)
        self.uvs = []        # (u, v) or empty
        self.uvs2 = []       # the second set of (u, v), or empty
        self.normals = []    # (x, y, z) or empty
        self.colors = []     # (r, g, b, a) or empty
        self.tris = []       # (a, b, c, material)
        self.mats = []       # (rgba, texture)
        self.flags = 0


def read_geometry(d, s, e, name):
    m = Mesh(name)
    st, se = find(d, s, e, STRUCT)
    flags, ntris, nverts, nmorph = struct.unpack_from("<4I", d, st)
    m.flags = flags
    o = st + 16
    ml = find(d, s, e, MATLIST)
    if ml:
        m.mats = read_matlist(d, *ml)
    if flags & F_NATIVE:
        m.note = "native"
        return m
    if flags & F_PRELIT:
        m.colors = [tuple(d[o + i * 4:o + i * 4 + 4]) for i in range(nverts)]
        o += nverts * 4
    nsets = (flags >> 16) & 0xFF
    if nsets == 0:
        nsets = 2 if flags & F_TEXTURED2 else (1 if flags & F_TEXTURED else 0)
    for k in range(nsets):
        uv = struct.unpack_from("<%df" % (nverts * 2), d, o)
        if k == 0:
            m.uvs = [(uv[i * 2], uv[i * 2 + 1]) for i in range(nverts)]
        elif k == 1:                             # the second set: what a dual-pass material effect draws with
            m.uvs2 = [(uv[i * 2], uv[i * 2 + 1]) for i in range(nverts)]
        o += nverts * 8
    for i in range(ntris):
        v2, v1, mat, v3 = struct.unpack_from("<4H", d, o + i * 8)
        m.tris.append((v1, v2, v3, mat))
    o += ntris * 8
    # first morph target: sphere(4f), hasVerts, hasNormals, verts, normals
    has_v, has_n = struct.unpack_from("<2I", d, o + 16)
    o += 24
    if has_v:
        v = struct.unpack_from("<%df" % (nverts * 3), d, o)
        m.verts = [(v[i * 3], v[i * 3 + 1], v[i * 3 + 2]) for i in range(nverts)]
        o += nverts * 12
    if has_n:
        v = struct.unpack_from("<%df" % (nverts * 3), d, o)
        m.normals = [(v[i * 3], v[i * 3 + 1], v[i * 3 + 2]) for i in range(nverts)]
    return m


def clump_meshes(d, s, e, name):
    gl = find(d, s, e, GEOMLIST)
    out = []
    if gl:
        n = 0
        for cid, s2, e2, _ in chunks(d, *gl):
            if cid == GEOMETRY:
                out.append(read_geometry(d, s2, e2, "%s_g%d" % (name, n)))
                n += 1
    return out


# ---------------------------------------------------------------- world (BSP)

def read_atomic_section(d, s, e, wflags, mats, name):
    m = Mesh(name)
    m.flags = wflags
    m.mats = mats
    st, se = find(d, s, e, STRUCT)
    base, ntris, nverts = struct.unpack_from("<3I", d, st)
    o = st + 12 + 24 + 8   # bbox (6 floats), collision-sector flag, unused
    if wflags & F_NATIVE:
        m.note = "native"
        return m
    v = struct.unpack_from("<%df" % (nverts * 3), d, o)
    m.verts = [(v[i * 3], v[i * 3 + 1], v[i * 3 + 2]) for i in range(nverts)]
    o += nverts * 12
    if wflags & F_NORMALS:
        o += nverts * 4
    if wflags & F_PRELIT:
        m.colors = [tuple(d[o + i * 4:o + i * 4 + 4]) for i in range(nverts)]
        o += nverts * 4
    nsets = (wflags >> 16) & 0xFF
    if nsets == 0:
        nsets = 2 if wflags & F_TEXTURED2 else (1 if wflags & F_TEXTURED else 0)
    for k in range(nsets):
        uv = struct.unpack_from("<%df" % (nverts * 2), d, o)
        if k == 0:
            m.uvs = [(uv[i * 2], uv[i * 2 + 1]) for i in range(nverts)]
        o += nverts * 8
    m.leftover = se - (o + ntris * 8)
    for i in range(ntris):
        a, b, c, mat = struct.unpack_from("<4H", d, o + i * 8)
        m.tris.append((a, b, c, base + mat))
    return m


def world_meshes(d, s, e, name):
    st, se = find(d, s, e, STRUCT)
    wflags = struct.unpack_from("<I", d, st + 36)[0]
    ml = find(d, s, e, MATLIST)
    mats = read_matlist(d, *ml) if ml else []
    out = []

    def walk(s2, e2):
        for cid, a, b, _ in chunks(d, s2, e2):
            if cid == PLANESECT:
                walk(a, b)
            elif cid == ATOMICSECT:
                out.append(read_atomic_section(d, a, b, wflags, mats, "%s_s%d" % (name, len(out))))
    walk(s, e)
    return out, wflags


def meshes(d, name):
    """Every mesh in the stream: world sectors and clump geometries."""
    out = []
    nw = nc = 0
    for cid, s, e, _ in chunks(d, 0, len(d)):
        if cid == WORLD:
            ms, _ = world_meshes(d, s, e, "%s_w%d" % (name, nw))
            out += ms
            nw += 1
        elif cid == CLUMP:
            out += clump_meshes(d, s, e, "%s_c%d" % (name, nc))
            nc += 1
    return out


def write_obj(path, ms, texdir="."):
    mtl = os.path.splitext(path)[0] + ".mtl"
    seen = {}
    with open(path, "w") as f:
        f.write("mtllib %s\n" % os.path.basename(mtl))
        vbase = 1
        for m in ms:
            if not m.verts:
                continue
            f.write("o %s\n" % m.name)
            for i, v in enumerate(m.verts):
                if m.colors:
                    c = m.colors[i]
                    f.write("v %.5f %.5f %.5f %.4f %.4f %.4f\n" % (v[0], v[1], v[2], c[0] / 255, c[1] / 255, c[2] / 255))
                else:
                    f.write("v %.5f %.5f %.5f\n" % v)
            for uv in m.uvs:
                f.write("vt %.6f %.6f\n" % (uv[0], 1.0 - uv[1]))
            cur = None
            for a, b, c, mat in m.tris:
                if mat != cur:
                    cur = mat
                    col, tex = m.mats[mat] if mat < len(m.mats) else (b"\xff\xff\xff\xff", "")
                    key = tex or "color_%02x%02x%02x" % (col[0], col[1], col[2])
                    seen[key] = (col, tex)
                    f.write("usemtl %s\n" % key)
                if m.uvs:
                    f.write("f %d/%d %d/%d %d/%d\n" % (a + vbase, a + vbase, b + vbase, b + vbase, c + vbase, c + vbase))
                else:
                    f.write("f %d %d %d\n" % (a + vbase, b + vbase, c + vbase))
            vbase += len(m.verts)
    with open(mtl, "w") as f:
        for key, (col, tex) in sorted(seen.items()):
            f.write("newmtl %s\nKd %.4f %.4f %.4f\n" % (key, col[0] / 255, col[1] / 255, col[2] / 255))
            if tex:
                f.write("map_Kd %s/%s.png\n" % (texdir, tex))
            f.write("\n")


# ---------------------------------------------------------------- command line

def gather(args):
    files = []
    for a in args:
        if os.path.isdir(a):
            for root, _, names in os.walk(a):
                files += [os.path.join(root, n) for n in sorted(names)
                          if os.path.splitext(n)[1].lower() in (".rp2", ".txd", ".dff", ".bsp")]
        else:
            files.append(a)
    return files


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 1
    mode = sys.argv[1]
    if mode == "info":
        for p in gather(sys.argv[2:]):
            with open(p, "rb") as f:
                d = f.read()
            for t in textures(d):
                print("TEX  %-40s %-20s %4dx%-4d d=%-2d fmt=%08x texel=%-7d pal=%-5d data=%-7d %s"
                      % (os.path.basename(p), t.name, t.w, t.h, t.depth, t.format, t.texel_size,
                         t.pal_size, len(t.data), t.platform))
            for m in meshes(d, os.path.basename(p)):
                print("MESH %-44s flags=%08x verts=%-5d tris=%-5d uvs=%-5d cols=%-5d mats=%d%s %s"
                      % (m.name, m.flags, len(m.verts), len(m.tris), len(m.uvs), len(m.colors), len(m.mats),
                         " leftover=%d" % m.leftover if hasattr(m, "leftover") else "", getattr(m, "note", "")))
        return 0
    outdir = sys.argv[2]
    os.makedirs(outdir, exist_ok=True)
    n = 0
    for p in gather(sys.argv[3:]):
        with open(p, "rb") as f:
            d = f.read()
        if mode == "png":
            for t in textures(d):
                decode_texture(t)
                write_png(os.path.join(outdir, t.name + ".png"), t.w, t.h, t.rgba)
                n += 1
                if t.note:
                    print("%s:%s" % (t.name, t.note))
        elif mode == "obj":
            ms = [m for m in meshes(d, os.path.basename(p)) if m.verts]
            if ms:
                write_obj(os.path.join(outdir, os.path.basename(p) + ".obj"), ms)
                n += 1
    print("wrote %d file(s) to %s" % (n, outdir))
    return 0


if __name__ == "__main__":
    sys.exit(main())
