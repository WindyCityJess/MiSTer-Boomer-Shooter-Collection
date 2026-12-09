import bisect, sys
syms = []
for line in open(sys.argv[1], encoding='utf-8', errors='replace'):
    p = line.rstrip('\n').split(' ', 2)
    if len(p) == 3 and p[0] and p[1] in ('t', 'T', 'w', 'W'):
        syms.append((int(p[0], 16), p[2]))
syms.sort(); addrs = [a for a, _ in syms]
for a in sys.argv[2:]:
    v = int(a, 16); i = bisect.bisect_right(addrs, v) - 1
    print(f'{a}: {syms[i][1]} + 0x{v - syms[i][0]:x}' if i >= 0 else f'{a}: ?')
