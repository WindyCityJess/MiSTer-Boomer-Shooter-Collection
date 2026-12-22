#!/usr/bin/env python3
# consample.py: reads MISTER_PND_CONSAMPLE's files (/tmp/fury_consample.bin and .txt, from the Pinedra build with
# MISTER_PND_PHASELOG=1 MISTER_PND_CONSAMPLE=<microseconds>) and prints where the game's thread's time goes: by
# G_MoveWorld phase, by script (event / actor tile), by function, by script line (with the engine calls under it).
# usage: consample.py <dir with the two files> <fury.debug> [arm] [--ticms=25.2] [--top=40] [--fn=getzrange,...]
#        [--noscript=1] [--src=<the game's scripts/ folder's parent, unpacked from fury.grp>] [--libs=<copies of the
#        SS1's libc etc., for samples in them>]
# For line numbers in the engine, profile a build with -g (same code: build.sh's OPTOPT plus -g). PINEDRA.md,
# "The scripts' time" (2026-12-22). WindyCityJess; developed with the assistance of AI.
import struct, sys, os, re, subprocess, collections

args = [a for a in sys.argv[1:] if not a.startswith('--')]
opts = dict(a[2:].split('=', 1) for a in sys.argv[1:] if a.startswith('--') and '=' in a)
D, BIN = args[0], args[1]
ARM = len(args) > 2 and args[2] == 'arm'
TICMS = float(opts.get('ticms', 0))
TOP = int(opts.get('top', 40))
SRC = opts.get('src', os.path.expanduser('~/furycon_all'))
pref = 'arm-linux-gnueabihf-' if ARM else ''
env = dict(os.environ, PATH=os.path.expanduser('~/ionfury/bin') + ':' + os.environ['PATH'])

txt = open(os.path.join(D, 'fury_consample.txt')).read().splitlines()
files, events = [], {}
runtime = {}
for l in txt:
    p = l.split(' ', 2)
    if p[0] == 'file':
        files.append((int(p[1]), p[2]))
    elif p[0] == 'event':
        events[int(p[1])] = p[2]
    elif p[0] in ('G_MoveWorld', 'VM_Execute'):
        runtime[p[0]] = int(p[1], 16)
files.sort(key=lambda x: -x[0])

def fileof(off):
    for o, fn in files:
        if o <= off:
            return fn
    return '?'

names = {}
for nf in ('scripts/names.con', 'scripts/exp/names.con'):
    try:
        for l in open(os.path.join(SRC, nf), errors='replace'):
            m = re.match(r'\s*define\s+(\w+)\s+(\d+)', l)
            if m and int(m.group(2)) not in names:
                names[int(m.group(2))] = m.group(1)
    except OSError:
        pass

def ctxname(c):
    if c < 0:
        return '(no script)'
    if c >= 0x10000:
        t = c - 0x10000
        return 'actor %s(%d)' % (names.get(t, '?'), t)
    return events.get(c, 'event %d' % c)

nm = subprocess.run([pref + 'nm', BIN], capture_output=True, text=True, env=env).stdout
symaddr = {}
for l in nm.splitlines():
    p = l.split()
    if len(p) == 3:
        symaddr.setdefault(p[2], int(p[0], 16))
mw = [v for k, v in symaddr.items() if k.startswith('_Z11G_MoveWorldv') or k == 'G_MoveWorld']
bias = runtime['G_MoveWorld'] - mw[0] if mw else 0

raw = open(os.path.join(D, 'fury_consample.bin'), 'rb').read()
SZ = struct.calcsize('<Qiiii')
samples = [struct.unpack_from('<Qiiii', raw, i) for i in range(0, len(raw) - SZ + 1, SZ)]
N = len(samples)
world = [s for s in samples if s[4] != 255]
W = len(world)
print('samples %d, in G_MoveWorld %d (%.1f %%); load bias 0x%x' % (N, W, 100.0 * W / max(N, 1), bias))

pcs = sorted(set(s[0] - bias for s in world))
fn_of = {}
CH = 4000
for i in range(0, len(pcs), CH):
    part = pcs[i:i + CH]
    out = subprocess.run([pref + 'addr2line', '-a', '-f', '-C', '-i', '-e', BIN] + ['0x%x' % p for p in part],
                         capture_output=True, text=True, env=env).stdout.splitlines()
    cur, blk = None, []
    def flush():
        if cur is not None:
            fn_of[cur] = (blk[0] if blk else '?', blk[-2] if len(blk) >= 2 else '?', blk[1] if len(blk) > 1 else '?')
    for l in out:
        if re.match(r'^0x[0-9a-f]+$', l):
            flush()
            cur, blk = int(l, 16), []
        else:
            blk.append(l)
    flush()
# samples in the libraries: the maps lines and local copies of the libraries (--libs=dir), their dynamic symbols
LIBS = opts.get('libs', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'sslibs'))
maps = []
for l in txt:
    if l.startswith('map ') and ' r-xp ' in l:
        q = l.split()
        a, b = (int(x, 16) for x in q[1].split('-'))
        maps.append((a, b, int(q[3], 16), q[-1] if len(q) > 6 else '?'))
libsyms = {}
def libsym(path, off):
    name = os.path.basename(path)
    if name not in libsyms:
        f = os.path.join(LIBS, name)
        syms = []
        if os.path.exists(f):
            for l in subprocess.run([pref + 'nm', '-D', '--defined-only', f], capture_output=True, text=True, env=env).stdout.splitlines():
                q = l.split()
                if len(q) == 3 and q[1] in 'TtWw':
                    syms.append((int(q[0], 16) & ~1, q[2]))
        syms.sort()
        libsyms[name] = syms
    best = None
    for a, s in libsyms[name]:
        if a <= off:
            best = s
        else:
            break
    return '%s:%s' % (name, best or '?')
for p in pcs:
    if p in fn_of and fn_of[p][1] not in ('??', '?'):
        continue
    rp = p + bias
    for a, b, fo, path in maps:
        if a <= rp < b and not path.endswith('/fury'):
            n = libsym(path, rp - a + fo)
            fn_of[p] = (n, n, path)
            break
    fn_of.setdefault(p, ('?', '?', '?'))

def short(f):
    return re.sub(r'\(.*', '', f)

def pct(n):
    s = '%5.1f %%' % (100.0 * n / max(W, 1))
    if TICMS:
        s += ' %5.2f ms' % (TICMS * n / max(W, 1))
    return s

phn = ['pre', 'zombie', 'weapons', 'transports', 'players', 'fallers', 'misc', 'actors', 'effectors', 'standables',
       'events', 'lights+anim', 'fx', 'after']
print('\n== by phase (share of the tic%s)' % (', ms a tic at %.1f' % TICMS if TICMS else ''))
c = collections.Counter(s[4] for s in world)
for k, v in sorted(c.items(), key=lambda x: -x[1]):
    print('  %-12s %s' % (phn[k] if k < len(phn) else k, pct(v)))

print('\n== by script (inclusive of its engine calls; an event run from an actor counts for the event)')
c = collections.Counter(s[2] for s in world)
for k, v in c.most_common(TOP):
    print('  %-40s %s' % (ctxname(k), pct(v)))

def realfn(s):
    return short(fn_of[s[0] - bias][1])

def innerfn(s):
    return short(fn_of[s[0] - bias][0])

print('\n== by function (outermost, i.e. not inlined)')
c = collections.Counter(realfn(s) for s in world)
for k, v in c.most_common(TOP):
    print('  %-40s %s' % (k, pct(v)))

print('\n== script lines (all their samples; own = in VM_Execute itself and the variable helpers)')
own_fns = {'VM_Execute', 'Gv_GetVar', 'Gv_SetVar', 'Gv_GetArrayOrStruct', 'VM_GetStruct', 'Gv_GetArrayValue',
           'VM_SetStruct', 'Gv_GetVarX', 'Gv_SetVarX'}
lines = collections.Counter()
own = collections.Counter()
callees = collections.defaultdict(collections.Counter)
lctx = collections.defaultdict(collections.Counter)
for s in world:
    if s[1] < 0:
        continue
    key = (fileof(s[1]), s[3])
    lines[key] += 1
    f = realfn(s)
    if f in own_fns or f.startswith('VM_') or f.startswith('Gv_'):
        own[key] += 1
    else:
        callees[key][f] += 1
    lctx[key][s[2]] += 1
srclines = {}
def srcline(fn, ln):
    if fn not in srclines:
        try:
            srclines[fn] = open(os.path.join(SRC, fn), errors='replace').read().splitlines()
        except OSError:
            srclines[fn] = []
    L = srclines[fn]
    return L[ln - 1].strip()[:70] if 0 < ln <= len(L) else ''
for key, v in lines.most_common(TOP):
    cl = ', '.join('%s %d' % (k, n) for k, n in callees[key].most_common(3))
    cx = ctxname(lctx[key].most_common(1)[0][0])
    print('  %s:%d %s (own %d; %s) [%s]  %s' % (key[0], key[1], pct(v), own[key], cl, cx, srcline(key[0], key[1])))

for FN in [f for f in opts.get('fn', '').split(',') if f]:
    print('\n== inside %s: source lines (innermost)' % FN)
    c = collections.Counter()
    for s in world:
        if realfn(s) == FN:
            loc = fn_of[s[0] - bias]
            c[re.sub(r'.*/', '', loc[2]) + ' ' + short(loc[0])] += 1
    for k, v in c.most_common(TOP):
        print('  %-60s %s' % (k, pct(v)))
if 'noscript' in opts:
    print('\n== (no script) samples by phase and function')
    c = collections.Counter((phn[s[4]] if s[4] < len(phn) else s[4], realfn(s), short(fn_of[s[0] - bias][0])) for s in world if s[1] < 0)
    for k, v in c.most_common(TOP):
        print('  %-50s %s' % (' / '.join(map(str, k)), pct(v)))
