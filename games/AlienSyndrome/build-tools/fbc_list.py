#!/usr/bin/env python3
"""List or unpack Alien Syndrome (PS2, Sega Classics Collection) .FBC containers.

Usage:
  fbc_list.py <file-or-folder> [...]            list every entry, nested containers included
  fbc_list.py -s <file-or-folder> [...]         summary only: entry counts by type
  fbc_list.py -x <outdir> <file-or-folder> ...  unpack every entry to <outdir>/<FILE>/<nested>/<name>

Container layout (little endian), worked out from the files:
  +0  u16 0x000A, u16 0x0006, u16 0, u16 count
  +8  u32 offset of table A (data)   count * u32, each relative to the start of table A, 0 = empty slot
  +12 u32 offset of table B (sizes)  count * u32, each relative to the start of table B, points at a u32 size
  +16 u32 offset of table C (names)  count * u32, each relative to the start of table C, points at a C string
Everything is padded to 16 bytes with ASCII '0'. An entry whose name ends in .fbc is another container.
The other entries are RenderWare 3 binary streams (PS2): .rp2 texture dictionaries, .dff clumps,
.anm animations, .spl splines, plus a few raw tables.
"""
import collections
import os
import struct
import sys

RW_CHUNKS = {
    0x01: "Struct", 0x02: "String", 0x03: "Extension", 0x05: "Camera", 0x06: "Texture",
    0x07: "Material", 0x08: "MaterialList", 0x09: "AtomicSection", 0x0A: "PlaneSection",
    0x0B: "World", 0x0C: "Spline", 0x0D: "Matrix", 0x0E: "FrameList", 0x0F: "Geometry",
    0x10: "Clump", 0x12: "Light", 0x14: "Atomic", 0x15: "TextureNative", 0x16: "TexDictionary",
    0x1A: "GeometryList", 0x1B: "Anim", 0x1C: "Team", 0x1E: "DeltaMorphAnim", 0x23: "Collision?",
    0x24: "2dStuff?", 0x29: "ChunkGroupStart", 0x2A: "ChunkGroupEnd", 0x2B: "UVAnimDict",
}


def is_fbc(d):
    return len(d) >= 20 and d[:6] == b"\x0a\x00\x06\x00\x00\x00"


def kind(d):
    """Short description of an entry from its first bytes."""
    if is_fbc(d):
        return "FBC"
    if len(d) >= 12:
        cid, size, ver = struct.unpack_from("<3I", d, 0)
        if cid in RW_CHUNKS and size <= len(d) and (ver >> 16) in (0x1803, 0x1C02, 0x1400, 0x1003, 0x0C02, 0x1005):
            return "RW:" + RW_CHUNKS[cid]
    return "raw"


def parse(d):
    """Return [(index, name, bytes)] for a container; empty slots are skipped."""
    count = struct.unpack_from("<H", d, 6)[0]
    ta, tb, tc = struct.unpack_from("<3I", d, 8)
    out = []
    for i in range(count):
        a = struct.unpack_from("<I", d, ta + 4 * i)[0]
        b = struct.unpack_from("<I", d, tb + 4 * i)[0]
        c = struct.unpack_from("<I", d, tc + 4 * i)[0]
        if not a:
            continue
        size = struct.unpack_from("<I", d, tb + b)[0] if b else 0
        no = tc + c
        name = d[no:d.index(b"\0", no)].decode("latin-1") if c else "entry%03d" % i
        out.append((i, name, d[ta + a:ta + a + size]))
    return out


def walk(d, path, visit):
    for i, name, blob in parse(d):
        p = path + [name]
        visit(i, p, blob)
        if is_fbc(blob):
            walk(blob, p, visit)


def main():
    argv = sys.argv[1:]
    summary = "-s" in argv
    outdir = None
    if "-x" in argv:
        outdir = argv[argv.index("-x") + 1]
        argv.remove(outdir)
    args = [a for a in argv if not a.startswith("-")]
    files = []
    for a in args:
        if os.path.isdir(a):
            for root, _, names in os.walk(a):
                files += [os.path.join(root, n) for n in sorted(names) if n.upper().endswith(".FBC")]
        else:
            files.append(a)

    totals = collections.Counter()
    sizes = collections.Counter()
    written = {}
    for p in files:
        with open(p, "rb") as f:
            d = f.read()
        base = os.path.basename(p)
        if not summary:
            print("%s  (%d bytes)" % (base, len(d)))

        def visit(i, path, blob, base=base):
            k = kind(blob)
            ext = os.path.splitext(path[-1])[1].lower() or "(none)"
            totals[(ext, k)] += 1
            sizes[(ext, k)] += len(blob)
            if not summary:
                print("  %s%3d %-24s %9d  %-18s %s"
                      % ("    " * (len(path) - 1), i, path[-1], len(blob), k, blob[:12].hex(" ")))
            if outdir and not is_fbc(blob):
                dest = os.path.join(outdir, base, *path)
                if dest.lower() in written:
                    # two entries with the same name in one container: keep both, tag the later ones
                    stem, ext2 = os.path.splitext(dest)
                    dest = "%s.slot%03d%s" % (stem, i, ext2)
                    print("duplicate name: %s/%s (slot %d) -> %s" % (base, "/".join(path), i, os.path.basename(dest)))
                written[dest.lower()] = blob
                os.makedirs(os.path.dirname(dest), exist_ok=True)
                with open(dest, "wb") as f:
                    f.write(blob)

        try:
            walk(d, [], visit)
        except Exception as e:  # keep going so one odd file does not hide the rest
            print("%s: ERROR %r" % (p, e))

    print("\n%-8s %-18s %6s %12s" % ("ext", "kind", "count", "bytes"))
    for (ext, k), n in sorted(totals.items(), key=lambda x: -sizes[x[0]]):
        print("%-8s %-18s %6d %12d" % (ext, k, n, sizes[(ext, k)]))


if __name__ == "__main__":
    main()
