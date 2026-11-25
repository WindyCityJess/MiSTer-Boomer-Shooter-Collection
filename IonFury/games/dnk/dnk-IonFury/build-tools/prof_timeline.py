"""Startup timeline: the first profile frame's samples in order, top symbols per chunk.
usage: prof_timeline.py <prof.bin> <nm.txt> [chunk=2000]"""
import sys, struct, bisect, collections
prof, nmfile = sys.argv[1], sys.argv[2]; chunk = int(sys.argv[3]) if len(sys.argv) > 3 else 2000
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
w = struct.unpack(f'<{len(data)//4}I', data[:len(data)//4*4])
pcs = []
for i in range(0, len(w) - 1, 2):
    if w[i] == 0xFFFFFFFF: break
    pcs.append(w[i])
print(len(pcs), 'samples before the first frame mark')
for s in range(0, len(pcs), chunk):
    c = collections.Counter(name(a).split('(')[0][:38] for a in pcs[s:s+chunk])
    print(f'{s//1000:3}k  ' + ' | '.join(f'{k} {100*v//len(pcs[s:s+chunk])}%' for k, v in c.most_common(3)))
