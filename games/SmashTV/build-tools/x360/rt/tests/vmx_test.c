// vmx_test.c: proves rt/ppc_vmx.c (the fast vector helpers) against its first, byte-by-byte version
// (ppc_vmx_old.c, the same functions under the names old_vx_*). Every function runs many thousands of random and
// edge-case inputs through both; the whole machine state (every register, the condition fields) and the guest
// memory around the address must come out the same bit for bit. Three kinds of comparison:
//   EXACT  new == old, always.
//   FLOAT  the float arithmetic that the NEON build does in NEON: a NaN result may be any NaN (which operand's NaN
//          comes out when several are NaN depends on the host and on the order the compiler gives the operands,
//          in the old version too); otherwise new == old in the portable build, and in the NEON build new must
//          equal the model written here of NEON's arithmetic (denormals count as zero and are flushed to zero).
//          The cases that differ from old are counted: in NaN bits only, or in value (denormals).
//   REF    where the new one differs from the old one on purpose (vmaxfp, vminfp, vsl, vsr): new must equal the
//          independent reference written here; the cases where old disagrees with the reference are counted, and
//          on the inputs where the old one was right, old must agree with it too.
// The guest arena is the real size (256 MB, untouched pages cost nothing) between two forbidden pages, so a read
// or write outside it, even by one byte, stops the test.
//   vmx_test [cases per function, default 20000]      the test; exit code 0 = all passed
//   vmx_test bench [million calls, default 20]        times the hot functions, old and new (native runs only)
// MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
#define _GNU_SOURCE
#include "ppc.h"
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <time.h>

uint8_t* ppc_mem;
#if defined(__ARM_NEON) && !defined(VX_PORTABLE)
#define NEON_BUILD 1
#else
#define NEON_BUILD 0
#endif

// ---- the functions: name, shape of the arguments, what to feed, how to compare
enum { K_MEM, K_DB, K_DAB, K_DABC, K_DABI, K_DBI, K_DI, K_DBII };
enum { G_INT, G_FLOAT };
enum { EXACT, FLOAT, REF };
#define FUNCTIONS(X) \
    X(lvx, K_MEM, G_INT, EXACT, 0, 0) X(stvx, K_MEM, G_INT, EXACT, 0, 0) X(lvlx, K_MEM, G_INT, EXACT, 0, 0) \
    X(lvrx, K_MEM, G_INT, EXACT, 0, 0) X(stvlx, K_MEM, G_INT, EXACT, 0, 0) X(stvrx, K_MEM, G_INT, EXACT, 0, 0) \
    X(stvewx, K_MEM, G_INT, EXACT, 0, 0) X(stvehx, K_MEM, G_INT, EXACT, 0, 0) X(stvebx, K_MEM, G_INT, EXACT, 0, 0) \
    X(lvsl, K_MEM, G_INT, EXACT, 0, 0) X(lvsr, K_MEM, G_INT, EXACT, 0, 0) \
    X(and, K_DAB, G_INT, EXACT, 0, 0) X(andc, K_DAB, G_INT, EXACT, 0, 0) X(or, K_DAB, G_INT, EXACT, 0, 0) \
    X(xor, K_DAB, G_INT, EXACT, 0, 0) X(nor, K_DAB, G_INT, EXACT, 0, 0) X(sel, K_DABC, G_INT, EXACT, 0, 0) \
    X(perm, K_DABC, G_INT, EXACT, 0, 0) X(sldoi, K_DABI, G_INT, EXACT, 0, 15) X(slo, K_DAB, G_INT, EXACT, 0, 0) \
    X(sro, K_DAB, G_INT, EXACT, 0, 0) X(sl, K_DAB, G_INT, REF, 0, 0) X(sr, K_DAB, G_INT, REF, 0, 0) \
    X(spltw, K_DBI, G_INT, EXACT, 0, 31) X(splth, K_DBI, G_INT, EXACT, 0, 31) X(spltb, K_DBI, G_INT, EXACT, 0, 31) \
    X(spltisw, K_DI, G_INT, EXACT, -16, 15) X(spltish, K_DI, G_INT, EXACT, -16, 15) X(spltisb, K_DI, G_INT, EXACT, -16, 15) \
    X(addfp, K_DAB, G_FLOAT, FLOAT, 0, 0) X(subfp, K_DAB, G_FLOAT, FLOAT, 0, 0) X(mulfp, K_DAB, G_FLOAT, FLOAT, 0, 0) \
    X(maxfp, K_DAB, G_FLOAT, REF, 0, 0) X(minfp, K_DAB, G_FLOAT, REF, 0, 0) \
    X(refp, K_DB, G_FLOAT, EXACT, 0, 0) X(rsqrtefp, K_DB, G_FLOAT, EXACT, 0, 0) X(rfin, K_DB, G_FLOAT, EXACT, 0, 0) \
    X(rfiz, K_DB, G_FLOAT, EXACT, 0, 0) X(rfip, K_DB, G_FLOAT, EXACT, 0, 0) X(rfim, K_DB, G_FLOAT, EXACT, 0, 0) \
    X(maddfp, K_DABC, G_FLOAT, FLOAT, 0, 0) X(nmsubfp, K_DABC, G_FLOAT, FLOAT, 0, 0) \
    X(msum3fp, K_DAB, G_FLOAT, FLOAT, 0, 0) X(msum4fp, K_DAB, G_FLOAT, FLOAT, 0, 0) \
    X(cfsx, K_DBI, G_INT, EXACT, 0, 31) X(cfux, K_DBI, G_INT, EXACT, 0, 31) \
    X(ctsxs, K_DBI, G_FLOAT, EXACT, 0, 31) X(ctuxs, K_DBI, G_FLOAT, EXACT, 0, 31) \
    X(adduwm, K_DAB, G_INT, EXACT, 0, 0) X(subuwm, K_DAB, G_INT, EXACT, 0, 0) X(slw, K_DAB, G_INT, EXACT, 0, 0) \
    X(srw, K_DAB, G_INT, EXACT, 0, 0) X(sraw, K_DAB, G_INT, EXACT, 0, 0) X(rlw, K_DAB, G_INT, EXACT, 0, 0) \
    X(maxsw, K_DAB, G_INT, EXACT, 0, 0) X(minsw, K_DAB, G_INT, EXACT, 0, 0) X(maxuw, K_DAB, G_INT, EXACT, 0, 0) \
    X(minuw, K_DAB, G_INT, EXACT, 0, 0) X(adduhm, K_DAB, G_INT, EXACT, 0, 0) X(subuhm, K_DAB, G_INT, EXACT, 0, 0) \
    X(slh, K_DAB, G_INT, EXACT, 0, 0) X(srh, K_DAB, G_INT, EXACT, 0, 0) X(srah, K_DAB, G_INT, EXACT, 0, 0) \
    X(addubm, K_DAB, G_INT, EXACT, 0, 0) X(sububm, K_DAB, G_INT, EXACT, 0, 0) X(slb, K_DAB, G_INT, EXACT, 0, 0) \
    X(srb, K_DAB, G_INT, EXACT, 0, 0) X(srab, K_DAB, G_INT, EXACT, 0, 0) X(addubs, K_DAB, G_INT, EXACT, 0, 0) \
    X(sububs, K_DAB, G_INT, EXACT, 0, 0) X(maxub, K_DAB, G_INT, EXACT, 0, 0) X(minub, K_DAB, G_INT, EXACT, 0, 0) \
    X(avgub, K_DAB, G_INT, EXACT, 0, 0) X(addsws, K_DAB, G_INT, EXACT, 0, 0) X(addshs, K_DAB, G_INT, EXACT, 0, 0) \
    X(subshs, K_DAB, G_INT, EXACT, 0, 0) \
    X(upkhsb, K_DB, G_INT, EXACT, 0, 0) X(upklsb, K_DB, G_INT, EXACT, 0, 0) X(upkhsh, K_DB, G_INT, EXACT, 0, 0) \
    X(upklsh, K_DB, G_INT, EXACT, 0, 0) X(mrghw, K_DAB, G_INT, EXACT, 0, 0) X(mrglw, K_DAB, G_INT, EXACT, 0, 0) \
    X(mrghh, K_DAB, G_INT, EXACT, 0, 0) X(mrglh, K_DAB, G_INT, EXACT, 0, 0) X(mrghb, K_DAB, G_INT, EXACT, 0, 0) \
    X(mrglb, K_DAB, G_INT, EXACT, 0, 0) X(pkswss, K_DAB, G_INT, EXACT, 0, 0) X(pkshus, K_DAB, G_INT, EXACT, 0, 0) \
    X(pkshss, K_DAB, G_INT, EXACT, 0, 0) X(pkuhum, K_DAB, G_INT, EXACT, 0, 0) X(pkuwum, K_DAB, G_INT, EXACT, 0, 0) \
    X(cmpeqfp, K_DABI, G_FLOAT, EXACT, 0, 1) X(cmpgefp, K_DABI, G_FLOAT, EXACT, 0, 1) X(cmpgtfp, K_DABI, G_FLOAT, EXACT, 0, 1) \
    X(cmpequw, K_DABI, G_INT, EXACT, 0, 1) X(cmpgtuw, K_DABI, G_INT, EXACT, 0, 1) X(cmpgtsw, K_DABI, G_INT, EXACT, 0, 1) \
    X(cmpequb, K_DABI, G_INT, EXACT, 0, 1) X(cmpgtub, K_DABI, G_INT, EXACT, 0, 1) X(cmpequh, K_DABI, G_INT, EXACT, 0, 1) \
    X(rlimi, K_DBII, G_INT, EXACT, 0, 31)

typedef void (*F_MEM)(PPC*, int, uint32_t);
typedef void (*F_2)(PPC*, int, int);
typedef void (*F_3)(PPC*, int, int, int);
typedef void (*F_4)(PPC*, int, int, int, int);
#define P_K_MEM(n) void vx_##n(PPC*, int, uint32_t); void old_vx_##n(PPC*, int, uint32_t);
#define P_K_DB(n) void vx_##n(PPC*, int, int); void old_vx_##n(PPC*, int, int);
#define P_K_DI(n) P_K_DB(n)
#define P_K_DAB(n) void vx_##n(PPC*, int, int, int); void old_vx_##n(PPC*, int, int, int);
#define P_K_DBI(n) P_K_DAB(n)
#define P_K_DABC(n) void vx_##n(PPC*, int, int, int, int); void old_vx_##n(PPC*, int, int, int, int);
#define P_K_DABI(n) P_K_DABC(n)
#define P_K_DBII(n) P_K_DABC(n)
#define X(n, kind, gen, policy, lo, hi) P_##kind(n)
FUNCTIONS(X)
#undef X
typedef void (*Any)(void);
typedef struct { const char* name; int kind, gen, policy, lo, hi; Any new_fn, old_fn; } Fn;
#define X(n, kind, gen, policy, lo, hi) {#n, kind, gen, policy, lo, hi, (Any)vx_##n, (Any)old_vx_##n},
static const Fn functions[] = {FUNCTIONS(X)};
#undef X
#define COUNT ((int)(sizeof functions / sizeof functions[0]))

typedef struct { int d, a, b, c, i, j; uint32_t ea; } Args;
static void call(const Fn* f, Any fn, PPC* s, const Args* x) {
    switch (f->kind) {
    case K_MEM: ((F_MEM)fn)(s, x->d, x->ea); break;
    case K_DB: ((F_2)fn)(s, x->d, x->b); break;
    case K_DI: ((F_2)fn)(s, x->d, x->i); break;
    case K_DAB: ((F_3)fn)(s, x->d, x->a, x->b); break;
    case K_DBI: ((F_3)fn)(s, x->d, x->b, x->i); break;
    case K_DABC: ((F_4)fn)(s, x->d, x->a, x->b, x->c); break;
    case K_DABI: ((F_4)fn)(s, x->d, x->a, x->b, x->i); break;
    case K_DBII: ((F_4)fn)(s, x->d, x->b, x->i, x->j); break;
    }
}

// ---- random and edge-case inputs
static uint64_t seed = 0x9E3779B97F4A7C15ull;
static uint64_t rnd(void) { seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17; return seed * 0x2545F4914F6CDD1Dull; }
static uint32_t pick(uint32_t n) { return (uint32_t)((rnd() >> 16) % n); }
static const uint32_t float_edges[] = {       // zeros, infinities, NaNs quiet and signaling, denormals, the ends
    0x00000000, 0x80000000, 0x7F800000, 0xFF800000, 0x7FC00000, 0xFFC00000, 0x7F800001, 0xFFA00000, 0x7FFFFFFF, 0xFFBFFFFF,
    0x00000001, 0x80000001, 0x007FFFFF, 0x807FFFFF, 0x00400000, 0x00800000, 0x80800000, 0x00800001, 0x00FFFFFF,
    0x7F7FFFFF, 0xFF7FFFFF, 0x7F000000, 0x3F800000, 0xBF800000, 0x3F000000, 0xBF000000, 0x3FC00000, 0x40200000,
    0xC0200000, 0x3EFFFFFF, 0x3F000001, 0xBEFFFFFF, 0x4F000000, 0xCF000000, 0x4EFFFFFF, 0xCF000001, 0xCEFFFFFF, 0x4F800000,
    0x4F7FFFFF, 0x5F000000, 0xDF000000, 0x4B000000, 0x4B000001, 0xCB000001, 0x4B800000, 0x4AFFFFFF, 0x33800000,
    0x1F800000, 0x9F800000, 0x20000000, 0x1FFFFFFF, 0x5F800000, 0x60000000, 0x3F7FFFFF, 0x3F800001, 0x40000000, 0x40400000,
    0x47000000, 0xC7000000, 0x46FFFE00, 0x47800000, 0x437F0000, 0x43800000, 0x42FE0000, 0xC3000000,
};
static const uint32_t int_edges[] = {         // INT_MIN, INT_MAX and their halfword and byte cousins
    0x00000000, 0x00000001, 0x00000002, 0xFFFFFFFF, 0xFFFFFFFE, 0x80000000, 0x7FFFFFFF, 0x80000001, 0x7FFFFFFE,
    0x00007FFF, 0x00008000, 0xFFFF8000, 0xFFFF7FFF, 0x0000FFFF, 0x00010000, 0x7FFF8000, 0x80007FFF, 0x7FFF7FFF, 0x80008000,
    0x00FF00FF, 0xFF00FF00, 0x007F0080, 0xFF80FF7F, 0x00800100, 0x7F7F7F7F, 0x80808080, 0x01010101, 0x1F1F1F1F,
    0x20202020, 0x07070707, 0x08080808, 0x0F0F0F0F, 0x10101010, 0x7F80FF00, 0x0000001F, 0x00000020, 0x01000000,
};
static void put32(uint8_t* p, uint32_t x) { p[0] = (uint8_t)(x >> 24); p[1] = (uint8_t)(x >> 16); p[2] = (uint8_t)(x >> 8); p[3] = (uint8_t)x; }
static uint32_t get32(const uint8_t* p) { return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3]; }
static uint32_t float_bits(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }
static float bits_float(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }
static uint32_t shaped_float(void) {          // any exponent (small ranges more often), a mantissa at an edge or random
    static const uint32_t mantissas[] = {0, 1, 0x7FFFFF, 0x400000, 0x7FFFFE, 0x000100};
    uint32_t e = pick(4) == 0 ? pick(256) : pick(2) ? 127 - 40 + pick(81) : pick(2) ? pick(45) : 255 - pick(45);
    uint32_t m = pick(2) ? mantissas[pick(6)] : (uint32_t)rnd() & 0x7FFFFF;
    return (pick(2) << 31) | (e << 23) | m;
}
static uint32_t float_word(void) {
    switch (pick(6)) {
    case 0: case 1: return float_edges[pick(sizeof float_edges / 4)];
    case 2: return float_bits((float)((int32_t)rnd() >> pick(24)) / (float)(1 << pick(16)));       // everyday values
    case 3: return float_bits((float)(int32_t)pick(65536) - 32768.0f);                               // sound samples
    case 4: return shaped_float();
    default: return (uint32_t)rnd();
    }
}
static void fill(PPCVector* v, int gen) {
    uint32_t mode = pick(12);
    if (mode == 0) { memset(v->b, 0, 16); return; }
    if (mode == 1) { memset(v->b, 0xFF, 16); return; }
    if (gen == G_FLOAT) {
        if (mode == 2) { uint32_t x = float_word(); for (int i = 0; i < 4; i++) put32(v->b + 4 * i, x); return; }
        for (int i = 0; i < 4; i++) put32(v->b + 4 * i, mode < 5 ? float_edges[pick(sizeof float_edges / 4)] : mode < 7 ? shaped_float() : float_word());
        return;
    }
    if (mode < 4) { for (int i = 0; i < 4; i++) put32(v->b + 4 * i, int_edges[pick(sizeof int_edges / 4)]); return; }
    if (mode == 4) { memset(v->b, (int)pick(256), 16); return; }                                      // one byte everywhere (shift counts)
    if (mode == 5) { for (int i = 0; i < 4; i++) put32(v->b + 4 * i, pick(2) ? int_edges[pick(sizeof int_edges / 4)] : (uint32_t)rnd()); return; }
    if (mode == 6) { for (int i = 0; i < 4; i++) put32(v->b + 4 * i, (uint32_t)((int32_t)rnd() >> pick(32))); return; }   // small and large magnitudes
    for (int i = 0; i < 16; i++) v->b[i] = (uint8_t)rnd();
}

// ---- the arena: 256 MB between two forbidden pages, twice (one for old, one for new)
#define ARENA 0x10000000u
#define PAGE 4096u
static uint8_t* arena_old;
static uint8_t* arena_new;
static const uint32_t windows[3] = {0x00000000u, 0x02345000u, ARENA - PAGE};     // the first page, one inside, the last
static uint8_t* make_arena(void) {
    uint8_t* p = mmap(NULL, ARENA + 2 * 65536, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (p == MAP_FAILED) { perror("mmap"); exit(2); }
    if (mprotect(p, 65536, PROT_NONE) || mprotect(p + 65536 + ARENA, 65536, PROT_NONE)) { perror("mprotect"); exit(2); }
    return p + 65536;
}

// ---- the independent references
static int is_nan(uint32_t x) { return (x & 0x7FFFFFFFu) > 0x7F800000u; }
static int is_denormal(uint32_t x) { return (x & 0x7F800000u) == 0 && (x & 0x007FFFFFu) != 0; }
// vmaxfp / vminfp as the AltiVec manual words them: a NaN operand gives a quiet NaN (a's before b's); the maximum
// of +0 and -0 is +0, the minimum -0
static uint32_t ref_maxmin(uint32_t x, uint32_t y, int min) {
    float fx = bits_float(x), fy = bits_float(y);
    if (isnan(fx)) return x | 0x00400000u;
    if (isnan(fy)) return y | 0x00400000u;
    if (fx == 0 && fy == 0) {
        int negative = min ? (signbit(fx) || signbit(fy)) : (signbit(fx) && signbit(fy));
        return negative ? 0x80000000u : 0;
    }
    if (min) return fx < fy ? x : y;
    return fx > fy ? x : y;
}
// vsl / vsr as the console does them: byte i with its neighbor as a 16-bit number, shifted by byte i's own count
static void ref_shift(const uint8_t* a, const uint8_t* b, uint8_t* r, int right) {
    for (int i = 0; i < 16; i++) {
        unsigned n = b[i] & 7;
        if (right) r[i] = (uint8_t)(((((i > 0 ? a[i - 1] : 0u) << 8) | a[i]) >> n) & 0xFF);
        else r[i] = (uint8_t)(((((unsigned)a[i] << 8) | (i < 15 ? a[i + 1] : 0u)) << n) >> 8);
    }
}
// and as the books define them (every count the same): the 128-bit number shifted
static void ref_shift128(const uint8_t* a, unsigned n, uint8_t* r, int right) {
    uint64_t high = 0, low = 0;
    for (int i = 0; i < 8; i++) { high = (high << 8) | a[i]; low = (low << 8) | a[8 + i]; }
    if (n && right) { low = (low >> n) | (high << (64 - n)); high >>= n; }
    else if (n) { high = (high << n) | (low >> (64 - n)); low <<= n; }
    for (int i = 0; i < 8; i++) { r[i] = (uint8_t)(high >> (56 - 8 * i)); r[8 + i] = (uint8_t)(low >> (56 - 8 * i)); }
}
// NEON's float arithmetic (ARMv7: always flush-to-zero and default NaN), one operation at a time on the host's
// IEEE scalars: a denormal operand is a zero of its sign; a result that is nonzero and below the smallest normal
// number BEFORE rounding becomes a zero of its sign. (A sum that small is exact; a product is exact in double.)
#define SOME_NAN 0x7FC00000u
static uint32_t squash(uint32_t x) { return is_denormal(x) ? x & 0x80000000u : x; }
static uint32_t model_mul(uint32_t x, uint32_t y) {
    x = squash(x); y = squash(y);
    if (is_nan(x) || is_nan(y)) return SOME_NAN;
    double exact = (double)bits_float(x) * (double)bits_float(y);
    if (exact != exact) return SOME_NAN;
    if (exact != 0 && fabs(exact) < 0x1p-126) return (x ^ y) & 0x80000000u;
    return float_bits((float)exact);
}
static uint32_t model_add(uint32_t x, uint32_t y) {
    x = squash(x); y = squash(y);
    if (is_nan(x) || is_nan(y)) return SOME_NAN;
    volatile float sum = bits_float(x) + bits_float(y);
    uint32_t r = float_bits(sum);
    if (is_nan(r)) return SOME_NAN;
    return is_denormal(r) ? r & 0x80000000u : r;
}
static uint32_t model_neg(uint32_t x) { return x ^ 0x80000000u; }
static int same_float(uint32_t x, uint32_t y) { return x == y || (is_nan(x) && is_nan(y)); }
static void model(const char* name, const PPC* s, const Args* x, uint32_t r[4]) {
    uint32_t a[4], b[4], c[4];
    for (int i = 0; i < 4; i++) { a[i] = get32(s->v[x->a].b + 4 * i); b[i] = get32(s->v[x->b].b + 4 * i); c[i] = get32(s->v[x->c].b + 4 * i); }
    if (!strcmp(name, "addfp")) for (int i = 0; i < 4; i++) r[i] = model_add(a[i], b[i]);
    else if (!strcmp(name, "subfp")) for (int i = 0; i < 4; i++) r[i] = model_add(a[i], model_neg(b[i]));
    else if (!strcmp(name, "mulfp")) for (int i = 0; i < 4; i++) r[i] = model_mul(a[i], b[i]);
    // called as (d, a, c, b): a * c + b, so the Args' "b" is the multiplier and its "c" the addend
    else if (!strcmp(name, "maddfp")) for (int i = 0; i < 4; i++) r[i] = model_add(model_mul(a[i], b[i]), c[i]);
    else if (!strcmp(name, "nmsubfp")) for (int i = 0; i < 4; i++) r[i] = model_neg(model_add(model_mul(a[i], b[i]), model_neg(c[i])));
    else {
        uint32_t sum = model_add(model_add(model_mul(a[0], b[0]), model_mul(a[1], b[1])), model_mul(a[2], b[2]));
        if (!strcmp(name, "msum4fp")) sum = model_add(sum, model_mul(a[3], b[3]));
        for (int i = 0; i < 4; i++) r[i] = sum;
    }
}

// ---- one function's run
static void show(const char* what, const PPCVector* v) {
    printf("    %-8s", what);
    for (int i = 0; i < 16; i++) printf("%02x%s", v->b[i], (i & 3) == 3 ? " " : "");
    printf("\n");
}
static PPC base, s_old, s_new, expect;
static long total_cases, total_failures;
static int run(const Fn* f, long cases) {
    long done = 0, failures = 0, differ = 0, differ_nan = 0, old_agrees_checked = 0;
    int immediates = f->kind == K_DABI || f->kind == K_DBI || f->kind == K_DI || f->kind == K_DBII ? f->hi - f->lo + 1 : 1;
    int seconds = f->kind == K_DBII ? 4 : 1;                      // vrlimi128's rotation
    int alignments = f->kind == K_MEM ? 16 : 1;
    long each = cases / (immediates * seconds * alignments);
    if (each < 64) each = 64;
    for (int imm = 0; imm < immediates; imm++) for (int second = 0; second < seconds; second++) for (int align = 0; align < alignments; align++) for (long n = 0; n < each; n++) {
        Args x;
        uint32_t window = windows[pick(3)];
        x.d = (int)pick(128); x.a = (int)pick(128); x.b = (int)pick(128); x.c = (int)pick(128);
        switch (pick(10)) {                   // the same register in several places
        case 0: x.a = x.d; break;
        case 1: x.b = x.d; break;
        case 2: x.c = x.d; break;
        case 3: x.b = x.a; break;
        case 4: x.a = x.b = x.c = x.d; break;
        case 5: x.c = x.b; break;
        default: break;
        }
        x.i = f->lo + imm; x.j = second;
        fill(&base.v[x.d], f->gen); fill(&base.v[x.a], f->gen); fill(&base.v[x.b], f->gen); fill(&base.v[x.c], f->gen);
        base.cr[6] = (uint8_t)pick(16);
        if (f->kind == K_MEM) {
            // every alignment; the first and last blocks of the page (of the arena, in two of the windows) often
            uint32_t block = pick(3) == 0 ? pick(3) : pick(3) == 0 ? PAGE / 16 - 1 - pick(3) : pick(PAGE / 16);
            static const uint32_t tops[4] = {0x80000000u, 0x00000000u, 0x90000000u, 0xF0000000u};      // the mask drops these
            x.ea = tops[pick(4)] | (window + block * 16 + (uint32_t)align);
            if (pick(4) == 0) {               // fresh memory in both arenas now and then
                for (uint32_t i = 0; i < PAGE; i++) arena_old[window + i] = (uint8_t)rnd();
                memcpy(arena_new + window, arena_old + window, PAGE);
            }
        }
        memcpy(&s_old, &base, sizeof base); memcpy(&s_new, &base, sizeof base);
        ppc_mem = arena_old; call(f, f->old_fn, &s_old, &x);
        ppc_mem = arena_new; call(f, f->new_fn, &s_new, &x);
        ppc_mem = NULL;
        int ok = 1, same_as_old = !memcmp(&s_old, &s_new, sizeof base);
        if (f->kind == K_MEM && memcmp(arena_old + window, arena_new + window, PAGE)) ok = same_as_old = 0;
        if (f->policy == EXACT) ok = ok && same_as_old;
        else if (f->policy == FLOAT) {
            uint32_t r[4];
            int nan_bits_only = 1;
            for (int i = 0; i < 4; i++) {
                r[i] = get32(s_old.v[x.d].b + 4 * i);
                if (!same_float(r[i], get32(s_new.v[x.d].b + 4 * i))) nan_bits_only = 0;
            }
            if (NEON_BUILD) model(f->name, &base, &x, r);
            memcpy(&expect, &base, sizeof base);
            memcpy(&expect.v[x.d], &s_new.v[x.d], 16);            // everything but the destination must be untouched
            ok = !memcmp(&expect, &s_new, sizeof base);
            for (int i = 0; i < 4; i++) if (!same_float(r[i], get32(s_new.v[x.d].b + 4 * i))) ok = 0;
            if (!same_as_old) { if (nan_bits_only) differ_nan++; else differ++; }
        } else {
            memcpy(&expect, &base, sizeof base);
            int old_was_right = 1;            // inputs where the first version is defined and right
            if (!strcmp(f->name, "sl") || !strcmp(f->name, "sr")) {
                int right = f->name[1] == 'r', uniform = 1;
                uint8_t r[16], whole[16];
                ref_shift(base.v[x.a].b, base.v[x.b].b, r, right);
                for (int i = 0; i < 15; i++) if ((base.v[x.b].b[i] ^ base.v[x.b].b[15]) & 7) uniform = 0;
                if (uniform) {                // the books' case: all three must agree
                    ref_shift128(base.v[x.a].b, base.v[x.b].b[15] & 7u, whole, right);
                    if (memcmp(whole, r, 16)) ok = 0;
                }
                old_was_right = uniform;
                memcpy(expect.v[x.d].b, r, 16);
            } else {
                int min = !strcmp(f->name, "minfp");
                for (int i = 0; i < 4; i++) {
                    uint32_t p = get32(base.v[x.a].b + 4 * i), q = get32(base.v[x.b].b + 4 * i);
                    put32(expect.v[x.d].b + 4 * i, ref_maxmin(p, q, min));
                    if (is_nan(p) || is_nan(q) || (((p | q) & 0x7FFFFFFFu) == 0 && p != q)) old_was_right = 0;
                }
            }
            ok = ok && !memcmp(&expect, &s_new, sizeof base);
            if (!same_as_old) differ++;
            if (old_was_right) { old_agrees_checked++; if (!same_as_old) ok = 0; }
        }
        done++;
        if (!ok && failures++ < 3) {
            printf("  FAILED %s d=%d a=%d b=%d c=%d i=%d j=%d ea=%08x\n", f->name, x.d, x.a, x.b, x.c, x.i, x.j, f->kind == K_MEM ? x.ea : 0);
            show("a", &base.v[x.a]); show("b", &base.v[x.b]); show("c", &base.v[x.c]); show("d before", &base.v[x.d]);
            show("old", &s_old.v[x.d]); show("new", &s_new.v[x.d]);
            if (f->policy == REF) show("expected", &expect.v[x.d]);
            printf("    cr6 before %d, old %d, new %d\n", base.cr[6], s_old.cr[6], s_new.cr[6]);
        }
    }
    printf("%-9s %8ld cases  %s", f->name, done, failures ? "FAILED" : "passed");
    if (f->policy == FLOAT) printf("  (%s; from old %ld differ in NaN bits only, %ld in value)", NEON_BUILD ? "against the NEON model" : "against old", differ_nan, differ);
    if (f->policy == REF) printf("  (against the reference; old differs in %ld, agrees in all %ld where it was defined and right)", differ, old_agrees_checked);
    if (failures) printf("  %ld failures", failures);
    printf("\n");
    total_cases += done; total_failures += failures;
    return failures == 0;
}

// ---- timing, old and new: the same calls over a few registers of everyday floats
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec * 1e-9; }
static double time_one(const Fn* f, Any fn, long calls) {
    static PPC s;
    seed = 12345;
    for (int r = 0; r < 128; r++) for (int i = 0; i < 4; i++) {
        uint32_t x = f->gen == G_FLOAT ? float_bits((float)(int32_t)pick(65536) - 32768.0f) : (uint32_t)((int32_t)rnd() >> 8);
        put32(s.v[r].b + 4 * i, x);
    }
    memset(s.v[20].b, 3, 16);                 // a shift count for vsr
    ppc_mem = arena_new;
    Args x;
    double t0 = now();
    for (long n = 0; n < calls; n++) {
        x.d = (int)(n & 7); x.a = (int)(8 + ((n >> 3) & 7)); x.b = f->policy == REF ? 20 : (int)(40 + (n & 3)); x.c = (int)(60 + (n & 1));
        x.i = f->kind == K_DABI ? (int)(4 + (n & 8)) : 7; x.j = (int)(n & 3);
        x.ea = 0x82345000u + (uint32_t)((n & 63) * 16) + (f->name[2] == 'l' ? (uint32_t)(n >> 6) & 12 : 0);    // lvlx: aligned and not
        call(f, fn, &s, &x);
    }
    return (now() - t0) / (double)calls * 1e9;
}
static void __attribute__((noinline)) do_nothing(PPC* s, int d, int a, int b) { (void)s; (void)d; (void)a; (void)b; }
static void bench(long calls) {
    static const char* hot[] = {"sldoi", "or", "cfsx", "sr", "maddfp", "mulfp", "upkhsh", "addfp", "subfp", "cfux", "lvlx", "msum3fp",
                                "spltw", "lvx", "stvx", "adduwm", "rlimi", "perm", "ctsxs", "upklsh", "stvewx", "addubm"};
    // the best of 200 short rounds each (other programs run on this PC too); "nothing" is the loop and the call alone
    static const Fn nothing = {"nothing", K_DAB, G_INT, EXACT, 0, 0, (Any)do_nothing, (Any)do_nothing};
    double empty = 1e9;
    for (int round = 0; round < 200; round++) { double t = time_one(&nothing, nothing.new_fn, calls / 200); if (t < empty) empty = t; }
    printf("%-9s %10s %10s %8s   (nanoseconds a call; the loop and call alone, %.2f, taken off)\n", "function", "old", "new", "old/new", empty);
    for (unsigned h = 0; h < sizeof hot / sizeof hot[0]; h++) for (int i = 0; i < COUNT; i++) if (!strcmp(functions[i].name, hot[h])) {
        const Fn* f = &functions[i];
        double before = 1e9, after = 1e9;
        for (int round = 0; round < 200; round++) {
            double t = time_one(f, f->old_fn, calls / 200); if (t < before) before = t;
            t = time_one(f, f->new_fn, calls / 200); if (t < after) after = t;
        }
        before -= empty; after -= empty;
        if (after < 0.05) after = 0.05;
        printf("%-9s %10.2f %10.2f %7.1fx\n", f->name, before, after, before / after);
    }
}

int main(int argc, char** argv) {
    arena_old = make_arena(); arena_new = make_arena();
    if (argc > 1 && !strcmp(argv[1], "bench")) { bench((argc > 2 ? atol(argv[2]) : 20) * 1000000L); return 0; }
    long cases = argc > 1 ? atol(argv[1]) : 20000;
    for (uint32_t w = 0; w < 3; w++) {
        for (uint32_t i = 0; i < PAGE; i++) arena_old[windows[w] + i] = (uint8_t)rnd();
        memcpy(arena_new + windows[w], arena_old + windows[w], PAGE);
    }
    for (size_t i = 0; i < sizeof base; i++) ((uint8_t*)&base)[i] = (uint8_t)rnd();
    printf("vmx_test: %s build, %d functions, about %ld cases each\n", NEON_BUILD ? "NEON" : "portable C", COUNT, cases);
    int passed = 0;
    for (int i = 0; i < COUNT; i++) passed += run(&functions[i], cases);
    printf("vmx_test: %d of %d functions passed, %ld cases, %ld failures\n", passed, COUNT, total_cases, total_failures);
    return passed == COUNT ? 0 : 1;
}
