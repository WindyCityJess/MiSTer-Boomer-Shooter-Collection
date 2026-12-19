#!/usr/bin/env python3
"""sr_extract.py <file.sr> <out folder> [--list]

Unpacks a ".sr" archive of the Xbox Live Arcade Smash T.V. (classic/smash.sr, classic/fw.sr). The archive starts
with a text directory: a first line "<files> <line length> <directory size>", then one line of <line length>
characters per file: offset, size, three more numbers (for a sound: channels, rate, bits), the name. The files
follow the directory; the offsets count from its end.

The player's own game data; nothing unpacked belongs in the repository.
WindyCityJess 2026-12-18. Developed with the assistance of AI.
"""
import sys
from pathlib import Path


def main():
    data = Path(sys.argv[1]).read_bytes()
    out = Path(sys.argv[2])
    listing = "--list" in sys.argv
    first_end = data.index(b"\n")
    count, line_length, directory_size = (int(v) for v in data[:first_end].split())
    print(f"{count} files, directory {directory_size} bytes")
    position = first_end + 1
    for _ in range(count):
        line = data[position:position + line_length].decode("latin-1")
        position += line_length
        fields = line.split()
        offset, size, name = int(fields[0]), int(fields[1]), fields[-1]
        print(f"{size:9d} @ {offset:8d}  {' '.join(fields[2:-1]):12s} {name}")
        if not listing:
            target = out / name
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(data[directory_size + offset:directory_size + offset + size])     # offsets count from the directory's end


main()
