#!/usr/bin/env python3
"""stfs_extract.py <Xbox 360 package (LIVE / PIRS / CON)> <out folder> [--list]

Unpacks an Xbox 360 STFS package (an Xbox Live Arcade game as the console or Xenia stores it under
Content/0000000000000000/<title id>/000D0000/) into a folder: the game's default.xex and its data files.
The layout is the published one (Free60 wiki, "STFS"): a header, a volume descriptor at 0x379, a file table of
0x40-byte entries, 4 KB blocks with hash tables every 0xAA blocks. Files whose blocks are not consecutive are
followed through the hash tables' next-block numbers.

For the Smash T.V. work of this folder: the player's own copy of the Xbox Live Arcade game (title 584107E1).
Nothing unpacked belongs in the repository. WindyCityJess 2026-12-18. Developed with the assistance of AI.
"""
import struct
import sys
from pathlib import Path


class Stfs:
    def __init__(self, path):
        self.f = open(path, "rb")
        head = self.f.read(0x971A)
        self.magic = head[:4]
        if self.magic not in (b"LIVE", b"PIRS", b"CON "):
            sys.exit(f"not an STFS package (magic {self.magic!r})")
        self.header_size = struct.unpack(">I", head[0x340:0x344])[0]
        self.title_id = struct.unpack(">I", head[0x360:0x364])[0]
        self.name = head[0x411:0x411 + 0x80].decode("utf-16-be", "replace").split("\0")[0]
        self.table_blocks = struct.unpack("<H", head[0x37C:0x37E])[0]
        self.table_start = int.from_bytes(head[0x37E:0x381], "little")
        self.base = (self.header_size + 0xFFF) & 0xF000
        self.shift = 0 if (self.base >> 12) == 0xB else 1

    def backing(self, block):
        num, base = block, 0xAA
        for _ in range(3):
            num += ((block + base) // base) << self.shift
            if block < base:
                break
            base *= 0xAA
        return num

    def offset(self, block):
        return self.base + (self.backing(block) << 12)

    def read_block(self, block):
        self.f.seek(self.offset(block))
        return self.f.read(0x1000)

    def hash_entry(self, block):
        """(status, next block) of a data block, from its level 0 hash table"""
        step0, step1 = (0xAB, 0x718F) if self.shift == 0 else (0xAC, 0x723A)
        if block < 0xAA:
            table = 0
        else:
            table = (block // 0xAA) * step0
            table += ((block // 0x70E4) + 1) << self.shift
            if block // 0x70E4:
                table += 1 << self.shift
        best = None
        for extra in ((0, 1) if self.shift else (0,)):       # two copies of every table in a LIVE / PIRS package
            self.f.seek(self.base + ((table + extra) << 12) + (block % 0xAA) * 0x18)
            entry = self.f.read(0x18)
            status, nxt = entry[0x14], int.from_bytes(entry[0x15:0x18], "big")
            if status & 0x80 or best is None:
                best = (status, nxt)
                if status & 0x80:
                    break
        return best

    def chain(self, start, count, consecutive):
        if consecutive:
            return list(range(start, start + count))
        blocks, block = [], start
        while len(blocks) < count and block != 0xFFFFFF:
            blocks.append(block)
            block = self.hash_entry(block)[1]
        return blocks

    def entries(self):
        out = []
        table = b"".join(self.read_block(b) for b in self.chain(self.table_start, self.table_blocks, False))
        for i in range(0, len(table), 0x40):
            e = table[i:i + 0x40]
            flags = e[0x28]
            length = flags & 0x3F
            if not length:
                break
            out.append({
                "name": e[:length].decode("latin-1"),
                "dir": bool(flags & 0x80),
                "consecutive": bool(flags & 0x40),
                "blocks": int.from_bytes(e[0x29:0x2C], "little"),
                "start": int.from_bytes(e[0x2F:0x32], "little"),
                "parent": struct.unpack(">h", e[0x32:0x34])[0],
                "size": struct.unpack(">I", e[0x34:0x38])[0],
            })
        return out

    def path_of(self, entries, i):
        parts = []
        while i >= 0:
            parts.append(entries[i]["name"])
            i = entries[i]["parent"]
        return "/".join(reversed(parts))

    def data(self, entry):
        blocks = self.chain(entry["start"], entry["blocks"], entry["consecutive"])
        return b"".join(self.read_block(b) for b in blocks)[:entry["size"]]


def main():
    package = Stfs(sys.argv[1])
    out = Path(sys.argv[2])
    listing = "--list" in sys.argv
    print(f"{package.magic.decode()} package, title {package.title_id:08X} \"{package.name}\", header {package.header_size:#x}")
    entries = package.entries()
    total = 0
    for i, entry in enumerate(entries):
        path = package.path_of(entries, i)
        if entry["dir"]:
            if not listing:
                (out / path).mkdir(parents=True, exist_ok=True)
            continue
        total += entry["size"]
        print(f"{entry['size']:10d}  {path}")
        if not listing:
            data = package.data(entry)
            if len(data) != entry["size"]:
                print(f"  WARNING: {path}: read {len(data)} of {entry['size']} bytes")
            target = out / path
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(data)
    print(f"{sum(1 for e in entries if not e['dir'])} files, {total} bytes")


main()
