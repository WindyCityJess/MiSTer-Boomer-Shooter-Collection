#!/usr/bin/env python3
# The game's PC samples (MISTER_HYBRID_PROFILE) against a host binary's symbols. usage: prof.py <prof> <binary> [top]
import bisect, collections, re, struct, subprocess, sys
data = open(sys.argv[1], 'rb').read()
m = re.search(rb'^samples (\d+)\n', data, re.M)
n = int(m.group(1))
pcs = struct.unpack_from('<%dI' % n, data, m.end())
what = data[m.end() + 4 * n: m.end() + 5 * n]
out = subprocess.run(['nm', '-n', '--defined-only', '-C', sys.argv[2]], capture_output=True, text=True).stdout
tab = sorted((int(p[0], 16), p[2]) for p in (l.split(None, 2) for l in out.splitlines()) if len(p) == 3 and p[1] in 'tTwW')
addrs = [a for a, _ in tab]
c = collections.Counter()
for pc in pcs:
    i = bisect.bisect_right(addrs, pc) - 1
    c[tab[i][1] if i >= 0 else '?'] += 1
st = collections.Counter(what)
names = ["other", "wait", "input", "server", "client", "render", "hud", "blit", "sound"]
print('samples', n, 'stages', {names[k] if k < len(names) else k: v for k, v in st.items()})
for s, k in c.most_common(int(sys.argv[3]) if len(sys.argv) > 3 else 30):
    print('%6d %5.1f%% %s' % (k, 100.0 * k / n, s[:110]))
