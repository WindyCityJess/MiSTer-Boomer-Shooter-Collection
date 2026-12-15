# mkvals.py patched.bt BLOCK > values.txt : the stored rows of a block, from a .bt
import sys
from findstr2 import blocks_of
b = blocks_of(sys.argv[1])[sys.argv[2]]
for r in range(256):
    print("%010x" % b[r])
