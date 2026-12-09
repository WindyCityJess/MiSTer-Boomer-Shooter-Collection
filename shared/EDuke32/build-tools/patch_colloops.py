"""EDuke32 classic renderer, the MiSTer perf goal (WindyCityJess, written with AI assistance, 2026-12-08): the
column and span loops of a-c.cpp on the Cortex-A9.

Sampled on the SS1 (WWII GI Platoon Leader, Hill 41; PERF.md 2026-12-07/08): mvlineasm4 6,460 of 48,844 samples,
hlineasm4 2,400, vlineasm4 1,698. What the ARM build ran before this:
- mvlineasm4 / vlineasm4 with a power-of-two tile height: the MiSTer loops of 2026-10-24 (one masked column after the
  other; two wall columns at a time with a halfword store), the shift in a register (`lsr` + `ldrb`), the sprite
  saturation as `movcs/movcc/orr`.
- with any other tile height (CLASSIC_NONPOW2_YSIZE_SPRITES / _WALLS: globalshiftval 0, glogy 0; most sprites, whose
  heights are seldom a power of two, and every tile 512 or more high): upstream's four columns at once, which the A9
  cannot hold in registers: the pointers and globaltilesizy were loaded from the stack and memory for every pixel.
- hlineasm4: one byte stored per pixel.
Now (all under MISTER_ARM, the x86 / PC build is unchanged):
- one masked column at a time, two rows per pass (both texel loads issued before the stores), the height's shift as
  an immediate (`ldrb rX, [buf, vplc, lsr #SH]`, a template for each SH 16..31), the saturation as `cmp; mvncc`, and
  a loop without it when the column does not saturate. Any height: the same loop with `umull` by the height, kept
  in a register. mvlineasm1 takes the same loops.
- the wall columns two at a time as before (halfword stores), with the immediate shift; any height likewise with
  `umull`, two columns at a time instead of four from the stack.
- hlineasm4: four pixels into one aligned word store.
Every pixel and every vplc stays as upstream's C computes it: the index expressions are the same ones (a variable
shift wherever SH is outside 16..31, as before), the 255 test, the shade table, the order of vplc's add and
saturation. Only the order of the stores within one call changes (columns one after another, as the 2026-10-24
loops already did), and the four bytes of an hline word land together.
`A_C_MISTER_LOOPS` (a compiler define) turns the same loops on in a PC build, for the identity tests
(scratchpad colloops: test_colloops.cpp, the host shadow build).
usage: patch_colloops.py <eduke32 tree>  (idempotent)"""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'source/build/src/a-c.cpp')
s = open(p, encoding='utf-8', newline='').read()
if 'patch_colloops.py' in s:
    print('a-c.cpp already'); sys.exit(0)
crlf = '\r\n' in s
nl = '\r\n' if crlf else '\n'

def one(old, new):
    global s
    old = old.replace('\n', nl); new = new.replace('\n', nl)
    assert s.count(old) == 1, (old[:80], s.count(old))
    s = s.replace(old, new)

# the switch: also in a PC build with A_C_MISTER_LOOPS, for the identity tests
one('''#if defined MISTER_HYBRID && defined __arm__
# define MISTER_ARM 1
# define MISTER_ARM_CODE __attribute__((target("arm")))
#else''',
'''#if defined MISTER_HYBRID && defined __arm__
# define MISTER_ARM 1
# define MISTER_ARM_CODE __attribute__((target("arm")))
#elif defined A_C_MISTER_LOOPS
// the MiSTer's loops in a PC build, to test them against upstream's (patch_colloops.py)
# define MISTER_ARM 1
# define MISTER_ARM_CODE
#else''')

# hlineasm4: four pixels to one aligned word
one('''    const vec2_t log32 = { 32-log.x, 32-log.y };
    char *pp = (char *)p;
''',
'''    const vec2_t log32 = { 32-log.x, 32-log.y };
    char *pp = (char *)p;

#if MISTER_ARM
    // patch_colloops.py: cnt+1 pixels from p down, the same index as below; four of them stored as one word
    // (little-endian: the first pixel, the highest address, in the top byte)
    {
        uint8_t const *const A_C_RESTRICT pal8 = (uint8_t const *)palptr;
        uint8_t const *const A_C_RESTRICT buf8 = (uint8_t const *)buf;
        uint8_t *A_C_RESTRICT q = (uint8_t *)pp;
        bssize_t n = cnt+1;
        // (the empty asm keeps the compiler from making a bx and by for each of the four pixels, too many registers)
# define MCL_HPIX() pal8[buf8[((bx>>log32.x)<<log.y)+(by>>log32.y)]]; bx -= inc.x; by -= inc.y; \
            __asm__("" : "+r"(bx), "+r"(by))
        for (; n > 0 && ((uintptr_t)q & 3) != 3; n--, q--)
        {
            uint32_t const c = MCL_HPIX();
            *q = c;
        }
        for (; n >= 4; n -= 4, q -= 4)
        {
            uint32_t const c3 = MCL_HPIX();
            uint32_t const c2 = MCL_HPIX();
            uint32_t const c1 = MCL_HPIX();
            uint32_t const c0 = MCL_HPIX();
            *(uint32_t *)(q-3) = c0 | (c1<<8) | (c2<<16) | (c3<<24);
        }
        for (; n > 0; n--, q--)
        {
            uint32_t const c = MCL_HPIX();
            *q = c;
        }
# undef MCL_HPIX
        return;
    }
#endif
''')

# the column helpers, before vlineasm4
one('''// cnt >= 1
MISTER_ARM_CODE void vlineasm4(bssize_t cnt, char *p)
{''',
'''#if MISTER_ARM
// patch_colloops.py: the column loops of vlineasm4, mvlineasm4 and mvlineasm1.
// SH 16..31: a power-of-two height, vplc >> SH with SH an immediate; SH 0: any height (glogy 0), the texel
// row ((uint64_t)vplc * globaltilesizy) >> 32 (ourmulscale32); SH -1: vplc >> arg, the shift in a register (glogy
// outside 16..31, as the loops before). arg: globaltilesizy for SH 0, glogy for SH -1.
# define MCL_INLINE inline __attribute__((always_inline))
# define MCL_IDX(v) (SH > 0 ? (v) >> (SH & 31) : SH == 0 ? (uint32_t)(((uint64_t)(v) * arg) >> 32) : (v) >> arg)

// vplc += vinc, and with saturation (sprites not flipped) all ones once it wrapped: upstream's
// vplc |= g_saturate & -(vplc < vinc), g_saturate -1
template <bool SAT>
static MCL_INLINE uint32_t mcl_step(uint32_t const vplc, uint32_t const vinc)
{
    uint32_t const v = vplc + vinc;
    return (SAT && v < vinc) ? UINT32_MAX : v;
}

// one masked column, n >= 1 rows; returns vplc after them
template <int SH, bool SAT>
static MISTER_ARM_CODE uint32_t mcl_mcol(uint8_t const *const A_C_RESTRICT buf, uint8_t const *const A_C_RESTRICT pal,
                                         uint32_t vplc, uint32_t const vinc, uint8_t *A_C_RESTRICT pp,
                                         int32_t const ourbpl, bssize_t n, uint32_t const arg)
{
    for (; n >= 2; n -= 2)
    {
        uint32_t const v1 = mcl_step<SAT>(vplc, vinc);
        uint32_t const c0 = buf[MCL_IDX(vplc)];
        uint32_t const c1 = buf[MCL_IDX(v1)];
        vplc = mcl_step<SAT>(v1, vinc);
        if (c0 != 255) pp[0] = pal[c0];
        if (c1 != 255) pp[ourbpl] = pal[c1];
        pp += ourbpl*2;
    }
    if (n > 0)
    {
        uint32_t const c0 = buf[MCL_IDX(vplc)];
        if (c0 != 255) pp[0] = pal[c0];
        vplc = mcl_step<SAT>(vplc, vinc);
    }
    return vplc;
}

typedef uint32_t (*mcl_mcol_t)(uint8_t const *, uint8_t const *, uint32_t, uint32_t, uint8_t *, int32_t, bssize_t, uint32_t);

# define MCL_CASES(F, ...) \\
    case 16: return F<16, ##__VA_ARGS__>; case 17: return F<17, ##__VA_ARGS__>; case 18: return F<18, ##__VA_ARGS__>; \\
    case 19: return F<19, ##__VA_ARGS__>; case 20: return F<20, ##__VA_ARGS__>; case 21: return F<21, ##__VA_ARGS__>; \\
    case 22: return F<22, ##__VA_ARGS__>; case 23: return F<23, ##__VA_ARGS__>; case 24: return F<24, ##__VA_ARGS__>; \\
    case 25: return F<25, ##__VA_ARGS__>; case 26: return F<26, ##__VA_ARGS__>; case 27: return F<27, ##__VA_ARGS__>; \\
    case 28: return F<28, ##__VA_ARGS__>; case 29: return F<29, ##__VA_ARGS__>; case 30: return F<30, ##__VA_ARGS__>; \\
    case 31: return F<31, ##__VA_ARGS__>; case 0: return F<0, ##__VA_ARGS__>; default: return F<-1, ##__VA_ARGS__>;

template <bool SAT>
static mcl_mcol_t mcl_mcol_pick(int32_t const logy)
{
    switch (logy) { MCL_CASES(mcl_mcol, SAT) }
}

// two wall columns side by side (p even), n >= 1 rows, one halfword a row; vplc[0..1] in and out
template <int SH>
static MISTER_ARM_CODE void mcl_vcol2(uint8_t const *const A_C_RESTRICT buf0, uint8_t const *const A_C_RESTRICT pal0,
                                      uint8_t const *const A_C_RESTRICT buf1, uint8_t const *const A_C_RESTRICT pal1,
                                      uint32_t *const vplc, uint32_t const vinc0, uint32_t const vinc1,
                                      uint8_t *A_C_RESTRICT pp, int32_t const ourbpl, bssize_t n, uint32_t const arg)
{
    uint32_t v0 = vplc[0], v1 = vplc[1];
    do
    {
        uint32_t const c0 = pal0[buf0[MCL_IDX(v0)]];
        uint32_t const c1 = pal1[buf1[MCL_IDX(v1)]];
        *(uint16_t *)pp = c0 | (c1<<8);
        v0 += vinc0;
        v1 += vinc1;
        pp += ourbpl;
    }
    while (--n > 0);
    vplc[0] = v0;
    vplc[1] = v1;
}

typedef void (*mcl_vcol2_t)(uint8_t const *, uint8_t const *, uint8_t const *, uint8_t const *, uint32_t *, uint32_t,
                            uint32_t, uint8_t *, int32_t, bssize_t, uint32_t);

static mcl_vcol2_t mcl_vcol2_pick(int32_t const logy)
{
    switch (logy) { MCL_CASES(mcl_vcol2) }
}

# undef MCL_CASES
# undef MCL_IDX
#endif

// cnt >= 1
MISTER_ARM_CODE void vlineasm4(bssize_t cnt, char *p)
{''')

# vlineasm4: the MiSTer block
one('''#if MISTER_ARM
    if (EDUKE32_PREDICT_TRUE(glogy))
    {
        // two columns at a time, a halfword stored
        int32_t const logy = glogy, ourbpl = bpl;
        for (int i = 0; i < 4; i += 2)
        {
            char const *const A_C_RESTRICT pal0 = (char const *)palookupoffse[i], *const A_C_RESTRICT buf0 = (char const *)bufplce[i];
            char const *const A_C_RESTRICT pal1 = (char const *)palookupoffse[i+1], *const A_C_RESTRICT buf1 = (char const *)bufplce[i+1];
            uint32_t vplc0 = vplce[i], vplc1 = vplce[i+1];
            uint32_t const vinc0 = vince[i], vinc1 = vince[i+1];
            char *A_C_RESTRICT pp = p + i;
            for (bssize_t n = cnt; n > 0; n--)
            {
                *(uint16_t *)pp = (uint8_t)pal0[buf0[vplc0 >> logy]] | (uint8_t)pal1[buf1[vplc1 >> logy]] << 8;
                vplc0 += vinc0;
                vplc1 += vinc1;
                pp += ourbpl;
            }
            vplce[i] = vplc0;
            vplce[i+1] = vplc1;
        }
        return;
    }
#endif
''',
'''#if MISTER_ARM
    if (cnt > 0)
    {
        // two columns at a time, a halfword stored (patch_colloops.py: any height, the shift an immediate)
        int32_t const logy = glogy;
        uint32_t const arg = logy ? (uint32_t)logy : (uint32_t)globaltilesizy;
        mcl_vcol2_t const f = mcl_vcol2_pick(logy);
        for (int i = 0; i < 4; i += 2)
            f((uint8_t const *)bufplce[i], (uint8_t const *)palookupoffse[i], (uint8_t const *)bufplce[i+1],
              (uint8_t const *)palookupoffse[i+1], &vplce[i], vince[i], vince[i+1], (uint8_t *)p + i, bpl, cnt, arg);
    }
    return;
#endif
''')

# mvlineasm1: the same column loop (cnt+1 rows)
one('''int32_t mvlineasm1(int32_t vinc, intptr_t paloffs, bssize_t cnt, uint32_t vplc, intptr_t bufplc, intptr_t p)
{
    char ch;
''',
'''int32_t mvlineasm1(int32_t vinc, intptr_t paloffs, bssize_t cnt, uint32_t vplc, intptr_t bufplc, intptr_t p)
{
#if MISTER_ARM
    // patch_colloops.py
    if (cnt >= 0)
    {
        int32_t const logy = glogy;
        uint32_t const arg = logy ? (uint32_t)logy : (uint32_t)globaltilesizy;
        mcl_mcol_t const f = g_saturate ? mcl_mcol_pick<true>(logy) : mcl_mcol_pick<false>(logy);
        return f((uint8_t const *)bufplc, (uint8_t const *)paloffs, vplc, vinc, (uint8_t *)p, bpl, cnt+1, arg);
    }
#endif
    char ch;
''')

# mvlineasm4: the MiSTer block
one('''#if MISTER_ARM
    if (EDUKE32_PREDICT_TRUE(glogy))
    {
        // one column after the other
        int32_t const logy = glogy, ourbpl = bpl, saturate = g_saturate;
        for (int i = 0; i < 4; i++)
        {
            char const *const A_C_RESTRICT pal = (char const *)palookupoffse[i];
            uint8_t const *const A_C_RESTRICT buf = (uint8_t const *)bufplce[i];
            uint32_t vplc = vplce[i];
            uint32_t const vinc = vince[i];
            char *A_C_RESTRICT pp = p + i;
            for (bssize_t n = cnt; n > 0; n--)
            {
                uint8_t const ch = buf[vplc >> logy];
                if (ch != 255)
                    *pp = pal[ch];
                vplc += vinc;
                vplc |= saturate & -(vplc < vinc);
                pp += ourbpl;
            }
            vplce[i] = vplc;
        }
        return;
    }
#endif
''',
'''#if MISTER_ARM
    if (cnt > 0)
    {
        // one column after the other (patch_colloops.py: any height, two rows a pass, the shift an immediate)
        int32_t const logy = glogy, ourbpl = bpl;
        uint32_t const arg = logy ? (uint32_t)logy : (uint32_t)globaltilesizy;
        mcl_mcol_t const f = g_saturate ? mcl_mcol_pick<true>(logy) : mcl_mcol_pick<false>(logy);
        for (int i = 0; i < 4; i++)
            vplce[i] = f((uint8_t const *)bufplce[i], (uint8_t const *)palookupoffse[i], vplce[i], vince[i],
                         (uint8_t *)p + i, ourbpl, cnt, arg);
    }
    return;
#endif
''')

open(p, 'w', encoding='utf-8', newline='').write(s)
print('a-c.cpp patched: hlineasm4, vlineasm4, mvlineasm1, mvlineasm4')
