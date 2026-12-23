#!/usr/bin/env python3
# perf_forks.py <perf script output> <ps before> <ps after> <seconds>: the sums for perf_forks.sh (see there).
# Every new process is counted for the nearest ancestor that was already running when the recording began.
# Developed with the assistance of AI.
# Lines of perf script -F comm,pid,tid,time,event,trace:
#   bash  1234/1234  100.123456: sched:sched_process_fork: comm=bash pid=1234 child_comm=bash child_pid=1300
#   find  1300/1300  100.125000: sched:sched_process_exec: filename=/usr/bin/find pid=1300 old_pid=1300
#   bash  1234/1234  100.126000: cpu-clock:
import collections
import re
import sys

script, ps_before, ps_after, secs = sys.argv[1], sys.argv[2], sys.argv[3], float(sys.argv[4])
known = {}                      # pid -> command line, of the processes alive before or after
parent0 = {}
for path in (ps_before, ps_after):
    for line in open(path, errors='replace').read().split('\n')[1:]:
        m = re.match(r'\s*(\d+)\s+(\d+)\s+(.*)', line)
        if m:
            known.setdefault(int(m.group(1)), m.group(3))
            parent0.setdefault(int(m.group(1)), int(m.group(2)))
before = set()
for line in open(ps_before, errors='replace').read().split('\n')[1:]:
    m = re.match(r'\s*(\d+)', line)
    if m:
        before.add(int(m.group(1)))

parent = {}                     # child pid -> parent pid, from the recorded forks
execs = collections.defaultdict(list)   # pid -> programs it became
samples = collections.Counter()         # pid -> clock samples
forks = 0
comm = {}                               # pid -> the name perf saw it under last
head =re.compile(r'^\s*(.+?)\s+(\d+)/(\d+)\s+[\d.]+:\s+(\S+):\s*(.*)$')
for line in open(script, errors='replace'):
    m = head.match(line)
    if not m:
        continue
    pid, event, rest = int(m.group(2)), m.group(4), m.group(5)
    comm[pid] = m.group(1)
    if event.endswith('sched_process_fork'):
        c = re.search(r'child_pid=(\d+)', rest)
        p = re.search(r'\bpid=(\d+)', rest)
        if c and p and int(c.group(1)) != int(p.group(1)):
            parent[int(c.group(1))] = int(p.group(1))
            forks += 1
    elif event.endswith('sched_process_exec'):
        f = re.search(r'filename=(\S+)', rest)
        execs[pid].append(f.group(1) if f else '?')
    elif 'cpu-clock' in event:
        samples[pid] += 1


def root(pid):
    """The nearest ancestor that was running before the recording (a daemon), or the oldest one known."""
    seen = 0
    while pid not in before and pid in parent and seen < 50:
        pid = parent[pid]
        seen += 1
    return pid


total = sum(samples.values()) or 1
by_root_forks = collections.Counter()
by_root_samples = collections.Counter()
by_root_progs = collections.defaultdict(collections.Counter)
for child in parent:
    r = root(child)
    by_root_forks[r] += 1
    for prog in execs.get(child, []):
        by_root_progs[r][prog.rsplit('/', 1)[-1]] += 1
for pid, n in samples.items():
    by_root_samples[root(pid)] += n       # a daemon's own samples and those of everything it started

print('%.0f s: %d new processes (%.1f a second), %d program starts' % (secs, forks, forks / secs, sum(len(v) for v in execs.values())))
print('share of ONE processor (the machine has two), new processes a minute, the long-lived process, what it starts:')
rows = sorted(set(by_root_forks) | {p for p, n in by_root_samples.items() if n * 200.0 / total >= 0.3},
              key=lambda p: -by_root_samples[p])
for r in rows[:25]:
    cpu = by_root_samples[r] * 200.0 / total
    progs = ' '.join('%s x%d' % kv for kv in by_root_progs[r].most_common(6))
    # a process that came and went within the recording is in neither ps list: perf's own name for it
    name = '(idle: no process running)' if r == 0 else known.get(r) or '(gone) ' + comm.get(r, '?')
    print('  %5.1f %%  %6.1f/min  pid %-6d %-70s %s' % (cpu, by_root_forks[r] * 60 / secs, r, name[:70], progs))
find_roots = collections.Counter()
for child in parent:
    if any(p.endswith('/find') for p in execs.get(child, [])):
        find_roots[root(child)] += 1
other = sum(n for p, n in by_root_samples.items() if p not in rows[:25]) * 200.0 / total
print('  %5.1f %%  everything not listed above' % other)
allprogs = collections.Counter(p.rsplit('/', 1)[-1] for v in execs.values() for p in v)
print('programs started most: ' + ' '.join('%s x%d' % kv for kv in allprogs.most_common(12)))
print('find is started by: ' + ('; '.join('%s (pid %d) x%d' % (known.get(r, '?')[:80], r, n) for r, n in find_roots.most_common()) or 'nobody in this recording'))
