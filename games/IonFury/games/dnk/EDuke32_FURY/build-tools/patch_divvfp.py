"""MiSTer: 32-bit divisions on the FPU.

The Cortex-A9 has no divide instruction: a 32-bit division is libgcc's
__udivsi3 loop, 125ns measured. A double division on the VFP with an exact
fix-up from the remainder gives the same quotient in 81ns (divbench.c). Used
where the port already divides on 32 bits: misterdivide64()'s small case and
tabledivide32()'s divisors past the table.
usage: patch_divvfp.py <eduke32/source/build/include/pragmas.h>
"""
import sys

path = sys.argv[1]
src = open(path, encoding='utf-8').read()
if 'misterdivideu32' in src:
    print('already patched'); sys.exit(0)

old = '''// The MiSTer's Cortex-A9 has no integer division: a 64-bit one is a loop in
// libgcc, and libdivide's divider for a new divisor (on 32 bits) takes two or
// more of them, 1.5us. The FPU's double division gives the quotient of most
// (a 32-bit one) in 0.4us, made exact with its remainder: the same results.
static inline int64_t misterdivide64(int64_t const n, int64_t const d)
{
    uint64_t const un = n < 0 ? -(uint64_t)n : (uint64_t)n;
    uint64_t const ud = d < 0 ? -(uint64_t)d : (uint64_t)d;
    uint64_t q;

    if (((un | ud) >> 32) == 0)
        q = (uint32_t)un / (uint32_t)ud;
'''
new = '''// A 32-bit division on the FPU too: libgcc's __udivsi3 is a loop (125ns),
// the double division with the fix-up 81ns. A 32-bit value is exact in a
// double, so the quotient is off by one at most and the remainder tells.
static inline uint32_t misterdivideu32(uint32_t const n, uint32_t const d)
{
    if (d > 0x7fffffffu)
        return n >= d;

    uint32_t q = (uint32_t)((double)n / (double)d);
    uint32_t const r = n - q * d;

    if ((int32_t)r < 0)
        q--;
    else if (r >= d)
        q++;
    return q;
}

// The MiSTer's Cortex-A9 has no integer division: a 64-bit one is a loop in
// libgcc, and libdivide's divider for a new divisor (on 32 bits) takes two or
// more of them, 1.5us. The FPU's double division gives the quotient of most
// (a 32-bit one) in 0.4us, made exact with its remainder: the same results.
static inline int64_t misterdivide64(int64_t const n, int64_t const d)
{
    uint64_t const un = n < 0 ? -(uint64_t)n : (uint64_t)n;
    uint64_t const ud = d < 0 ? -(uint64_t)d : (uint64_t)d;
    uint64_t q;

    if (((un | ud) >> 32) == 0)
        q = misterdivideu32((uint32_t)un, (uint32_t)ud);
'''
assert src.count(old) == 1, 'misterdivide64'
src = src.replace(old, new)

old = '''    // libgcc's 32-bit division is quicker than a new divider (MiSTer)
    if (!((uint32_t)d < DIVTABLESIZE))
        return n / d;
'''
new = '''    // the FPU's division is quicker than a new divider or libgcc's loop (MiSTer)
    if (!((uint32_t)d < DIVTABLESIZE))
    {
        uint32_t const q = misterdivideu32(n < 0 ? 0u - (uint32_t)n : (uint32_t)n, d < 0 ? 0u - (uint32_t)d : (uint32_t)d);
        return ((n ^ d) < 0) ? -(int32_t)q : (int32_t)q;
    }
'''
assert src.count(old) == 1, 'tabledivide32'
src = src.replace(old, new)
open(path, 'w', encoding='utf-8', newline='\n').write(src)
print('patched')
