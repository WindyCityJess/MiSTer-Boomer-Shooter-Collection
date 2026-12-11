#!/usr/bin/env python3
"""SiN Gold's .sin packs (SPAK): list or extract (WindyCityJess, 2026-12-10).
Layout: "SPAK", u32 dirofs, u32 dirlen; directory entries of 128 bytes: name[120], u32 filepos, u32 filelen.
usage: spak.py list <pak> [pattern]  |  spak.py extract <pak> <outdir> [pattern]  |  spak.py cat <pak> <name>"""
import fnmatch, os, struct, sys

def entries(path):
    f = open(path, 'rb')
    ident, dirofs, dirlen = struct.unpack('<4sII', f.read(12))
    assert ident == b'SPAK', 'not an SPAK file'
    f.seek(dirofs); d = f.read(dirlen)
    out = []
    for i in range(dirlen // 128):
        name, pos, ln = struct.unpack_from('<120sII', d, 128 * i)
        out.append((name.split(b'\0', 1)[0].decode('latin1'), pos, ln))
    return f, out

def main():
    cmd, pak = sys.argv[1], sys.argv[2]
    f, es = entries(pak)
    if cmd == 'list':
        pat = sys.argv[3] if len(sys.argv) > 3 else '*'
        for n, o, s in es:
            if fnmatch.fnmatch(n.lower(), pat.lower()):
                print(f'{s:12d} {n}')
    elif cmd == 'cat':
        for n, o, s in es:
            if n.lower() == sys.argv[3].lower():
                f.seek(o); sys.stdout.buffer.write(f.read(s)); return
        sys.exit('not found')
    elif cmd == 'extract':
        outdir = sys.argv[3]; pat = sys.argv[4] if len(sys.argv) > 4 else '*'; k = 0
        for n, o, s in es:
            if fnmatch.fnmatch(n.lower(), pat.lower()):
                p = os.path.join(outdir, n.replace(chr(92), '/'))
                os.makedirs(os.path.dirname(p) or '.', exist_ok=True)
                f.seek(o); open(p, 'wb').write(f.read(s)); k += 1
        print(f'{k} files')

if __name__ == '__main__':
    main()
