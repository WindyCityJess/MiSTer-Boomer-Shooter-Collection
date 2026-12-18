#!/usr/bin/env python3
"""Print the chunk tree of a RenderWare 3 binary stream (.rp2 .dff .anm .txd .bsp ...).

Usage: rw_dump.py [-d maxdepth] [-x] <file> [...]
  -d N   stop printing below depth N (default 6)
  -x     show the first 32 bytes of every leaf chunk
"""
import struct
import sys

NAMES = {
    0x01: "Struct", 0x02: "String", 0x03: "Extension", 0x05: "Camera", 0x06: "Texture",
    0x07: "Material", 0x08: "MaterialList", 0x09: "AtomicSection", 0x0A: "PlaneSection",
    0x0B: "World", 0x0C: "Spline", 0x0D: "Matrix", 0x0E: "FrameList", 0x0F: "Geometry",
    0x10: "Clump", 0x12: "Light", 0x13: "UnicodeString", 0x14: "Atomic", 0x15: "TextureNative",
    0x16: "TexDictionary", 0x1A: "GeometryList", 0x1B: "Anim", 0x1C: "Team", 0x1E: "DeltaMorphAnim",
    0x1F: "RightToRender", 0x20: "MTEffectNative", 0x21: "MTEffectDict", 0x22: "TeamDict",
    0x23: "PlatformIndepTexDict", 0x24: "TableOfContents", 0x25: "ParticleStdGlobal", 0x26: "AltPipe",
    0x27: "PIPeds", 0x28: "PatchMesh", 0x29: "ChunkGroupStart", 0x2A: "ChunkGroupEnd",
    0x2B: "UVAnimDict", 0x2C: "CollTree",
    0x105: "MorphPLG", 0x116: "SkinPLG", 0x118: "ParticlesPLG", 0x11D: "CollisionPLG",
    0x11E: "HAnimPLG", 0x11F: "UserDataPLG", 0x120: "MatEffectsPLG", 0x122: "DMorphPLG",
    0x124: "PatchPLG", 0x127: "LODAtomicPLG", 0x12A: "PTankPLG", 0x135: "UVAnimPLG",
    0x50E: "BinMeshPLG", 0x510: "NativeDataPLG", 0x511: "VertexFmtPLG", 0x1B0: "2dAnim?",
}
# chunks whose payload is itself a list of chunks
CONTAINERS = {0x03, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0E, 0x0F, 0x10, 0x14, 0x15, 0x16, 0x1A, 0x2B}


def chunks(d, start, end):
    o = start
    while o + 12 <= end:
        cid, size, ver = struct.unpack_from("<3I", d, o)
        if o + 12 + size > end:
            yield o, cid, end - o - 12, ver, True
            return
        yield o, cid, size, ver, False
        o += 12 + size


def name(cid):
    return NAMES.get(cid, "0x%X" % cid)


def dump(d, start, end, depth, maxdepth, hexleaf, counts):
    for o, cid, size, ver, bad in chunks(d, start, end):
        counts[name(cid)] = counts.get(name(cid), 0) + 1
        if depth <= maxdepth:
            extra = ""
            if cid in (0x02, 0x29) and size:
                extra = " " + repr(d[o + 12:o + 12 + min(size, 48)].split(b"\0")[0].decode("latin-1"))
            elif hexleaf and cid not in CONTAINERS:
                extra = " " + d[o + 12:o + 12 + min(size, 32)].hex(" ")
            print("%s%-16s @%07x size=%-8d ver=%08x%s%s"
                  % ("  " * depth, name(cid), o, size, ver, " TRUNCATED" if bad else "", extra))
        if cid in CONTAINERS and not bad:
            dump(d, o + 12, o + 12 + size, depth + 1, maxdepth, hexleaf, counts)


def main():
    argv = sys.argv[1:]
    maxdepth = 6
    if "-d" in argv:
        i = argv.index("-d")
        maxdepth = int(argv[i + 1])
        del argv[i:i + 2]
    hexleaf = "-x" in argv
    for p in [a for a in argv if not a.startswith("-")]:
        with open(p, "rb") as f:
            d = f.read()
        print("== %s (%d bytes)" % (p, len(d)))
        counts = {}
        dump(d, 0, len(d), 0, maxdepth, hexleaf, counts)
        print("   totals: " + ", ".join("%s=%d" % kv for kv in sorted(counts.items(), key=lambda x: -x[1])))


if __name__ == "__main__":
    main()
