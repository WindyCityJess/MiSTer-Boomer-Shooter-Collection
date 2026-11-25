"""A small FAT16 disk-image tool for the ao486 core's VHD files (an MBR with one partition, FAT16).

  fat16img.py ls <image> [dir]                 list a directory (dir like /DOS or /)
  fat16img.py get <image> <path> <outfile>     copy a file out
  fat16img.py bootcode <image> <mbr.bin> <vbr.bin>   save the MBR code (0..0x1bd) and the partition's boot sector
  fat16img.py new <image> <MiB> <mbr.bin> <vbr.bin>  a fresh image: MBR with one active FAT16 partition from LBA 63,
                                               the boot sector code of vbr.bin with a new BPB
  fat16img.py put <image> <localfile|localdir> <path>   copy a file (or a folder, recursively) in; 8.3 names
  fat16img.py mkdir <image> <path>
Only what the Mars set needs: FAT16 (not FAT12/FAT32), 8.3 names, no long names, 512-byte sectors.
"""
import os, struct, sys, time

SEC = 512

class Fat16:
    def __init__(self, path, write=False):
        self.f = open(path, 'r+b' if write else 'rb')
        mbr = self._read(0, 1)
        assert mbr[510:512] == b'\x55\xaa', 'no MBR signature'
        ptype, lba, count = mbr[0x1be + 4], struct.unpack_from('<I', mbr, 0x1be + 8)[0], struct.unpack_from('<I', mbr, 0x1be + 12)[0]
        assert lba > 0, 'no partition'
        self.p0 = lba; self.ptype = ptype
        b = self._read(lba, 1)
        self.bps, self.spc, self.rsv, self.nfats, self.nroot, _, self.media, self.spf = struct.unpack_from('<HBHBHHBH', b, 11)
        self.total = struct.unpack_from('<H', b, 19)[0] or struct.unpack_from('<I', b, 32)[0]
        assert self.bps == SEC and self.spf, (self.bps, self.spf)
        self.fat0 = lba + self.rsv
        self.root = self.fat0 + self.nfats * self.spf
        self.rootsecs = (self.nroot * 32 + SEC - 1) // SEC
        self.data = self.root + self.rootsecs
        self.nclus = (self.total - (self.data - lba)) // self.spc
        self.nclus = min(self.nclus, (self.spf * SEC * (2 if (self.total - (self.data - lba)) // self.spc >= 4085 else 3)) // (2 if (self.total - (self.data - lba)) // self.spc >= 4085 else 3) - 2)
        self.fat = bytearray(self._read(self.fat0, self.spf))

    def _read(self, sec, n):
        self.f.seek(sec * SEC); return self.f.read(n * SEC)
    def _write(self, sec, data):
        self.f.seek(sec * SEC); self.f.write(data)
    def csec(self, c): return self.data + (c - 2) * self.spc
    def fatget(self, c):
        if self.nclus < 4085:   # FAT12 (reading only: the ao486 collection's small images)
            o = c + c // 2; v = struct.unpack_from('<H', self.fat, o)[0]
            v = v >> 4 if c & 1 else v & 0xfff
            return 0xffff if v >= 0xff8 else (0xfff7 if v == 0xff7 else v)
        return struct.unpack_from('<H', self.fat, c * 2)[0]
    def fatset(self, c, v):
        assert self.nclus >= 4085, 'FAT12 images are read-only here'
        struct.pack_into('<H', self.fat, c * 2, v)
    def chain(self, c):
        out = []
        while 2 <= c < 0xfff8 and len(out) <= self.nclus:
            out.append(c); c = self.fatget(c)
        return out
    def flush_fat(self):
        for i in range(self.nfats): self._write(self.fat0 + i * self.spf, bytes(self.fat))

    def entries(self, dirsecs):
        """(name, attr, start, size, raw, sector, offset) for each used entry in these directory sectors"""
        out = []
        for s in dirsecs:
            b = self._read(s, 1)
            for o in range(0, SEC, 32):
                e = b[o:o + 32]
                if e[0] == 0: return out
                if e[0] == 0xe5 or e[11] == 0x0f: continue
                name = e[:8].decode('latin1').rstrip(); ext = e[8:11].decode('latin1').rstrip()
                out.append((name + ('.' + ext if ext else ''), e[11], struct.unpack_from('<H', e, 26)[0], struct.unpack_from('<I', e, 28)[0], e, s, o))
        return out
    def dirsecs(self, start):
        return list(range(self.root, self.root + self.rootsecs)) if start == 0 else [self.csec(c) + i for c in self.chain(start) for i in range(self.spc)]
    def lookup(self, path):
        start = 0
        for part in [p for p in path.replace('\\', '/').upper().split('/') if p]:
            hit = [e for e in self.entries(self.dirsecs(start)) if e[0] == part]
            if not hit: return None
            start = hit[0][2]; last = hit[0]
        return (0, 0x10, 0, 0, None, 0, 0) if start == 0 else last
    def read_file(self, e):
        _, attr, start, size = e[:4]
        data = b''.join(self._read(self.csec(c), self.spc) for c in self.chain(start))
        return data[:size]
    def free_clusters(self, n):
        out = []
        for c in range(2, self.nclus + 2):
            if self.fatget(c) == 0:
                out.append(c)
                if len(out) == n: return out
        raise RuntimeError('disk full')
    def add_entry(self, dirstart, raw):
        secs = self.dirsecs(dirstart)
        for s in secs:
            b = bytearray(self._read(s, 1))
            for o in range(0, SEC, 32):
                if b[o] in (0, 0xe5):
                    b[o:o + 32] = raw; self._write(s, bytes(b)); return
        if dirstart == 0: raise RuntimeError('root directory full')
        c = self.free_clusters(1)[0]; last = self.chain(dirstart)[-1]
        self.fatset(last, c); self.fatset(c, 0xffff); self._write(self.csec(c), b'\0' * SEC * self.spc)
        b = bytearray(SEC); b[0:32] = raw; self._write(self.csec(c), bytes(b))
    def write_file(self, dirstart, name, data, attr=0x20):
        n = (len(data) + SEC * self.spc - 1) // (SEC * self.spc)
        clus = self.free_clusters(n) if n else []
        for i, c in enumerate(clus):
            self.fatset(c, clus[i + 1] if i + 1 < len(clus) else 0xffff)
            chunk = data[i * SEC * self.spc:(i + 1) * SEC * self.spc]
            self._write(self.csec(c), chunk + b'\0' * (SEC * self.spc - len(chunk)))
        self.add_entry(dirstart, direntry(name, attr, clus[0] if clus else 0, len(data)))
        return clus[0] if clus else 0
    def make_dir(self, parent, name):
        c = self.free_clusters(1)[0]; self.fatset(c, 0xffff)
        b = bytearray(SEC * self.spc)
        b[0:32] = direntry('.', 0x10, c, 0); b[32:64] = direntry('..', 0x10, parent, 0)
        self._write(self.csec(c), bytes(b))
        self.add_entry(parent, direntry(name, 0x10, c, 0))
        return c

def direntry(name, attr, start, size):
    name = name.upper()
    if name in ('.', '..'): base, ext = name, ''
    else:
        base, _, ext = name.partition('.')
    assert len(base) <= 8 and len(ext) <= 3, name
    t = time.localtime(); dt = ((t.tm_year - 1980) << 9) | (t.tm_mon << 5) | t.tm_mday; tm = (t.tm_hour << 11) | (t.tm_min << 5) | (t.tm_sec // 2)
    return struct.pack('<8s3sBBBHHHHHHHI', base.ljust(8).encode('latin1'), ext.ljust(3).encode('latin1'), attr, 0, 0, tm, dt, dt, 0, tm, dt, start, size)

def new_image(path, mib, mbr_code, vbr_code):
    total = mib * 2048; p0 = 63; psecs = total - p0
    spc = 1
    while psecs // spc > 65524: spc *= 2
    nclus = psecs // spc; spf = (nclus * 2 + SEC - 1) // SEC + 1
    nroot = 512; rsv = 1
    with open(path, 'wb') as f: f.truncate(total * SEC)
    # MBR: code from the template, one active FAT16 (0x06) partition
    mbr = bytearray(SEC); mbr[:0x1be] = mbr_code[:0x1be]
    heads, spt = 16, 63
    def chs(lba):
        c = lba // (heads * spt); h = (lba // spt) % heads; s = lba % spt + 1
        c = min(c, 1023); return bytes([h, ((c >> 8) << 6) | s, c & 0xff])
    mbr[0x1be:0x1be + 16] = b'\x80' + chs(p0) + b'\x06' + chs(p0 + psecs - 1) + struct.pack('<II', p0, psecs)
    mbr[510:512] = b'\x55\xaa'
    # boot sector: the template's code with a fresh BPB
    vbr = bytearray(vbr_code[:SEC]); assert vbr[510:512] == b'\x55\xaa'
    struct.pack_into('<HBHBHHBHHHII', vbr, 11, SEC, spc, rsv, 2, nroot, psecs if psecs < 65536 else 0, 0xf8, spf, spt, heads, p0, psecs if psecs >= 65536 else 0)
    vbr[36] = 0x80; vbr[37] = 0; vbr[38] = 0x29; struct.pack_into('<I', vbr, 39, int(time.time()) & 0xffffffff)
    vbr[43:54] = b'MARS       '; vbr[54:62] = b'FAT16   '
    fat = bytearray(spf * SEC); fat[0:4] = b'\xf8\xff\xff\xff'
    with open(path, 'r+b') as f:
        f.seek(0); f.write(bytes(mbr)); f.seek(p0 * SEC); f.write(bytes(vbr))
        for i in range(2): f.seek((p0 + rsv + i * spf) * SEC); f.write(bytes(fat))
    print('image %s: %d MiB, partition at %d, %d sectors/cluster, %d clusters, FAT %d sectors' % (path, mib, p0, spc, nclus, spf))

def main():
    a = sys.argv[1:]
    cmd = a[0]
    if cmd == 'ls':
        fs = Fat16(a[1]); e = fs.lookup(a[2] if len(a) > 2 else '/'); start = e[2] if e else 0
        for n, attr, st, size, *_ in fs.entries(fs.dirsecs(start)): print('%-12s %s %9d' % (n, 'DIR' if attr & 0x10 else '   ', size))
        print('partition type 0x%02x at LBA %d, %d clusters of %d sectors, %d free' % (fs.ptype, fs.p0, fs.nclus, fs.spc, sum(1 for c in range(2, fs.nclus + 2) if fs.fatget(c) == 0)))
    elif cmd == 'get':
        fs = Fat16(a[1]); e = fs.lookup(a[2]); assert e, 'not found'; open(a[3], 'wb').write(fs.read_file(e)); print(a[2], e[3], 'bytes')
    elif cmd == 'bootcode':
        fs = Fat16(a[1]); open(a[2], 'wb').write(fs._read(0, 1)); open(a[3], 'wb').write(fs._read(fs.p0, 1)); print('saved MBR and boot sector; partition type 0x%02x' % fs.ptype)
    elif cmd == 'new':
        new_image(a[1], int(a[2]), open(a[3], 'rb').read(), open(a[4], 'rb').read())
    elif cmd == 'mkdir':
        fs = Fat16(a[1], True); parent, name = a[2].rstrip('/').rsplit('/', 1); pe = fs.lookup(parent or '/'); fs.make_dir(pe[2] if pe else 0, name); fs.flush_fat(); print('mkdir', a[2])
    elif cmd == 'put':
        fs = Fat16(a[1], True); src, dst = a[2], a[3]
        def putdir(local, dirstart):
            for n in sorted(os.listdir(local)):
                lp = os.path.join(local, n)
                if os.path.isdir(lp): putdir(lp, fs.make_dir(dirstart, n))
                else: fs.write_file(dirstart, n, open(lp, 'rb').read())
        if os.path.isdir(src):
            pe = fs.lookup(dst); start = pe[2] if pe else None
            if start is None:
                parent, name = dst.rstrip('/').rsplit('/', 1); p2 = fs.lookup(parent or '/'); start = fs.make_dir(p2[2] if p2 else 0, name)
            putdir(src, start)
        else:
            parent, name = dst.rstrip('/').rsplit('/', 1); pe = fs.lookup(parent or '/'); fs.write_file(pe[2] if pe else 0, name, open(src, 'rb').read())
        fs.flush_fat(); print('put', src, '->', dst)
    else: print(__doc__)

if __name__ == '__main__': main()
