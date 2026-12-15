# setstr.py in.bt BLOCK string.txt > values.txt : the stored rows of the block for a new OSD string (1024 x 8)
import sys
from findstr2 import PERM
new = open(sys.argv[3], "rb").read().replace(b"\r", b"").replace(b"\n", b"")
assert len(new) <= 1023, len(new)
sys.stderr.write("string: %d bytes\n" % len(new))
new = new.ljust(1024, b"\0")
for r in range(256):
    w = 0
    for i in range(4):
        w |= new[4 * r + i] << (10 * i)
    out = 0
    for bit in range(40):
        out |= ((w >> PERM[bit]) & 1) << bit
    print("%010x" % (~out & ((1 << 40) - 1)))
