// ppc_vmx.c: the PowerPC vector instructions (VMX and the Xbox 360's VMX128) of the translated program, one C
// function each. The program's sound mixer is vector code and runs every 5.33 ms, so these are written for speed:
// on the MiSTer's ARM each one is a few NEON instructions (a register is loaded whole, vrev32q_u8 or vrev16q_u8
// turns it into host-order lanes where the arithmetic needs that), elsewhere plain C on whole words.
// A vector register holds its 16 bytes in the guest's order: b[0] is the most significant byte of element 0.
//
// Two builds of every function: NEON (ARMv7, -mfpu=neon) and portable C (the PC; also the ARM with -DVX_PORTABLE).
// They give the same bits except in the NEON float arithmetic (vaddfp, vsubfp, vmulfp, vmaddfp, vnmsubfp, the dot
// products): ARMv7 NEON always works with flush-to-zero and a default NaN, so a denormal operand counts as zero, a
// denormal result becomes zero, and a NaN result is 0x7FC00000 whatever the operands' NaNs were. The console runs
// its vector unit the same way (non-Java mode), the PC build keeps IEEE denormals. rt/tests/vmx_test.c checks all
// of this against the first, byte-by-byte version of this file (rt/tests/ppc_vmx_old.c).
// MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
#include "ppc.h"
#include <stdio.h>

#if defined(__ARM_NEON) && !defined(VX_PORTABLE)
#include <arm_neon.h>
#define VX_NEON 1
#else
#define VX_NEON 0
#endif

typedef PPCVector V;
#define VR(n) (&s->v[n])
#define B(n) (s->v[n].b)

// 16, 32 and 64 bits of a register as they lie, at any address (the compilers' way of saying "this may alias
// anything and need not be aligned"; a memcpy of 2 or 4 bytes says the same, but the PC's -O1 build with its
// checked C library turns some of those into calls)
typedef uint16_t __attribute__((may_alias, aligned(1))) raw16;
typedef uint32_t __attribute__((may_alias, aligned(1))) raw32;
typedef uint64_t __attribute__((may_alias, aligned(1))) raw64;
#define R16(p) (*(raw16*)(p))
#define R32(p) (*(raw32*)(p))
#define R64(p) (*(raw64*)(p))
// the guest's big-endian elements, one at a time (the portable build, and the rare instructions of both builds).
// The portable build moves registers a word at a time wherever it can: a processor forwards a store to a later
// load of the same or a smaller size, but a wide load right after narrower stores to the same bytes has to wait
// for them, and one instruction's result is the next one's source.
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#define BE64(x) ((uint64_t)(x))
#define BE32(x) ((uint32_t)(x))
#define BE16(x) ((uint16_t)(x))
#else
#define BE64(x) __builtin_bswap64((uint64_t)(x))
#define BE32(x) __builtin_bswap32((uint32_t)(x))
#define BE16(x) __builtin_bswap16((uint16_t)(x))
#endif
static inline uint32_t gw(const V* v, int i) { return BE32(R32(v->b + i * 4)); }
static inline void sw(V* v, int i, uint32_t x) { R32(v->b + i * 4) = BE32(x); }
static inline float gf(const V* v, int i) { uint32_t x = gw(v, i); float f; memcpy(&f, &x, 4); return f; }
static inline void sf(V* v, int i, float f) { uint32_t x; memcpy(&x, &f, 4); sw(v, i, x); }
static inline uint16_t gh(const V* v, int i) { return BE16(R16(v->b + i * 2)); }
static inline void sh(V* v, int i, uint16_t x) { R16(v->b + i * 2) = BE16(x); }

// Byte numbers for the instructions that move bytes by a count known only when they run (vsldoi, lvlx, lvsl,
// vslo...): the 16 bytes at vx_index + 16 + n are n, n + 1, ... n + 15, and those at vx_index + 16 - n are
// -n ... 15 - n with 0xFF for the negative ones. A table lookup gives zero for a number outside its table.
static const uint8_t vx_index[64] = {
    255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
    16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31,
    255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
};
// 2^-n and 2^n, for the conversions between integers and floats with n fraction bits
static const float vx_scale_down[32] = {
    0x1p-0f, 0x1p-1f, 0x1p-2f, 0x1p-3f, 0x1p-4f, 0x1p-5f, 0x1p-6f, 0x1p-7f, 0x1p-8f, 0x1p-9f, 0x1p-10f,
    0x1p-11f, 0x1p-12f, 0x1p-13f, 0x1p-14f, 0x1p-15f, 0x1p-16f, 0x1p-17f, 0x1p-18f, 0x1p-19f, 0x1p-20f, 0x1p-21f,
    0x1p-22f, 0x1p-23f, 0x1p-24f, 0x1p-25f, 0x1p-26f, 0x1p-27f, 0x1p-28f, 0x1p-29f, 0x1p-30f, 0x1p-31f,
};
#if VX_NEON
static const float vx_scale_up[32] = {
    0x1p0f, 0x1p1f, 0x1p2f, 0x1p3f, 0x1p4f, 0x1p5f, 0x1p6f, 0x1p7f, 0x1p8f, 0x1p9f, 0x1p10f,
    0x1p11f, 0x1p12f, 0x1p13f, 0x1p14f, 0x1p15f, 0x1p16f, 0x1p17f, 0x1p18f, 0x1p19f, 0x1p20f, 0x1p21f,
    0x1p22f, 0x1p23f, 0x1p24f, 0x1p25f, 0x1p26f, 0x1p27f, 0x1p28f, 0x1p29f, 0x1p30f, 0x1p31f,
};

// a register as it lies (bytes), or as host-order lanes of words, halfwords, floats
static inline uint8x16_t LDB(const PPC* s, int n) { return vld1q_u8(s->v[n].b); }
static inline void STB(PPC* s, int n, uint8x16_t x) { vst1q_u8(s->v[n].b, x); }
static inline uint32x4_t LDW(const PPC* s, int n) { return vreinterpretq_u32_u8(vrev32q_u8(LDB(s, n))); }
static inline void STW(PPC* s, int n, uint32x4_t x) { STB(s, n, vrev32q_u8(vreinterpretq_u8_u32(x))); }
static inline uint16x8_t LDH(const PPC* s, int n) { return vreinterpretq_u16_u8(vrev16q_u8(LDB(s, n))); }
static inline void STH(PPC* s, int n, uint16x8_t x) { STB(s, n, vrev16q_u8(vreinterpretq_u8_u16(x))); }
static inline float32x4_t LDF(const PPC* s, int n) { return vreinterpretq_f32_u32(LDW(s, n)); }
static inline void STF(PPC* s, int n, float32x4_t x) { STW(s, n, vreinterpretq_u32_f32(x)); }
#define S32(x) vreinterpretq_s32_u32(x)
#define U32(x) vreinterpretq_u32_s32(x)
#define S16(x) vreinterpretq_s16_u16(x)
#define U16(x) vreinterpretq_u16_s16(x)
#define S8(x) vreinterpretq_s8_u8(x)
#define U8(x) vreinterpretq_u8_s8(x)
// byte k[i] of one register, or of two in a row (a is 0..15, b 16..31); zero where k[i] is outside
static inline uint8x16_t tbl1(uint8x16_t t, uint8x16_t k) {
    uint8x8x2_t tt = {{vget_low_u8(t), vget_high_u8(t)}};
    return vcombine_u8(vtbl2_u8(tt, vget_low_u8(k)), vtbl2_u8(tt, vget_high_u8(k)));
}
static inline uint8x16_t tbl2(uint8x16_t a, uint8x16_t b, uint8x16_t k) {
    uint8x8x4_t tt = {{vget_low_u8(a), vget_high_u8(a), vget_low_u8(b), vget_high_u8(b)}};
    return vcombine_u8(vtbl4_u8(tt, vget_low_u8(k)), vtbl4_u8(tt, vget_high_u8(k)));
}
#endif

// ---- loads and stores
void vx_lvx(PPC* s, int d, uint32_t ea) { memcpy(B(d), HOSTP(ea & ~15u), 16); }
void vx_stvx(PPC* s, int d, uint32_t ea) { memcpy(HOSTP(ea & ~15u), B(d), 16); }
// lvlx: the bytes from ea to the end of its 16-byte block, at the left; lvrx: the block's bytes before ea, at the
// right (none when ea is aligned). Both read the whole aligned block, which never leaves the arena, and shift it.
void vx_lvlx(PPC* s, int d, uint32_t ea) {
    unsigned n = ea & 15;
    const uint8_t* p = HOSTP(ea & ~15u);
    if (!n) { memcpy(B(d), p, 16); return; }
#if VX_NEON
    STB(s, d, tbl1(vld1q_u8(p), vld1q_u8(vx_index + 16 + n)));
#else
    uint8_t t[32];
    memcpy(t, p, 16); memset(t + 16, 0, 16);
    memcpy(B(d), t + n, 16);
#endif
}
void vx_lvrx(PPC* s, int d, uint32_t ea) {
    unsigned n = ea & 15;
    const uint8_t* p = HOSTP(ea & ~15u);
#if VX_NEON
    STB(s, d, tbl1(vld1q_u8(p), vld1q_u8(vx_index + n)));
#else
    uint8_t t[32];
    memset(t, 0, 16); memcpy(t + 16, p, 16);
    memcpy(B(d), t + n, 16);
#endif
}
// the stores write only their own bytes (another thread may own the neighbors)
void vx_stvlx(PPC* s, int d, uint32_t ea) { memcpy(HOSTP(ea), B(d), 16 - (ea & 15)); }
void vx_stvrx(PPC* s, int d, uint32_t ea) { unsigned n = ea & 15; if (n) memcpy(HOSTP(ea - n), B(d) + 16 - n, n); }
void vx_stvewx(PPC* s, int d, uint32_t ea) { ea &= ~3u; R32(HOSTP(ea)) = R32(B(d) + (ea & 12)); }
void vx_stvehx(PPC* s, int d, uint32_t ea) { ea &= ~1u; R16(HOSTP(ea)) = R16(B(d) + (ea & 14)); }
void vx_stvebx(PPC* s, int d, uint32_t ea) { *HOSTP(ea) = B(d)[ea & 15]; }
void vx_lvsl(PPC* s, int d, uint32_t ea) { memcpy(B(d), vx_index + 16 + (ea & 15), 16); }
void vx_lvsr(PPC* s, int d, uint32_t ea) { memcpy(B(d), vx_index + 32 - (ea & 15), 16); }

// ---- bits (vor with both sources the same is the compilers' register move, the most used of all).
// In the portable loops here and below an element's result depends on the same element of the sources only, so
// they may write the destination as they go even when it is one of the sources.
#if VX_NEON
#define BITS2(name, scalar, neon) void vx_##name(PPC* s, int d, int a, int b) { uint8x16_t x = LDB(s, a), y = LDB(s, b); STB(s, d, (neon)); }
#else
#define BITS2(name, scalar, neon) void vx_##name(PPC* s, int d, int a, int b) { for (int i = 0; i < 16; i += 4) { uint32_t x = R32(B(a) + i), y = R32(B(b) + i); R32(B(d) + i) = (scalar); } }
#endif
BITS2(and, x & y, vandq_u8(x, y))
BITS2(andc, x & ~y, vbicq_u8(x, y))
BITS2(or, x | y, vorrq_u8(x, y))
BITS2(xor, x ^ y, veorq_u8(x, y))
BITS2(nor, ~(x | y), vmvnq_u8(vorrq_u8(x, y)))
void vx_sel(PPC* s, int d, int a, int b, int c) {       // b where c has ones, a elsewhere
#if VX_NEON
    STB(s, d, vbslq_u8(LDB(s, c), LDB(s, b), LDB(s, a)));
#else
    for (int i = 0; i < 16; i += 4) { uint32_t x = R32(B(a) + i), y = R32(B(b) + i), m = R32(B(c) + i); R32(B(d) + i) = (x & ~m) | (y & m); }
#endif
}
void vx_perm(PPC* s, int d, int a, int b, int c) {
#if VX_NEON
    STB(s, d, tbl2(LDB(s, a), LDB(s, b), vandq_u8(LDB(s, c), vdupq_n_u8(31))));
#else
    uint8_t t[32];
    V r;
    memcpy(t, B(a), 16); memcpy(t + 16, B(b), 16);
    for (int i = 0; i < 16; i++) r.b[i] = t[B(c)[i] & 31];
    *VR(d) = r;
#endif
}
void vx_sldoi(PPC* s, int d, int a, int b, int shift) {     // bytes shift .. shift + 15 of a then b
#if VX_NEON
    STB(s, d, tbl2(LDB(s, a), LDB(s, b), vld1q_u8(vx_index + 16 + (shift & 15))));
#else
    uint8_t t[32];
    memcpy(t, B(a), 16); memcpy(t + 16, B(b), 16);
    memcpy(B(d), t + (shift & 15), 16);
#endif
}
void vx_slo(PPC* s, int d, int a, int b) {       // left by whole bytes
    int n = (B(b)[15] >> 3) & 15;
#if VX_NEON
    STB(s, d, tbl1(LDB(s, a), vld1q_u8(vx_index + 16 + n)));
#else
    uint8_t t[32];
    memcpy(t, B(a), 16); memset(t + 16, 0, 16);
    memcpy(B(d), t + n, 16);
#endif
}
void vx_sro(PPC* s, int d, int a, int b) {
    int n = (B(b)[15] >> 3) & 15;
#if VX_NEON
    STB(s, d, tbl1(LDB(s, a), vld1q_u8(vx_index + 16 - n)));
#else
    uint8_t t[32];
    memset(t, 0, 16); memcpy(t + 16, B(a), 16);
    memcpy(B(d), t + 16 - n, 16);
#endif
}
// vsl, vsr: the whole register by 0..7 bits. The books want the same count in every byte of b and leave the
// rest undefined; the console shifts each byte by its own byte's count and takes the bits that come in from the
// neighbor byte (Xenia Canary's vsl/vsr, measured on the console), which is the 128-bit shift when the counts
// agree. A count of 0 moves the neighbor by 8: nothing comes in.
#if !VX_NEON
// the portable build takes the usual case, every byte the same count, as two 64-bit halves: the count, or -1
static inline int same_count(const uint8_t* b) {
    uint64_t n = b[15] & 7u, every = n * 0x0101010101010101ull, bits = 0x0707070707070707ull;
    return (R64(b) & bits) == every && (R64(b + 8) & bits) == every ? (int)n : -1;
}
static inline void shift128(PPC* s, int d, int a, int n, int right) {
    uint64_t high = BE64(R64(B(a))), low = BE64(R64(B(a) + 8));
    if (n && right) { low = (low >> n) | (high << (64 - n)); high >>= n; }
    else if (n) { high = (high << n) | (low >> (64 - n)); low <<= n; }
    R64(B(d)) = BE64(high); R64(B(d) + 8) = BE64(low);
}
#endif
void vx_sl(PPC* s, int d, int a, int b) {
#if VX_NEON
    uint8x16_t x = LDB(s, a);
    int8x16_t n = S8(vandq_u8(LDB(s, b), vdupq_n_u8(7)));
    uint8x16_t next = vextq_u8(x, vdupq_n_u8(0), 1);                    // next[i] = x[i + 1]
    STB(s, d, vorrq_u8(vshlq_u8(x, n), vshlq_u8(next, vsubq_s8(n, vdupq_n_s8(8)))));
#else
    V r;
    int same = same_count(B(b));
    if (same >= 0) { shift128(s, d, a, same, 0); return; }
    for (int i = 0; i < 16; i++) { int n = B(b)[i] & 7; r.b[i] = (uint8_t)((B(a)[i] << n) | (i < 15 ? B(a)[i + 1] >> (8 - n) : 0)); }
    *VR(d) = r;
#endif
}
void vx_sr(PPC* s, int d, int a, int b) {
#if VX_NEON
    uint8x16_t x = LDB(s, a);
    int8x16_t n = S8(vandq_u8(LDB(s, b), vdupq_n_u8(7)));
    uint8x16_t previous = vextq_u8(vdupq_n_u8(0), x, 15);              // previous[i] = x[i - 1]
    STB(s, d, vorrq_u8(vshlq_u8(x, vnegq_s8(n)), vshlq_u8(previous, vsubq_s8(vdupq_n_s8(8), n))));
#else
    V r;
    int same = same_count(B(b));
    if (same >= 0) { shift128(s, d, a, same, 1); return; }
    for (int i = 0; i < 16; i++) { int n = B(b)[i] & 7; r.b[i] = (uint8_t)((B(a)[i] >> n) | (i > 0 ? (B(a)[i - 1] << (8 - n)) & 0xFF : 0)); }
    *VR(d) = r;
#endif
}

// ---- splats: an element is copied as it lies, no byte order involved
static inline void splat4(PPC* s, int d, uint32_t raw) { for (int i = 0; i < 16; i += 4) R32(B(d) + i) = raw; }
static inline void splat2(PPC* s, int d, uint16_t raw) { for (int i = 0; i < 16; i += 2) R16(B(d) + i) = raw; }
void vx_spltw(PPC* s, int d, int b, int n) { splat4(s, d, R32(B(b) + (n & 3) * 4)); }
void vx_splth(PPC* s, int d, int b, int n) { splat2(s, d, R16(B(b) + (n & 7) * 2)); }
void vx_spltb(PPC* s, int d, int b, int n) { uint8_t x = B(b)[n & 15]; memset(B(d), x, 16); }
void vx_spltisw(PPC* s, int d, int imm) { splat4(s, d, BE32(imm)); }
void vx_spltish(PPC* s, int d, int imm) { splat2(s, d, BE16(imm)); }
void vx_spltisb(PPC* s, int d, int imm) { memset(B(d), (uint8_t)imm, 16); }

// ---- floats. The multiply-adds round the product and then the sum, as the first version did (the console
// rounds once; neither host has a fused multiply-add: the difference is the last bit, now and then).
#if VX_NEON
#define FLOAT2(name, scalar, neon) void vx_##name(PPC* s, int d, int a, int b) { float32x4_t x = LDF(s, a), y = LDF(s, b); STF(s, d, (neon)); }
#define FLOAT3(name, scalar, neon) void vx_##name(PPC* s, int d, int a, int c, int b) { float32x4_t x = LDF(s, a), y = LDF(s, c), z = LDF(s, b); STF(s, d, (neon)); }
#else
#define FLOAT2(name, scalar, neon) void vx_##name(PPC* s, int d, int a, int b) { for (int i = 0; i < 4; i++) { float x = gf(VR(a), i), y = gf(VR(b), i); sf(VR(d), i, (scalar)); } }
#define FLOAT3(name, scalar, neon) void vx_##name(PPC* s, int d, int a, int c, int b) { for (int i = 0; i < 4; i++) { float x = gf(VR(a), i), y = gf(VR(c), i), z = gf(VR(b), i); sf(VR(d), i, (scalar)); } }
#endif
FLOAT2(addfp, x + y, vaddq_f32(x, y))
FLOAT2(subfp, x - y, vsubq_f32(x, y))
FLOAT2(mulfp, x * y, vmulq_f32(x, y))
FLOAT3(maddfp, x * y + z, vaddq_f32(vmulq_f32(x, y), z))               // a * c + b
FLOAT3(nmsubfp, -(x * y - z), vnegq_f32(vsubq_f32(vmulq_f32(x, y), z)))  // -(a * c - b)
// vmaxfp, vminfp: a NaN in either gives that NaN (a's first), made quiet; +0 is greater than -0. On bits, the
// same on every host.
static inline uint32_t max_bits(uint32_t x, uint32_t y, int want_min) {
    float fx, fy;
    if ((x & 0x7FFFFFFFu) > 0x7F800000u) return x | 0x00400000u;
    if ((y & 0x7FFFFFFFu) > 0x7F800000u) return y | 0x00400000u;
    memcpy(&fx, &x, 4); memcpy(&fy, &y, 4);
    if (fx == fy) return ((x >> 31) != 0) == (want_min != 0) ? x : y;   // equal or the two zeros: by the sign
    return (fx > fy) != (want_min != 0) ? x : y;
}
void vx_maxfp(PPC* s, int d, int a, int b) { for (int i = 0; i < 4; i++) sw(VR(d), i, max_bits(gw(VR(a), i), gw(VR(b), i), 0)); }
void vx_minfp(PPC* s, int d, int a, int b) { for (int i = 0; i < 4; i++) sw(VR(d), i, max_bits(gw(VR(a), i), gw(VR(b), i), 1)); }
// the rare ones, element by element on every host (the estimates are computed exactly)
#define FLOAT1(name, expr) void vx_##name(PPC* s, int d, int b) { for (int i = 0; i < 4; i++) { float y = gf(VR(b), i); sf(VR(d), i, (expr)); } }
FLOAT1(refp, 1.0f / y)
FLOAT1(rsqrtefp, 1.0f / sqrtf(y))
FLOAT1(rfin, nearbyintf(y))
FLOAT1(rfiz, truncf(y))
FLOAT1(rfip, ceilf(y))
FLOAT1(rfim, floorf(y))
// the dot products of the first three or all four elements, into every element: the products added left to right
void vx_msum3fp(PPC* s, int d, int a, int b) {
#if VX_NEON
    float32x4_t p = vmulq_f32(LDF(s, a), LDF(s, b));
    float32x2_t low = vget_low_f32(p), high = vget_high_f32(p);
    float32x2_t t = vadd_f32(vpadd_f32(low, low), high);               // lane 0: (p0 + p1) + p2
    STF(s, d, vdupq_lane_f32(t, 0));
#else
    float x = gf(VR(a), 0) * gf(VR(b), 0) + gf(VR(a), 1) * gf(VR(b), 1) + gf(VR(a), 2) * gf(VR(b), 2);
    uint32_t u;
    memcpy(&u, &x, 4);
    splat4(s, d, BE32(u));
#endif
}
void vx_msum4fp(PPC* s, int d, int a, int b) {
#if VX_NEON
    float32x4_t p = vmulq_f32(LDF(s, a), LDF(s, b));
    float32x2_t low = vget_low_f32(p), high = vget_high_f32(p);
    float32x2_t t = vadd_f32(vpadd_f32(low, low), high);
    t = vadd_f32(t, vrev64_f32(high));                                  // lane 0: ((p0 + p1) + p2) + p3
    STF(s, d, vdupq_lane_f32(t, 0));
#else
    float x = gf(VR(a), 0) * gf(VR(b), 0) + gf(VR(a), 1) * gf(VR(b), 1) + gf(VR(a), 2) * gf(VR(b), 2) + gf(VR(a), 3) * gf(VR(b), 3);
    uint32_t u;
    memcpy(&u, &x, 4);
    splat4(s, d, BE32(u));
#endif
}
// integer <-> float with n fraction bits: dividing by 2^n is multiplying by 2^-n, exactly. To an integer: toward
// zero, saturating, NaN gives 0 (NEON's conversion does precisely that).
void vx_cfsx(PPC* s, int d, int b, int n) {
#if VX_NEON
    STF(s, d, vmulq_f32(vcvtq_f32_s32(S32(LDW(s, b))), vld1q_dup_f32(&vx_scale_down[n & 31])));
#else
    float k = vx_scale_down[n & 31];
    for (int i = 0; i < 4; i++) sf(VR(d), i, (float)(int32_t)gw(VR(b), i) * k);
#endif
}
void vx_cfux(PPC* s, int d, int b, int n) {
#if VX_NEON
    STF(s, d, vmulq_f32(vcvtq_f32_u32(LDW(s, b)), vld1q_dup_f32(&vx_scale_down[n & 31])));
#else
    float k = vx_scale_down[n & 31];
    for (int i = 0; i < 4; i++) sf(VR(d), i, (float)gw(VR(b), i) * k);
#endif
}
void vx_ctsxs(PPC* s, int d, int b, int n) {
#if VX_NEON
    STW(s, d, U32(vcvtq_s32_f32(vmulq_f32(LDF(s, b), vld1q_dup_f32(&vx_scale_up[n & 31])))));
#else
    for (int i = 0; i < 4; i++) {
        double x = (double)gf(VR(b), i) * (double)(1u << (n & 31));
        sw(VR(d), i, (uint32_t)(x != x ? 0 : x >= 2147483647.0 ? INT32_MAX : x <= -2147483648.0 ? INT32_MIN : (int32_t)x));
    }
#endif
}
void vx_ctuxs(PPC* s, int d, int b, int n) {
#if VX_NEON
    STW(s, d, vcvtq_u32_f32(vmulq_f32(LDF(s, b), vld1q_dup_f32(&vx_scale_up[n & 31]))));
#else
    for (int i = 0; i < 4; i++) {
        double x = (double)gf(VR(b), i) * (double)(1u << (n & 31));
        sw(VR(d), i, x != x || x <= 0 ? 0 : x >= 4294967295.0 ? UINT32_MAX : (uint32_t)x);
    }
#endif
}

// ---- integers
#if VX_NEON
#define WORD2(name, scalar, neon) void vx_##name(PPC* s, int d, int a, int b) { uint32x4_t x = LDW(s, a), y = LDW(s, b); STW(s, d, (neon)); }
#define HALF2(name, scalar, neon) void vx_##name(PPC* s, int d, int a, int b) { uint16x8_t x = LDH(s, a), y = LDH(s, b); STH(s, d, (neon)); }
#define BYTE2(name, scalar, neon) void vx_##name(PPC* s, int d, int a, int b) { uint8x16_t x = LDB(s, a), y = LDB(s, b); STB(s, d, (neon)); }
// shift counts: NEON shifts left by a signed count per element, right when it is negative
#define CW(y) S32(vandq_u32(y, vdupq_n_u32(31)))
#define CH(y) S16(vandq_u16(y, vdupq_n_u16(15)))
#define CB(y) S8(vandq_u8(y, vdupq_n_u8(7)))
#else
#define WORD2(name, scalar, neon) void vx_##name(PPC* s, int d, int a, int b) { for (int i = 0; i < 4; i++) { uint32_t x = gw(VR(a), i), y = gw(VR(b), i); sw(VR(d), i, (uint32_t)(scalar)); } }
#define HALF2(name, scalar, neon) void vx_##name(PPC* s, int d, int a, int b) { for (int i = 0; i < 8; i++) { uint16_t x = gh(VR(a), i), y = gh(VR(b), i); sh(VR(d), i, (uint16_t)(scalar)); } }
// (bytes on local copies: the compiler then knows that nothing overlaps and can take them sixteen at a time)
#define BYTE2(name, scalar, neon) void vx_##name(PPC* s, int d, int a, int b) { \
    uint8_t p[16], q[16]; memcpy(p, B(a), 16); memcpy(q, B(b), 16); \
    for (int i = 0; i < 16; i++) { uint8_t x = p[i], y = q[i]; p[i] = (uint8_t)(scalar); } \
    memcpy(B(d), p, 16); }
#endif
WORD2(adduwm, x + y, vaddq_u32(x, y))
WORD2(subuwm, x - y, vsubq_u32(x, y))
WORD2(slw, x << (y & 31), vshlq_u32(x, CW(y)))
WORD2(srw, x >> (y & 31), vshlq_u32(x, vnegq_s32(CW(y))))
WORD2(sraw, (int32_t)x >> (y & 31), U32(vshlq_s32(S32(x), vnegq_s32(CW(y)))))
WORD2(rlw, (x << (y & 31)) | ((y & 31) ? x >> (32 - (y & 31)) : 0), vorrq_u32(vshlq_u32(x, CW(y)), vshlq_u32(x, vsubq_s32(CW(y), vdupq_n_s32(32)))))
WORD2(maxsw, (int32_t)x > (int32_t)y ? x : y, U32(vmaxq_s32(S32(x), S32(y))))
WORD2(minsw, (int32_t)x < (int32_t)y ? x : y, U32(vminq_s32(S32(x), S32(y))))
WORD2(maxuw, x > y ? x : y, vmaxq_u32(x, y))
WORD2(minuw, x < y ? x : y, vminq_u32(x, y))
WORD2(addsws, ((int64_t)(int32_t)x + (int32_t)y > INT32_MAX ? INT32_MAX : (int64_t)(int32_t)x + (int32_t)y < INT32_MIN ? INT32_MIN : (int64_t)(int32_t)x + (int32_t)y), U32(vqaddq_s32(S32(x), S32(y))))
HALF2(adduhm, x + y, vaddq_u16(x, y))
HALF2(subuhm, x - y, vsubq_u16(x, y))
HALF2(slh, x << (y & 15), vshlq_u16(x, CH(y)))
HALF2(srh, x >> (y & 15), vshlq_u16(x, vnegq_s16(CH(y))))
HALF2(srah, (int16_t)x >> (y & 15), U16(vshlq_s16(S16(x), vnegq_s16(CH(y)))))
HALF2(addshs, ((int16_t)x + (int16_t)y > 32767 ? 32767 : (int16_t)x + (int16_t)y < -32768 ? -32768 : (int16_t)x + (int16_t)y), U16(vqaddq_s16(S16(x), S16(y))))
HALF2(subshs, ((int16_t)x - (int16_t)y > 32767 ? 32767 : (int16_t)x - (int16_t)y < -32768 ? -32768 : (int16_t)x - (int16_t)y), U16(vqsubq_s16(S16(x), S16(y))))
BYTE2(addubm, x + y, vaddq_u8(x, y))
BYTE2(sububm, x - y, vsubq_u8(x, y))
BYTE2(slb, x << (y & 7), vshlq_u8(x, CB(y)))
BYTE2(srb, x >> (y & 7), vshlq_u8(x, vnegq_s8(CB(y))))
BYTE2(srab, (int8_t)x >> (y & 7), U8(vshlq_s8(S8(x), vnegq_s8(CB(y)))))
BYTE2(addubs, x + y > 255 ? 255 : x + y, vqaddq_u8(x, y))
BYTE2(sububs, x < y ? 0 : x - y, vqsubq_u8(x, y))
BYTE2(maxub, x > y ? x : y, vmaxq_u8(x, y))
BYTE2(minub, x < y ? x : y, vminq_u8(x, y))
BYTE2(avgub, (x + y + 1) >> 1, vrhaddq_u8(x, y))

// ---- unpack, merge, pack
#if VX_NEON
void vx_upkhsb(PPC* s, int d, int b) { STH(s, d, U16(vmovl_s8(vld1_s8((const int8_t*)B(b))))); }
void vx_upklsb(PPC* s, int d, int b) { STH(s, d, U16(vmovl_s8(vld1_s8((const int8_t*)B(b) + 8)))); }
void vx_upkhsh(PPC* s, int d, int b) { STW(s, d, U32(vmovl_s16(vreinterpret_s16_u8(vrev16_u8(vld1_u8(B(b))))))); }
void vx_upklsh(PPC* s, int d, int b) { STW(s, d, U32(vmovl_s16(vreinterpret_s16_u8(vrev16_u8(vld1_u8(B(b) + 8)))))); }
// merging and the modulo packs only move whole elements: no byte order involved
void vx_mrghw(PPC* s, int d, int a, int b) { STB(s, d, vreinterpretq_u8_u32(vzipq_u32(vreinterpretq_u32_u8(LDB(s, a)), vreinterpretq_u32_u8(LDB(s, b))).val[0])); }
void vx_mrglw(PPC* s, int d, int a, int b) { STB(s, d, vreinterpretq_u8_u32(vzipq_u32(vreinterpretq_u32_u8(LDB(s, a)), vreinterpretq_u32_u8(LDB(s, b))).val[1])); }
void vx_mrghh(PPC* s, int d, int a, int b) { STB(s, d, vreinterpretq_u8_u16(vzipq_u16(vreinterpretq_u16_u8(LDB(s, a)), vreinterpretq_u16_u8(LDB(s, b))).val[0])); }
void vx_mrglh(PPC* s, int d, int a, int b) { STB(s, d, vreinterpretq_u8_u16(vzipq_u16(vreinterpretq_u16_u8(LDB(s, a)), vreinterpretq_u16_u8(LDB(s, b))).val[1])); }
void vx_mrghb(PPC* s, int d, int a, int b) { STB(s, d, vzipq_u8(LDB(s, a), LDB(s, b)).val[0]); }
void vx_mrglb(PPC* s, int d, int a, int b) { STB(s, d, vzipq_u8(LDB(s, a), LDB(s, b)).val[1]); }
void vx_pkswss(PPC* s, int d, int a, int b) { STH(s, d, U16(vcombine_s16(vqmovn_s32(S32(LDW(s, a))), vqmovn_s32(S32(LDW(s, b)))))); }
void vx_pkshus(PPC* s, int d, int a, int b) { STB(s, d, vcombine_u8(vqmovun_s16(S16(LDH(s, a))), vqmovun_s16(S16(LDH(s, b))))); }
void vx_pkshss(PPC* s, int d, int a, int b) { STB(s, d, U8(vcombine_s8(vqmovn_s16(S16(LDH(s, a))), vqmovn_s16(S16(LDH(s, b)))))); }
// the low byte of a big-endian halfword is its second byte, the low half of a word its second half
void vx_pkuhum(PPC* s, int d, int a, int b) { STB(s, d, vuzpq_u8(LDB(s, a), LDB(s, b)).val[1]); }
void vx_pkuwum(PPC* s, int d, int a, int b) { STB(s, d, vreinterpretq_u8_u16(vuzpq_u16(vreinterpretq_u16_u8(LDB(s, a)), vreinterpretq_u16_u8(LDB(s, b))).val[1])); }
#else
static inline int clamp(int x, int lo, int hi) { return x < lo ? lo : x > hi ? hi : x; }
// (the sources are read whole before the destination is written: it may be one of them)
void vx_upkhsb(PPC* s, int d, int b) { V r; for (int i = 0; i < 8; i++) sh(&r, i, (uint16_t)(int16_t)(int8_t)B(b)[i]); *VR(d) = r; }
void vx_upklsb(PPC* s, int d, int b) { V r; for (int i = 0; i < 8; i++) sh(&r, i, (uint16_t)(int16_t)(int8_t)B(b)[8 + i]); *VR(d) = r; }
static inline void unpack_halves(PPC* s, int d, int b, int from) {
    int16_t h[4];
    for (int i = 0; i < 4; i++) h[i] = (int16_t)gh(VR(b), from + i);
    for (int i = 0; i < 4; i++) sw(VR(d), i, (uint32_t)(int32_t)h[i]);
}
void vx_upkhsh(PPC* s, int d, int b) { unpack_halves(s, d, b, 0); }
void vx_upklsh(PPC* s, int d, int b) { unpack_halves(s, d, b, 4); }
// merges: elements of a and b alternately, from the high half (byte 0 on) or the low half (byte 8 on), as they lie
#define MERGE(name, from, type, R, size) void vx_##name(PPC* s, int d, int a, int b) { \
    type x[8 / size], y[8 / size]; \
    for (int i = 0; i < 8 / size; i++) { x[i] = R(B(a) + from + i * size); y[i] = R(B(b) + from + i * size); } \
    for (int i = 0; i < 8 / size; i++) { R(B(d) + 2 * i * size) = x[i]; R(B(d) + (2 * i + 1) * size) = y[i]; } }
#define R8(p) (*(uint8_t*)(p))
MERGE(mrghw, 0, uint32_t, R32, 4)
MERGE(mrglw, 8, uint32_t, R32, 4)
MERGE(mrghh, 0, uint16_t, R16, 2)
MERGE(mrglh, 8, uint16_t, R16, 2)
MERGE(mrghb, 0, uint8_t, R8, 1)
MERGE(mrglb, 8, uint8_t, R8, 1)
void vx_pkswss(PPC* s, int d, int a, int b) {
    V r;
    for (int i = 0; i < 4; i++) {
        int32_t x = (int32_t)gw(VR(a), i), y = (int32_t)gw(VR(b), i);
        sh(&r, i, (uint16_t)(x > 32767 ? 32767 : x < -32768 ? -32768 : x));
        sh(&r, 4 + i, (uint16_t)(y > 32767 ? 32767 : y < -32768 ? -32768 : y));
    }
    *VR(d) = r;
}
void vx_pkshus(PPC* s, int d, int a, int b) { V r; for (int i = 0; i < 8; i++) { r.b[i] = (uint8_t)clamp((int16_t)gh(VR(a), i), 0, 255); r.b[8 + i] = (uint8_t)clamp((int16_t)gh(VR(b), i), 0, 255); } *VR(d) = r; }
void vx_pkshss(PPC* s, int d, int a, int b) { V r; for (int i = 0; i < 8; i++) { r.b[i] = (uint8_t)clamp((int16_t)gh(VR(a), i), -128, 127); r.b[8 + i] = (uint8_t)clamp((int16_t)gh(VR(b), i), -128, 127); } *VR(d) = r; }
void vx_pkuhum(PPC* s, int d, int a, int b) { V r; for (int i = 0; i < 8; i++) { r.b[i] = B(a)[2 * i + 1]; r.b[8 + i] = B(b)[2 * i + 1]; } *VR(d) = r; }
void vx_pkuwum(PPC* s, int d, int a, int b) { V r; for (int i = 0; i < 4; i++) { R16(r.b + 2 * i) = R16(B(a) + 4 * i + 2); R16(r.b + 8 + 2 * i) = R16(B(b) + 4 * i + 2); } *VR(d) = r; }
#endif

// ---- compares: all ones where true; with the record bit, CR6 says "all" (8) or "none" (2)
static inline void record(PPC* s, int d, int rc) {     // from the result as stored
    if (rc) {
        uint64_t high = R64(B(d)), low = R64(B(d) + 8);
        s->cr[6] = (uint8_t)(((low & high) == ~(uint64_t)0 ? 8 : 0) | ((low | high) == 0 ? 2 : 0));
    }
}
// the float compares element by element on every host (a NaN on either side: false)
#define CMPF(name, expr) void vx_##name(PPC* s, int d, int a, int b, int rc) { for (int i = 0; i < 4; i++) { float x = gf(VR(a), i), y = gf(VR(b), i); sw(VR(d), i, (expr) ? 0xFFFFFFFFu : 0); } record(s, d, rc); }
CMPF(cmpeqfp, x == y)
CMPF(cmpgefp, x >= y)
CMPF(cmpgtfp, x > y)
#if VX_NEON
static inline void record_q(PPC* s, uint8x16_t r, int rc) {
    if (rc) {
        uint64x2_t q = vreinterpretq_u64_u8(r);
        uint64_t low = vgetq_lane_u64(q, 0), high = vgetq_lane_u64(q, 1);
        s->cr[6] = (uint8_t)(((low & high) == ~(uint64_t)0 ? 8 : 0) | ((low | high) == 0 ? 2 : 0));
    }
}
// a result of all ones or zeros reads the same in any byte order; equality needs none at all
#define CMPI(name, neon) void vx_##name(PPC* s, int d, int a, int b, int rc) { uint8x16_t r = (neon); STB(s, d, r); record_q(s, r, rc); }
CMPI(cmpequw, vreinterpretq_u8_u32(vceqq_u32(vreinterpretq_u32_u8(LDB(s, a)), vreinterpretq_u32_u8(LDB(s, b)))))
CMPI(cmpgtuw, vreinterpretq_u8_u32(vcgtq_u32(LDW(s, a), LDW(s, b))))
CMPI(cmpgtsw, vreinterpretq_u8_u32(vcgtq_s32(S32(LDW(s, a)), S32(LDW(s, b)))))
CMPI(cmpequb, vceqq_u8(LDB(s, a), LDB(s, b)))
CMPI(cmpgtub, vcgtq_u8(LDB(s, a), LDB(s, b)))
CMPI(cmpequh, vreinterpretq_u8_u16(vceqq_u16(vreinterpretq_u16_u8(LDB(s, a)), vreinterpretq_u16_u8(LDB(s, b)))))
#else
#define CMPW(name, expr) void vx_##name(PPC* s, int d, int a, int b, int rc) { for (int i = 0; i < 4; i++) { uint32_t x = gw(VR(a), i), y = gw(VR(b), i); sw(VR(d), i, (expr) ? 0xFFFFFFFFu : 0); } record(s, d, rc); }
CMPW(cmpequw, x == y)
CMPW(cmpgtuw, x > y)
CMPW(cmpgtsw, (int32_t)x > (int32_t)y)
void vx_cmpequb(PPC* s, int d, int a, int b, int rc) { for (int i = 0; i < 16; i++) B(d)[i] = B(a)[i] == B(b)[i] ? 0xFF : 0; record(s, d, rc); }
void vx_cmpgtub(PPC* s, int d, int a, int b, int rc) { for (int i = 0; i < 16; i++) B(d)[i] = B(a)[i] > B(b)[i] ? 0xFF : 0; record(s, d, rc); }
void vx_cmpequh(PPC* s, int d, int a, int b, int rc) { for (int i = 0; i < 8; i++) sh(VR(d), i, gh(VR(a), i) == gh(VR(b), i) ? 0xFFFF : 0); record(s, d, rc); }
#endif

// ---- VMX128's own
// vrlimi128: b's elements rotated left by whole elements; those the mask chooses (8 = element 0 ... 1 = element 3)
// go into d, the others of d stay
void vx_rlimi(PPC* s, int d, int b, int mask, int rotate) {
#if VX_NEON
#define M4(m, bit) ((m) & (bit) ? 255 : 0), ((m) & (bit) ? 255 : 0), ((m) & (bit) ? 255 : 0), ((m) & (bit) ? 255 : 0)
#define M16(m) {M4(m, 8), M4(m, 4), M4(m, 2), M4(m, 1)}
    static const uint8_t chosen[16][16] = {M16(0), M16(1), M16(2), M16(3), M16(4), M16(5), M16(6), M16(7), M16(8), M16(9), M16(10), M16(11), M16(12), M16(13), M16(14), M16(15)};
#undef M16
#undef M4
    static const uint8_t rotated[4][16] = {
        {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15}, {4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 0, 1, 2, 3},
        {8, 9, 10, 11, 12, 13, 14, 15, 0, 1, 2, 3, 4, 5, 6, 7}, {12, 13, 14, 15, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}};
    STB(s, d, vbslq_u8(vld1q_u8(chosen[mask & 15]), tbl1(LDB(s, b), vld1q_u8(rotated[rotate & 3])), LDB(s, d)));
#else
    uint32_t from[4];               // the elements as they lie, read before d (which may be b) changes
    for (int i = 0; i < 4; i++) from[i] = R32(B(b) + i * 4);
    for (int i = 0; i < 4; i++) if (mask & (8 >> i)) R32(B(d) + i * 4) = from[(i + rotate) & 3];
#endif
}

// an instruction not written yet: said once per kind, the destination left as it is (the program's drawing
// arithmetic, whose results nothing here looks at, is most of what remains)
void vx_soft(PPC* s, uint32_t at, uint32_t word, const char* what) {
    static const char* seen[64];
    static int count;
    (void)s;
    for (int i = 0; i < count; i++) if (seen[i] == what) return;
    if (count < 64) seen[count++] = what;
    fprintf(stderr, "vmx: not written yet: %s (first at %08x, %08x); its result is left unchanged\n", what, at, word);
}
