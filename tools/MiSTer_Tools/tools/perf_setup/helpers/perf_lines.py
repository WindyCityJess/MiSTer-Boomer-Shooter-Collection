#!/usr/bin/env python3
"""perf_lines.py <ips file> <program with debug info> [top N]

On a PC (Linux or WSL): perf's samples of one program summed by source file, by function and by source line.
perf report on the MiSTer stops at the function; a compiler folds small functions into their callers, so the
function's share says little about where in it the time goes.

<ips file> has "count address" lines: perf_port.sh writes it with PERF_IPS=<file>. <program with debug info> is
the same build (same GNU build id, see perf_buildid.py) not stripped and built with -g. Every address is looked
up with addr2line; set ADDR2LINE to the cross tool (default arm-linux-gnueabihf-addr2line).
The program must be linked at fixed addresses (not a PIE), or the addresses in the ips file are not the file's.
Developed with the assistance of AI."""
import collections
import os
import subprocess
import sys

if len(sys.argv) < 3:
    sys.exit(__doc__)
ips, prog = sys.argv[1], sys.argv[2]
top = int(sys.argv[3]) if len(sys.argv) > 3 else 45
a2l = os.path.expanduser(os.environ.get('ADDR2LINE', 'arm-linux-gnueabihf-addr2line'))
rows = [l.split() for l in open(ips) if len(l.split()) == 2]
out = []
for i in range(0, len(rows), 2000):      # in parts: a command line has a length limit
    r = subprocess.run([a2l, '-e', prog, '-f', '-C'] + [a for _, a in rows[i:i + 2000]], capture_output=True, text=True)
    if r.returncode:
        sys.exit('%s failed: %s' % (a2l, r.stderr.strip()))
    out += r.stdout.split('\n')[:2 * len(rows[i:i + 2000])]
total = sum(int(c) for c, _ in rows) or 1
by_fn, by_line, by_file = collections.Counter(), collections.Counter(), collections.Counter()
for i, (c, _) in enumerate(rows):
    fn = out[2 * i] if 2 * i < len(out) else '??'
    loc = (out[2 * i + 1] if 2 * i + 1 < len(out) else '??:0').split(' (discriminator')[0]
    f = os.path.basename(loc.rsplit(':', 1)[0])
    fn = fn.replace('(anonymous namespace)::', '')
    by_fn[fn[:90]] += int(c)
    by_line['%s:%s  %s' % (f, loc.rsplit(':', 1)[-1], fn[:60])] += int(c)
    by_file[f] += int(c)
print('%d samples in the program' % total)
for title, table, n in (('by source file', by_file, 8), ('by function (the innermost one; folded-in functions on their own)', by_fn, top),
                        ('by source line', by_line, top)):
    print('--- ' + title)
    for k, v in table.most_common(n):
        print('  %5.1f %%  %s' % (v * 100.0 / total, k))
