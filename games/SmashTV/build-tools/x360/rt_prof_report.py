#!/usr/bin/env python3
"""rt_prof_report.py <unstripped rt program> <RT_PROF file> [nm program] [lines]

Where the translated Xbox 360 program's CPU time went, by function: the runtime's sampling profile (RT_PROF=<file>:
the address of rt_profile_anchor, then one sampled address a line) against the program's symbols. Guest functions
are f_<their Xbox address>; the runtime's own are rt_*, ppc_*, vx_* and the system call handlers. Samples outside
the program (the C library, the kernel's entry code) are counted together.

MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
"""
import bisect, collections, subprocess, sys

program, profile = sys.argv[1], sys.argv[2]
nm = sys.argv[3] if len(sys.argv) > 3 else "nm"
top = int(sys.argv[4]) if len(sys.argv) > 4 else 30
symbols = []
for line in subprocess.run([nm, "-n", program], capture_output=True, text=True).stdout.splitlines():
    parts = line.split()
    if len(parts) == 3 and parts[1] in "tTwW":
        symbols.append((int(parts[0], 16) & ~1, parts[2]))
symbols.sort()
addresses = [a for a, _ in symbols]
names = dict((n, a) for a, n in symbols)
lines = open(profile).read().split()
slide = int(lines[0], 16) - names["rt_profile_anchor"]
low, high = addresses[0], addresses[-1] + 0x10000
counts = collections.Counter()
for text in lines[1:]:
    a = int(text, 16) - slide
    if not low <= a < high:
        counts["(outside the program: C library, kernel entry)"] += 1
        continue
    counts[symbols[bisect.bisect_right(addresses, a) - 1][1]] += 1
total = sum(counts.values())
guest = sum(n for name, n in counts.items() if name.startswith("f_8"))
print("%d samples (1 ms of CPU time each); %.1f %% in translated guest functions" % (total, 100.0 * guest / max(total, 1)))
for name, n in counts.most_common(top):
    print("%6.2f %%  %s" % (100.0 * n / total, name))
