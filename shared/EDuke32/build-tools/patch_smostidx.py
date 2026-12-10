"""EDuke32 classic renderer, the MiSTer perf goal (WindyCityJess, written with AI assistance, 2026-12-09): the
sprite and mask-wall loops over the walls drawn so far, through an index by screen column.

After patch_smostx.py the six loops `for (i=smostwallcnt-1; i>=0; i--) { if (smostx1[i] > R || smostx2[i] < L)
continue; ...}` still visit every wall drawn this frame for every sprite. Counted on the PC with WWII GI Platoon Leader
(a demo from the Hill 41 start, turning and walking): 263 sprites and about 240 such walls a frame, 34,000 visits a
frame of which 12,000 get past the reject; in instructions those visits were close to half of classicDrawSprite's own
work (callgrind).

Now the walls are listed by blocks of 32 screen columns (built when first needed after the list changed: each entry
in every block its range [min(x1,x2), max(x1,x2)] touches, ascending, clamped to the screen's blocks). A loop whose
range [L,R] lies in at most four blocks walks those lists from the top, merged and without duplicates, so it visits
the same entries that pass the old reject, in the same descending order, and skips the others; a wider range walks
all of them as before. The old reject stays as the first statement of every loop, so what a loop does with an entry
is unchanged. Exact because: an entry passes the reject only if L <= x2 and x1 <= R, then [L,R] and [min,max] of the
entry overlap, so their blocks (clamping is monotonic) overlap; the order is the old order with only entries removed
that the reject would have skipped. The list changes only where smostwallcnt is set or incremented (drawrooms), and
each of those bumps a generation the index is checked against.
COLLOOPS_TEST (a compiler define, the identity tests' host build): the old full walk while colloops_mode == 0.
usage: patch_smostidx.py <eduke32 tree>  (idempotent; needs patch_smostx.py)"""
import os, re, sys
root = sys.argv[1]
p = os.path.join(root, 'source/build/src/engine.cpp')
s = open(p, encoding='utf-8', newline='').read()
if 'smostidx_iter' in s:
    print('engine.cpp already'); sys.exit(0)
assert 'smostx1[' in s, 'patch_smostx.py first'
nl = '\r\n' if '\r\n' in s else '\n'

def one(old, new, count=1):
    global s
    old = old.replace('\n', nl); new = new.replace('\n', nl)
    assert s.count(old) == count, (old[:80], s.count(old))
    s = s.replace(old, new)

one('static int32_t smostwall[MAXWALLSB], smostwallcnt = -1;\n',
'''static int32_t smostwall[MAXWALLSB], smostwallcnt = -1;

// patch_smostidx.py: the smostwall entries by blocks of 32 screen columns, for the sprite and mask-wall loops
#define SMOSTIDX_SHIFT 5
#define SMOSTIDX_MAXBLK ((MAXXDIM >> SMOSTIDX_SHIFT) + 2)
#define SMOSTIDX_CAP (MAXWALLSB * 2)
#define SMOSTIDX_MAXSPAN 4
static uint32_t smostidx_gen = 1, smostidx_builtgen = 0;  // the list's generation, and the one indexed
static int32_t smostidx_nblk, smostidx_ok;
static int32_t smostidx_start[SMOSTIDX_MAXBLK + 1];
static uint16_t smostidx_list[SMOSTIDX_CAP];
#ifdef COLLOOPS_TEST
extern int colloops_mode;
#endif

static inline int32_t smostidx_blk(int32_t x)
{
    x >>= SMOSTIDX_SHIFT;
    return x < 0 ? 0 : (x >= smostidx_nblk ? smostidx_nblk - 1 : x);
}

static void smostidx_build(void)
{
    smostidx_builtgen = smostidx_gen;
    smostidx_ok = 0;
    smostidx_nblk = (xdimen >> SMOSTIDX_SHIFT) + 1;
    if (smostidx_nblk > SMOSTIDX_MAXBLK || smostwallcnt <= 0 || smostwallcnt > 65536)
        return;
    int32_t *const cnt = smostidx_start;
    Bmemset(cnt, 0, sizeof(int32_t) * (smostidx_nblk + 1));
    int32_t total = 0;
    for (int32_t i = 0; i < smostwallcnt; i++)
    {
        int32_t const a = smostidx_blk(min(smostx1[i], smostx2[i])), b = smostidx_blk(max(smostx1[i], smostx2[i]));
        for (int32_t k = a; k <= b; k++) cnt[k + 1]++;
        total += b - a + 1;
    }
    if (total > SMOSTIDX_CAP)
        return;
    for (int32_t k = 0; k < smostidx_nblk; k++) cnt[k + 1] += cnt[k];
    static int32_t fill[SMOSTIDX_MAXBLK];
    Bmemcpy(fill, cnt, sizeof(int32_t) * smostidx_nblk);
    for (int32_t i = 0; i < smostwallcnt; i++)
    {
        int32_t const a = smostidx_blk(min(smostx1[i], smostx2[i])), b = smostidx_blk(max(smostx1[i], smostx2[i]));
        for (int32_t k = a; k <= b; k++) smostidx_list[fill[k]++] = (uint16_t)i;
    }
    smostidx_ok = 1;
}

// the indices i of smostwall, from the top down, that may pass `smostx1[i] > R || smostx2[i] < L`; -1 at the end
struct smostidx_iter
{
    uint16_t const *p[SMOSTIDX_MAXSPAN], *e[SMOSTIDX_MAXSPAN];
    int32_t n, i;

    smostidx_iter(int32_t const L, int32_t const R)
    {
        n = -1;  // the full walk
        i = smostwallcnt;
#ifdef COLLOOPS_TEST
        L_ = L; R_ = R;
        if (colloops_mode == 0) return;
#endif
        if (smostidx_builtgen != smostidx_gen) smostidx_build();
        if (!smostidx_ok) return;
        int32_t const a = smostidx_blk(min(L, R)), b = smostidx_blk(max(L, R));
        if (b - a >= SMOSTIDX_MAXSPAN) return;
        n = 0;
        for (int32_t k = a; k <= b; k++)
        {
            if (smostidx_start[k + 1] == smostidx_start[k]) continue;
            e[n] = &smostidx_list[smostidx_start[k]];
            p[n] = &smostidx_list[smostidx_start[k + 1] - 1];
            n++;
        }
    }

#ifdef COLLOOPS_TEST
    // the identity test's shadow check: every entry the index skips must be one the old reject skips
    int32_t L_, R_, last_ = -2;
    static long skipped_bad, visits, walks;
    inline int32_t next(void)
    {
        int32_t const v = next_();
        if (n >= 0)
        {
            if (last_ == -2) { last_ = smostwallcnt; walks++; }
            if (v >= last_) skipped_bad++;  // not descending, or a duplicate
            for (int32_t j = last_ - 1; j > v; j--)
                if (!(smostx1[j] > R_ || smostx2[j] < L_)) skipped_bad++;
            last_ = v;
        }
        if (v >= 0) visits++;
        return v;
    }
    inline int32_t next_(void)
#else
    inline int32_t next(void)
#endif
    {
        if (n < 0) return --i;
        if (n == 1) return (p[0] >= e[0]) ? *p[0]-- : -1;
        int32_t best = -1;
        for (int32_t k = 0; k < n; k++)
            if (p[k] >= e[k] && *p[k] > best) best = *p[k];
        if (best < 0) return -1;
        for (int32_t k = 0; k < n; k++)
            if (p[k] >= e[k] && *p[k] == best) p[k]--;
        return best;
    }
};
#ifdef COLLOOPS_TEST
long smostidx_iter::skipped_bad, smostidx_iter::visits, smostidx_iter::walks;
static struct smostidx_report { ~smostidx_report() {
    fprintf(stderr, "smostidx: %ld indexed walks, %ld entries visited, %ld wrongly skipped or out of order\\n",
            smostidx_iter::walks, smostidx_iter::visits, smostidx_iter::skipped_bad); } } smostidx_report_;
#endif
''')

# every change of the list bumps the generation
n = s.count('smostwallcnt++;')
assert n == 5, n
s = s.replace('smostwallcnt++;', 'smostwallcnt++; smostidx_gen++;')
one('                        smostwallcnt = startsmostwallcnt;\n',
    '                        smostwallcnt = startsmostwallcnt; smostidx_gen++;\n')
one('    maskwallcnt = 0; smostwallcnt = 0; smostcnt = 0; spritesortcnt = 0;\n',
    '    maskwallcnt = 0; smostwallcnt = 0; smostcnt = 0; spritesortcnt = 0; smostidx_gen++;\n')

# the six loops
pat = re.compile(r'for \(i=smostwallcnt-1; i>=0; i--\)(\r?\n\s*\{\r?\n\s*)if \(smostx1\[i\] > (\w+) \|\| smostx2\[i\] < (\w+)\) continue;')
s, k = pat.subn(lambda m: 'for (smostidx_iter smostit(%s, %s); (i = smostit.next()) >= 0; )%sif (smostx1[i] > %s || smostx2[i] < %s) continue;'
                % (m.group(3), m.group(2), m.group(1), m.group(2), m.group(3)), s)
assert k == 5, k
one('''    for (bssize_t i=smostwallcnt-1; i>=0; i--)
    {
        if (smostx1[i] > xb2[z] || smostx2[i] < xb1[z]) continue;''',
'''    smostidx_iter smostit(xb1[z], xb2[z]);
    for (bssize_t i; (i = smostit.next()) >= 0; )
    {
        if (smostx1[i] > xb2[z] || smostx2[i] < xb1[z]) continue;''')
assert s.count('smostit.next()') == 6
open(p, 'w', encoding='utf-8', newline='').write(s)
print('engine.cpp patched: the smost index, 6 loops, 7 generation bumps')
