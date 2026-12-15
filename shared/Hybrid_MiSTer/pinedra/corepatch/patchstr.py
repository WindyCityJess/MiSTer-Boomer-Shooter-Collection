# patchstr.py in.bt out.bt BLOCK: the OSD string in an M10K (1024 x 8, four bytes a row) gets the Cheats page
import sys, re
from findstr2 import logical, blocks_of, PERM
src, dst, block = sys.argv[1:4]
rows = blocks_of(src)[block]
old = bytearray()
for r in range(256):
    w = logical(rows.get(r, (1 << 40) - 1))
    for i in range(4):
        v = (w >> (10 * i)) & 0x3ff
        assert v < 256, (r, i, v)
        old.append(v)
s = bytes(old).rstrip(b"\0")
assert b"\0" not in s
print("old string: %d bytes" % len(s))
anchor = b"h0H1R[63],Quit to Pinedra Collection;"
assert s.count(anchor) == 1
cheats = (b"h0H1P2,Cheats;P2R[62],God mode;P2R[61],No clipping;P2R[60],Give all;P2R[59],Full health;"
          b"P2R[58],Infinite ammo;P2R[57],Next level;")
assert b"Cheats" not in s
new = s.replace(anchor, anchor + cheats)
print("new string: %d bytes" % len(new)); assert len(new) <= 1023
new = new.ljust(1024, b"\0")
def stored(word):
    out = 0
    for bit in range(40):
        out |= ((word >> PERM[bit]) & 1) << bit
    return ~out & ((1 << 40) - 1)
vals = {}
for r in range(256):
    w = 0
    for i in range(4):
        w |= new[4 * r + i] << (10 * i)
    vals[r] = stored(w)
n = 0
with open(src) as f, open(dst, "w") as g:
    for l in f:
        m = re.match(r"s (M10K\.\d+\.\d+):RAM\.(\d+) ", l)
        if m and m.group(1) == block:
            r = int(m.group(2)); v = vals[r]
            l = "s %s:RAM.%d %02x.%08x\n" % (block, r, v >> 32, v & 0xffffffff); n += 1
        g.write(l)
print("rows written:", n)
open(dst + ".str", "wb").write(new.rstrip(b"\0"))
