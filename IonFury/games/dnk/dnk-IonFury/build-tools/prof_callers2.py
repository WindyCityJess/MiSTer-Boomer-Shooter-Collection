"""Callers (by lr) of the functions matching a regex, over the frames that took
at least min_fields fields (in-level frames: 6).
usage: prof_callers2.py <prof.bin> <nm.txt> <regex> [min_fields]"""
import sys, struct, bisect, collections, re
prof, nmfile, rx = sys.argv[1], sys.argv[2], re.compile(sys.argv[3])
min_fields = int(sys.argv[4]) if len(sys.argv) > 4 else 6
syms = []
for line in open(nmfile, encoding='utf-8', errors='replace'):
    p = line.rstrip('\n').split(' ', 2)
    if len(p) == 3 and p[0] and p[1] in ('t', 'T', 'w', 'W'):
        syms.append((int(p[0], 16), p[2]))
syms.sort(); addrs = [a for a, _ in syms]
def name(a):
    if a >= 0xb0000000: return 'libc'
    i = bisect.bisect_right(addrs, a) - 1
    return syms[i][1] if i >= 0 else '?'
data = open(prof, 'rb').read()
words = struct.unpack(f'<{len(data)//4}I', data[:len(data)//4*4])
cur = []; total = 0; callers = collections.Counter(); pcs = collections.Counter()
for i in range(0, len(words) - 1, 2):
    a, b = words[i], words[i + 1]
    if a == 0xFFFFFFFF:
        if (b >> 24) >= min_fields:
            for pc, lr in cur:
                n = name(pc)
                if rx.search(n):
                    total += 1
                    callers[name(lr)] += 1
                    pcs[pc] += 1
        cur = []
    else:
        cur.append((a, b))
print(f'{total} samples')
for n, c in callers.most_common(14):
    print(f'{c:6d}  {n}')
if '--pcs' in sys.argv:
    print('hot pcs:')
    for pc, c in pcs.most_common(20):
        print(f'{c:6d}  {pc:08x}')
