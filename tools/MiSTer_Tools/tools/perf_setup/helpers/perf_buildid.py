#!/usr/bin/env python3
"""perf_buildid.py <installed program> <folder> [file name pattern]

On a PC: which build in <folder> (searched with its subfolders) is the program that is installed on the MiSTer?
The installed program is usually stripped; perf needs the same build with its symbol table for function names
(PERF_SYM of perf_port.sh), and perf_lines.py needs it with debug info. "The same build" means the same GNU build
id, which the linker writes into the file and stripping keeps.

<installed program> is a copy fetched from the MiSTer. Prints every file in <folder> with that build id and says
whether it has a symbol table (.symtab) and debug info (.debug_info). Reads the ELF files itself; no tools needed.
[file name pattern] is a shell pattern such as 'turok*' (default: every file).
Developed with the assistance of AI."""
import fnmatch
import os
import struct
import sys


def elf_info(path):
    """(build id hex or None, has .symtab, has .debug_info) of an ELF file, or None when it is not one."""
    try:
        with open(path, 'rb') as f:
            d = f.read()
    except OSError:
        return None
    if d[:4] != b'\x7fELF' or len(d) < 52:
        return None
    is64, end = d[4] == 2, '<' if d[5] == 1 else '>'
    try:
        if is64:
            shoff, = struct.unpack_from(end + 'Q', d, 0x28)
            shentsize, shnum, shstrndx = struct.unpack_from(end + 'HHH', d, 0x3A)
        else:
            shoff, = struct.unpack_from(end + 'I', d, 0x20)
            shentsize, shnum, shstrndx = struct.unpack_from(end + 'HHH', d, 0x2E)
        secs = []
        for i in range(shnum):
            o = shoff + i * shentsize
            if is64:
                name, typ = struct.unpack_from(end + 'II', d, o)
                off, size = struct.unpack_from(end + 'QQ', d, o + 0x18)
            else:
                name, typ = struct.unpack_from(end + 'II', d, o)
                off, size = struct.unpack_from(end + 'II', d, o + 0x10)
            secs.append((name, typ, off, size))
        if not secs or shstrndx >= len(secs):
            return (None, False, False)
        stroff = secs[shstrndx][2]
        names = [d[stroff + n:d.index(b'\0', stroff + n)].decode('latin-1') for n, _, _, _ in secs]
        build = None
        for (n, typ, off, size), name in zip(secs, names):
            if typ != 7:                      # SHT_NOTE
                continue
            p = off
            while p + 12 <= off + size:
                namesz, descsz, ntype = struct.unpack_from(end + 'III', d, p)
                q = p + 12 + (namesz + 3) // 4 * 4
                if ntype == 3 and d[p + 12:p + 12 + namesz].rstrip(b'\0') == b'GNU':
                    build = d[q:q + descsz].hex()
                p = q + (descsz + 3) // 4 * 4
        return (build, '.symtab' in names, '.debug_info' in names)
    except (struct.error, ValueError, IndexError):
        return (None, False, False)


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    installed, folder = sys.argv[1], sys.argv[2]
    pattern = sys.argv[3] if len(sys.argv) > 3 else '*'
    info = elf_info(installed)
    if info is None:
        sys.exit('%s is not an ELF program' % installed)
    want = info[0]
    print('installed: build id %s, symbol table: %s, debug info: %s' % (want or 'none', 'yes' if info[1] else 'no', 'yes' if info[2] else 'no'))
    if not want:
        sys.exit('the installed program has no build id (it was linked without --build-id): nothing to compare')
    found = 0
    for base, _, files in os.walk(folder):
        for name in files:
            if not fnmatch.fnmatch(name, pattern):
                continue
            path = os.path.join(base, name)
            if os.path.islink(path) or os.path.getsize(path) < 52:
                continue
            with open(path, 'rb') as f:
                if f.read(4) != b'\x7fELF':
                    continue
            i = elf_info(path)
            if i and i[0] == want:
                found += 1
                print('same build: %s  (symbol table: %s, debug info: %s)' % (path, 'yes' if i[1] else 'no', 'yes' if i[2] else 'no'))
    print('%d file(s) with the same build id' % found)
    return 0 if found else 1


if __name__ == '__main__':
    sys.exit(main())
