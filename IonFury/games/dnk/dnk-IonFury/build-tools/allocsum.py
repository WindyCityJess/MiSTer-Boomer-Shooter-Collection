"""allocsum.py <bigalloc.txt> <unstripped binary> : total bytes per allocating function
(the first frame that is not the allocator wrappers), symbolized with addr2line."""
import subprocess, sys, collections
txt, binary = sys.argv[1], sys.argv[2]
rows = []
addrs = set()
for line in open(txt, encoding='utf-8', errors='replace'):
    p = line.split()
    if len(p) < 3 or p[0] != 'bigalloc:':
        continue
    size = int(p[2])
    frames = [a for a in p[p.index('at') + 1:] if not a.startswith('0xb6')] if 'at' in p else []
    rows.append((size, frames))
    addrs.update(frames)
addrs = sorted(addrs)
out = subprocess.run(['arm-linux-gnueabihf-addr2line', '-e', binary, '-f', '-C', '-s'] + addrs,
                     capture_output=True, text=True).stdout.splitlines()
sym = {}
for i, a in enumerate(addrs):
    fn, loc = out[2 * i], out[2 * i + 1]
    sym[a] = f'{fn.split("(")[0]} {loc.split(" ")[0]}'
skip = ('sm::', 'Xmalloc', 'Xcalloc', 'Xrealloc', 'Xaligned', 'xmalloc', 'xcalloc', 'xrealloc', 'Alloc', 'Realloc', 'operator new', '__uniq_ptr', 'std::')
tot = collections.Counter(); cnt = collections.Counter()
for size, frames in rows:
    names = [sym[a] for a in frames]
    pick = next((n for n in names if not n.startswith(skip) and not n.startswith('??')), None)
    if pick is None:
        pick = ' > '.join(names[:3]) or '(no frames)'
    else:
        i = names.index(pick)
        pick = pick + ' < ' + ' < '.join(names[i + 1:i + 3])
    tot[pick] += size; cnt[pick] += 1
print(f'{len(rows)} allocations, {sum(tot.values()) / 1048576:.1f} MB total (16 kB and up)')
for name, size in tot.most_common(40):
    print(f'{size / 1048576:8.2f} MB {cnt[name]:5d}x  {name[:150]}')
