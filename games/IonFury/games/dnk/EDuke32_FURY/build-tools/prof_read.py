"""Read /tmp/eduke32_prof.bin (MISTER_PROFILE): uint32 pairs (pc, lr); a frame
mark is (~0, fields<<24 | work_us). Resolves with `nm -nC` output.
usage: prof_read.py <prof.bin> <nm.txt> [min_fields]   (only frames that took >= min_fields)
"""
import sys, struct, bisect, collections

prof, nmfile = sys.argv[1], sys.argv[2]
min_fields = int(sys.argv[3]) if len(sys.argv) > 3 and sys.argv[3] != 'first' else 0

syms = []
for line in open(nmfile, encoding='utf-8', errors='replace'):
    p = line.rstrip('\n').split(' ', 2)
    if len(p) == 3 and p[0] and p[1] in ('t', 'T', 'w', 'W'):
        syms.append((int(p[0], 16), p[2]))
syms.sort()
addrs = [a for a, _ in syms]

def name(a):
    if a >= 0xb0000000:
        return None  # shared library (libc, libm)
    i = bisect.bisect_right(addrs, a) - 1
    return syms[i][1] if i >= 0 else '?'

data = open(prof, 'rb').read()
words = struct.unpack(f'<{len(data)//4}I', data[:len(data)//4*4])
frames = []  # (fields, work_us, [(pc, lr)])
cur = []
for i in range(0, len(words) - 1, 2):
    a, b = words[i], words[i + 1]
    if a == 0xFFFFFFFF:
        frames.append((b >> 24, b & 0xFFFFFF, cur)); cur = []
    else:
        cur.append((a, b))

sel = frames[:1] if sys.argv[3:4] == ['first'] else [f for f in frames if f[0] >= min_fields]
own = collections.Counter(); total = 0
for _, _, smp in sel:
    for pc, lr in smp:
        n = name(pc)
        if n is None:
            n = 'libc:' + (name(lr) or '?')
        own[n] += 1; total += 1
print(f'{len(frames)} frames, {len(sel)} with >= {min_fields} fields, {total} samples '
      f'(avg work {sum(f[1] for f in sel)/max(len(sel),1)/1000:.1f} ms)')
for n, c in own.most_common(45):
    print(f'{100*c/total:5.1f}%  {c:6}  {n[:110]}')
