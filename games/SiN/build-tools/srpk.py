#!/usr/bin/env python3
"""SiN: Reloaded's .sin packs (SRPK): list or extract (WindyCityJess, 2026-12-10).

Layout (read from the files, little endian):
  0   "SRPK"
  4   u32 0
  8   u64 directory offset   (count entries of 16 bytes: u64 data offset, u32 size, u32 name offset)
  16  u64 names offset       (NUL-terminated names; an entry's name offset is relative to this)
  24  u32 count
  28  u32 names size
usage: srpk.py list <pak> [pattern]  |  srpk.py extract <pak> <outdir> [pattern]
"""
import fnmatch, os, struct, sys

def entries(path):
    f = open(path, 'rb')
    h = f.read(32)
    assert h[:4] == b'SRPK', 'not an SRPK file'
    diroff, namesoff, count, namessize = struct.unpack('<QQII', h[8:32])
    f.seek(namesoff); names = f.read(namessize)
    f.seek(diroff); d = f.read(16 * count)
    out = []
    for i in range(count):
        off, size, noff = struct.unpack_from('<QII', d, 16 * i)
        name = names[noff:names.index(b'\0', noff)].decode('latin1')
        out.append((name, off, size))
    return f, out

def main():
    cmd, pak = sys.argv[1], sys.argv[2]
    f, es = entries(pak)
    if cmd == 'list':
        pat = sys.argv[3] if len(sys.argv) > 3 else '*'
        for n, o, s in es:
            if fnmatch.fnmatch(n.lower(), pat.lower()):
                print(f'{s:12d} {n}')
    elif cmd == 'extract':
        outdir = sys.argv[3]; pat = sys.argv[4] if len(sys.argv) > 4 else '*'
        k = 0
        for n, o, s in es:
            if not fnmatch.fnmatch(n.lower(), pat.lower()):
                continue
            p = os.path.join(outdir, n.replace(chr(92), '/'))
            os.makedirs(os.path.dirname(p) or '.', exist_ok=True)
            f.seek(o); open(p, 'wb').write(f.read(s)); k += 1
        print(f'{k} files')

if __name__ == '__main__':
    main()
