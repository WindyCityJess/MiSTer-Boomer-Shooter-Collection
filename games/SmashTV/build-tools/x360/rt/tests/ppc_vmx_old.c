// ppc_vmx_old.c: the first version of rt/ppc_vmx.c, kept as it was (plain byte loops, written for being right
// and readable) as the reference of rt/tests/vmx_test.c; vmx_old_names.h renames its functions to old_vx_*.
// Below the include line the text is the original file, unchanged.
// MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
#include "vmx_old_names.h"
// ppc_vmx.c: the PowerPC vector instructions (VMX and the Xbox 360's VMX128) of the translated program, one plain
// C function each: they are 0.6 % of the program (memory copies, the Direct3D and sound libraries' arithmetic),
// so they are written for being right and readable, not for speed. A vector register holds its 16 bytes in the
// guest's order: b[0] is the most significant byte of element 0.
// MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
#include "ppc.h"
#include <stdio.h>

typedef PPCVector V;
static uint32_t gw(const V* v, int i) { return ((uint32_t)v->b[i * 4] << 24) | ((uint32_t)v->b[i * 4 + 1] << 16) | ((uint32_t)v->b[i * 4 + 2] << 8) | v->b[i * 4 + 3]; }
static void sw(V* v, int i, uint32_t x) { v->b[i * 4] = (uint8_t)(x >> 24); v->b[i * 4 + 1] = (uint8_t)(x >> 16); v->b[i * 4 + 2] = (uint8_t)(x >> 8); v->b[i * 4 + 3] = (uint8_t)x; }
static float gf(const V* v, int i) { uint32_t x = gw(v, i); float f; memcpy(&f, &x, 4); return f; }
static void sf(V* v, int i, float f) { uint32_t x; memcpy(&x, &f, 4); sw(v, i, x); }
static uint16_t gh(const V* v, int i) { return (uint16_t)((v->b[i * 2] << 8) | v->b[i * 2 + 1]); }
static void sh(V* v, int i, uint16_t x) { v->b[i * 2] = (uint8_t)(x >> 8); v->b[i * 2 + 1] = (uint8_t)x; }
#define VR(n) (&s->v[n])

// ---- loads and stores
void vx_lvx(PPC* s, int d, uint32_t ea) { memcpy(VR(d)->b, HOSTP(ea & ~15u), 16); }
void vx_stvx(PPC* s, int d, uint32_t ea) { memcpy(HOSTP(ea & ~15u), VR(d)->b, 16); }
void vx_lvlx(PPC* s, int d, uint32_t ea) {
    unsigned n = 16 - (ea & 15);
    V r; memset(&r, 0, 16);
    memcpy(r.b, HOSTP(ea), n);
    *VR(d) = r;
}
void vx_lvrx(PPC* s, int d, uint32_t ea) {
    unsigned n = ea & 15;
    V r; memset(&r, 0, 16);
    if (n) memcpy(r.b + 16 - n, HOSTP(ea - n), n);
    *VR(d) = r;
}
void vx_stvlx(PPC* s, int d, uint32_t ea) { memcpy(HOSTP(ea), VR(d)->b, 16 - (ea & 15)); }
void vx_stvrx(PPC* s, int d, uint32_t ea) { unsigned n = ea & 15; if (n) memcpy(HOSTP(ea - n), VR(d)->b + 16 - n, n); }
void vx_stvewx(PPC* s, int d, uint32_t ea) { ea &= ~3u; memcpy(HOSTP(ea), VR(d)->b + (ea & 12), 4); }
void vx_stvehx(PPC* s, int d, uint32_t ea) { ea &= ~1u; memcpy(HOSTP(ea), VR(d)->b + (ea & 14), 2); }
void vx_stvebx(PPC* s, int d, uint32_t ea) { *HOSTP(ea) = VR(d)->b[ea & 15]; }
void vx_lvsl(PPC* s, int d, uint32_t ea) { for (int i = 0; i < 16; i++) VR(d)->b[i] = (uint8_t)((ea & 15) + (uint32_t)i); }
void vx_lvsr(PPC* s, int d, uint32_t ea) { for (int i = 0; i < 16; i++) VR(d)->b[i] = (uint8_t)(16 - (ea & 15) + (uint32_t)i); }

// ---- bits
void vx_and(PPC* s, int d, int a, int b) { for (int i = 0; i < 16; i++) VR(d)->b[i] = VR(a)->b[i] & VR(b)->b[i]; }
void vx_andc(PPC* s, int d, int a, int b) { for (int i = 0; i < 16; i++) VR(d)->b[i] = VR(a)->b[i] & (uint8_t)~VR(b)->b[i]; }
void vx_or(PPC* s, int d, int a, int b) { for (int i = 0; i < 16; i++) VR(d)->b[i] = VR(a)->b[i] | VR(b)->b[i]; }
void vx_xor(PPC* s, int d, int a, int b) { for (int i = 0; i < 16; i++) VR(d)->b[i] = VR(a)->b[i] ^ VR(b)->b[i]; }
void vx_nor(PPC* s, int d, int a, int b) { for (int i = 0; i < 16; i++) VR(d)->b[i] = (uint8_t)~(VR(a)->b[i] | VR(b)->b[i]); }
void vx_sel(PPC* s, int d, int a, int b, int c) {
    V r;
    for (int i = 0; i < 16; i++) r.b[i] = (VR(a)->b[i] & (uint8_t)~VR(c)->b[i]) | (VR(b)->b[i] & VR(c)->b[i]);
    *VR(d) = r;
}
void vx_perm(PPC* s, int d, int a, int b, int c) {
    V r;
    for (int i = 0; i < 16; i++) { unsigned k = VR(c)->b[i] & 31; r.b[i] = k < 16 ? VR(a)->b[k] : VR(b)->b[k - 16]; }
    *VR(d) = r;
}
void vx_sldoi(PPC* s, int d, int a, int b, int shift) {
    V r;
    for (int i = 0; i < 16; i++) { int k = i + shift; r.b[i] = k < 16 ? VR(a)->b[k] : VR(b)->b[k - 16]; }
    *VR(d) = r;
}
void vx_slo(PPC* s, int d, int a, int b) {       // left by whole bytes
    int n = (VR(b)->b[15] >> 3) & 15;
    V r;
    for (int i = 0; i < 16; i++) r.b[i] = i + n < 16 ? VR(a)->b[i + n] : 0;
    *VR(d) = r;
}
void vx_sro(PPC* s, int d, int a, int b) {
    int n = (VR(b)->b[15] >> 3) & 15;
    V r;
    for (int i = 0; i < 16; i++) r.b[i] = i - n >= 0 ? VR(a)->b[i - n] : 0;
    *VR(d) = r;
}
void vx_sl(PPC* s, int d, int a, int b) {        // left by 0..7 bits
    int n = VR(b)->b[15] & 7;
    V r;
    for (int i = 0; i < 16; i++) r.b[i] = (uint8_t)((VR(a)->b[i] << n) | (i < 15 && n ? VR(a)->b[i + 1] >> (8 - n) : 0));
    *VR(d) = r;
}
void vx_sr(PPC* s, int d, int a, int b) {
    int n = VR(b)->b[15] & 7;
    V r;
    for (int i = 0; i < 16; i++) r.b[i] = (uint8_t)((VR(a)->b[i] >> n) | (i > 0 && n ? VR(a)->b[i - 1] << (8 - n) : 0));
    *VR(d) = r;
}

// ---- splats
void vx_spltw(PPC* s, int d, int b, int n) { uint32_t x = gw(VR(b), n & 3); for (int i = 0; i < 4; i++) sw(VR(d), i, x); }
void vx_splth(PPC* s, int d, int b, int n) { uint16_t x = gh(VR(b), n & 7); for (int i = 0; i < 8; i++) sh(VR(d), i, x); }
void vx_spltb(PPC* s, int d, int b, int n) { uint8_t x = VR(b)->b[n & 15]; memset(VR(d)->b, x, 16); }
void vx_spltisw(PPC* s, int d, int imm) { for (int i = 0; i < 4; i++) sw(VR(d), i, (uint32_t)imm); }
void vx_spltish(PPC* s, int d, int imm) { for (int i = 0; i < 8; i++) sh(VR(d), i, (uint16_t)imm); }
void vx_spltisb(PPC* s, int d, int imm) { memset(VR(d)->b, (uint8_t)imm, 16); }

// ---- floats, element by element
#define FLOAT2(name, expr) void vx_##name(PPC* s, int d, int a, int b) { V r; for (int i = 0; i < 4; i++) { float x = gf(VR(a), i), y = gf(VR(b), i); (void)x; (void)y; sf(&r, i, (expr)); } *VR(d) = r; }
FLOAT2(addfp, x + y)
FLOAT2(subfp, x - y)
FLOAT2(mulfp, x * y)
FLOAT2(maxfp, x > y ? x : y)
FLOAT2(minfp, x < y ? x : y)
#define FLOAT1(name, expr) void vx_##name(PPC* s, int d, int b) { V r; for (int i = 0; i < 4; i++) { float y = gf(VR(b), i); sf(&r, i, (expr)); } *VR(d) = r; }
FLOAT1(refp, 1.0f / y)
FLOAT1(rsqrtefp, 1.0f / sqrtf(y))
FLOAT1(rfin, nearbyintf(y))
FLOAT1(rfiz, truncf(y))
FLOAT1(rfip, ceilf(y))
FLOAT1(rfim, floorf(y))
void vx_maddfp(PPC* s, int d, int a, int c, int b) {       // a * c + b
    V r;
    for (int i = 0; i < 4; i++) sf(&r, i, gf(VR(a), i) * gf(VR(c), i) + gf(VR(b), i));
    *VR(d) = r;
}
void vx_nmsubfp(PPC* s, int d, int a, int c, int b) {      // -(a * c - b)
    V r;
    for (int i = 0; i < 4; i++) sf(&r, i, -(gf(VR(a), i) * gf(VR(c), i) - gf(VR(b), i)));
    *VR(d) = r;
}
void vx_msum3fp(PPC* s, int d, int a, int b) {
    float x = gf(VR(a), 0) * gf(VR(b), 0) + gf(VR(a), 1) * gf(VR(b), 1) + gf(VR(a), 2) * gf(VR(b), 2);
    for (int i = 0; i < 4; i++) sf(VR(d), i, x);
}
void vx_msum4fp(PPC* s, int d, int a, int b) {
    float x = gf(VR(a), 0) * gf(VR(b), 0) + gf(VR(a), 1) * gf(VR(b), 1) + gf(VR(a), 2) * gf(VR(b), 2) + gf(VR(a), 3) * gf(VR(b), 3);
    for (int i = 0; i < 4; i++) sf(VR(d), i, x);
}
void vx_cfsx(PPC* s, int d, int b, int n) { V r; for (int i = 0; i < 4; i++) sf(&r, i, (float)(int32_t)gw(VR(b), i) / (float)(1u << n)); *VR(d) = r; }
void vx_cfux(PPC* s, int d, int b, int n) { V r; for (int i = 0; i < 4; i++) sf(&r, i, (float)gw(VR(b), i) / (float)(1u << n)); *VR(d) = r; }
void vx_ctsxs(PPC* s, int d, int b, int n) {
    V r;
    for (int i = 0; i < 4; i++) {
        double x = (double)gf(VR(b), i) * (double)(1u << n);
        sw(&r, i, (uint32_t)(x != x ? 0 : x >= 2147483647.0 ? INT32_MAX : x <= -2147483648.0 ? INT32_MIN : (int32_t)x));
    }
    *VR(d) = r;
}
void vx_ctuxs(PPC* s, int d, int b, int n) {
    V r;
    for (int i = 0; i < 4; i++) {
        double x = (double)gf(VR(b), i) * (double)(1u << n);
        sw(&r, i, x != x || x <= 0 ? 0 : x >= 4294967295.0 ? UINT32_MAX : (uint32_t)x);
    }
    *VR(d) = r;
}

// ---- integers
#define WORD2(name, expr) void vx_##name(PPC* s, int d, int a, int b) { V r; for (int i = 0; i < 4; i++) { uint32_t x = gw(VR(a), i), y = gw(VR(b), i); sw(&r, i, (uint32_t)(expr)); } *VR(d) = r; }
WORD2(adduwm, x + y)
WORD2(subuwm, x - y)
WORD2(slw, x << (y & 31))
WORD2(srw, x >> (y & 31))
WORD2(sraw, (int32_t)x >> (y & 31))
WORD2(rlw, (x << (y & 31)) | ((y & 31) ? x >> (32 - (y & 31)) : 0))
WORD2(maxsw, (int32_t)x > (int32_t)y ? x : y)
WORD2(minsw, (int32_t)x < (int32_t)y ? x : y)
WORD2(maxuw, x > y ? x : y)
WORD2(minuw, x < y ? x : y)
#define HALF2(name, expr) void vx_##name(PPC* s, int d, int a, int b) { V r; for (int i = 0; i < 8; i++) { uint16_t x = gh(VR(a), i), y = gh(VR(b), i); sh(&r, i, (uint16_t)(expr)); } *VR(d) = r; }
HALF2(adduhm, x + y)
HALF2(subuhm, x - y)
HALF2(slh, x << (y & 15))
HALF2(srh, x >> (y & 15))
HALF2(srah, (int16_t)x >> (y & 15))
#define BYTE2(name, expr) void vx_##name(PPC* s, int d, int a, int b) { V r; for (int i = 0; i < 16; i++) { uint8_t x = VR(a)->b[i], y = VR(b)->b[i]; r.b[i] = (uint8_t)(expr); } *VR(d) = r; }
BYTE2(addubm, x + y)
BYTE2(sububm, x - y)
BYTE2(slb, x << (y & 7))
BYTE2(srb, x >> (y & 7))
BYTE2(srab, (int8_t)x >> (y & 7))
BYTE2(addubs, x + y > 255 ? 255 : x + y)
BYTE2(sububs, x < y ? 0 : x - y)
BYTE2(maxub, x > y ? x : y)
BYTE2(minub, x < y ? x : y)
BYTE2(avgub, (x + y + 1) >> 1)
void vx_addsws(PPC* s, int d, int a, int b) { V r; for (int i = 0; i < 4; i++) { int64_t x = (int64_t)(int32_t)gw(VR(a), i) + (int32_t)gw(VR(b), i); sw(&r, i, (uint32_t)(x > INT32_MAX ? INT32_MAX : x < INT32_MIN ? INT32_MIN : x)); } *VR(d) = r; }
void vx_addshs(PPC* s, int d, int a, int b) { V r; for (int i = 0; i < 8; i++) { int x = (int16_t)gh(VR(a), i) + (int16_t)gh(VR(b), i); sh(&r, i, (uint16_t)(x > 32767 ? 32767 : x < -32768 ? -32768 : x)); } *VR(d) = r; }
void vx_subshs(PPC* s, int d, int a, int b) { V r; for (int i = 0; i < 8; i++) { int x = (int16_t)gh(VR(a), i) - (int16_t)gh(VR(b), i); sh(&r, i, (uint16_t)(x > 32767 ? 32767 : x < -32768 ? -32768 : x)); } *VR(d) = r; }

// ---- unpack, merge, pack
void vx_upkhsb(PPC* s, int d, int b) { V r; for (int i = 0; i < 8; i++) sh(&r, i, (uint16_t)(int16_t)(int8_t)VR(b)->b[i]); *VR(d) = r; }
void vx_upklsb(PPC* s, int d, int b) { V r; for (int i = 0; i < 8; i++) sh(&r, i, (uint16_t)(int16_t)(int8_t)VR(b)->b[8 + i]); *VR(d) = r; }
void vx_upkhsh(PPC* s, int d, int b) { V r; for (int i = 0; i < 4; i++) sw(&r, i, (uint32_t)(int32_t)(int16_t)gh(VR(b), i)); *VR(d) = r; }
void vx_upklsh(PPC* s, int d, int b) { V r; for (int i = 0; i < 4; i++) sw(&r, i, (uint32_t)(int32_t)(int16_t)gh(VR(b), 4 + i)); *VR(d) = r; }
void vx_mrghw(PPC* s, int d, int a, int b) { V r; sw(&r, 0, gw(VR(a), 0)); sw(&r, 1, gw(VR(b), 0)); sw(&r, 2, gw(VR(a), 1)); sw(&r, 3, gw(VR(b), 1)); *VR(d) = r; }
void vx_mrglw(PPC* s, int d, int a, int b) { V r; sw(&r, 0, gw(VR(a), 2)); sw(&r, 1, gw(VR(b), 2)); sw(&r, 2, gw(VR(a), 3)); sw(&r, 3, gw(VR(b), 3)); *VR(d) = r; }
void vx_mrghh(PPC* s, int d, int a, int b) { V r; for (int i = 0; i < 4; i++) { sh(&r, i * 2, gh(VR(a), i)); sh(&r, i * 2 + 1, gh(VR(b), i)); } *VR(d) = r; }
void vx_mrglh(PPC* s, int d, int a, int b) { V r; for (int i = 0; i < 4; i++) { sh(&r, i * 2, gh(VR(a), 4 + i)); sh(&r, i * 2 + 1, gh(VR(b), 4 + i)); } *VR(d) = r; }
void vx_mrghb(PPC* s, int d, int a, int b) { V r; for (int i = 0; i < 8; i++) { r.b[i * 2] = VR(a)->b[i]; r.b[i * 2 + 1] = VR(b)->b[i]; } *VR(d) = r; }
void vx_mrglb(PPC* s, int d, int a, int b) { V r; for (int i = 0; i < 8; i++) { r.b[i * 2] = VR(a)->b[8 + i]; r.b[i * 2 + 1] = VR(b)->b[8 + i]; } *VR(d) = r; }
static int clamp(int x, int lo, int hi) { return x < lo ? lo : x > hi ? hi : x; }
void vx_pkswss(PPC* s, int d, int a, int b) { V r; for (int i = 0; i < 4; i++) { sh(&r, i, (uint16_t)clamp((int32_t)gw(VR(a), i) > 32767 ? 32767 : (int32_t)gw(VR(a), i) < -32768 ? -32768 : (int32_t)gw(VR(a), i), -32768, 32767)); sh(&r, 4 + i, (uint16_t)((int32_t)gw(VR(b), i) > 32767 ? 32767 : (int32_t)gw(VR(b), i) < -32768 ? -32768 : (int32_t)gw(VR(b), i))); } *VR(d) = r; }
void vx_pkshus(PPC* s, int d, int a, int b) { V r; for (int i = 0; i < 8; i++) { r.b[i] = (uint8_t)clamp((int16_t)gh(VR(a), i), 0, 255); r.b[8 + i] = (uint8_t)clamp((int16_t)gh(VR(b), i), 0, 255); } *VR(d) = r; }
void vx_pkshss(PPC* s, int d, int a, int b) { V r; for (int i = 0; i < 8; i++) { r.b[i] = (uint8_t)clamp((int16_t)gh(VR(a), i), -128, 127); r.b[8 + i] = (uint8_t)clamp((int16_t)gh(VR(b), i), -128, 127); } *VR(d) = r; }
void vx_pkuhum(PPC* s, int d, int a, int b) { V r; for (int i = 0; i < 8; i++) { r.b[i] = (uint8_t)gh(VR(a), i); r.b[8 + i] = (uint8_t)gh(VR(b), i); } *VR(d) = r; }
void vx_pkuwum(PPC* s, int d, int a, int b) { V r; for (int i = 0; i < 4; i++) { sh(&r, i, (uint16_t)gw(VR(a), i)); sh(&r, 4 + i, (uint16_t)gw(VR(b), i)); } *VR(d) = r; }

// ---- compares: all ones where true; with the record bit, CR6 says "all" (8) or "none" (2)
static void record(PPC* s, const V* r, int rc) {
    if (!rc) return;
    int all = 1, none = 1;
    for (int i = 0; i < 16; i++) { if (r->b[i] != 0xFF) all = 0; if (r->b[i]) none = 0; }
    s->cr[6] = (uint8_t)((all ? 8 : 0) | (none ? 2 : 0));
}
#define CMPF(name, expr) void vx_##name(PPC* s, int d, int a, int b, int rc) { V r; for (int i = 0; i < 4; i++) { float x = gf(VR(a), i), y = gf(VR(b), i); sw(&r, i, (expr) ? 0xFFFFFFFFu : 0); } *VR(d) = r; record(s, &r, rc); }
CMPF(cmpeqfp, x == y)
CMPF(cmpgefp, x >= y)
CMPF(cmpgtfp, x > y)
#define CMPW(name, expr) void vx_##name(PPC* s, int d, int a, int b, int rc) { V r; for (int i = 0; i < 4; i++) { uint32_t x = gw(VR(a), i), y = gw(VR(b), i); sw(&r, i, (expr) ? 0xFFFFFFFFu : 0); } *VR(d) = r; record(s, &r, rc); }
CMPW(cmpequw, x == y)
CMPW(cmpgtuw, x > y)
CMPW(cmpgtsw, (int32_t)x > (int32_t)y)
void vx_cmpequb(PPC* s, int d, int a, int b, int rc) { V r; for (int i = 0; i < 16; i++) r.b[i] = VR(a)->b[i] == VR(b)->b[i] ? 0xFF : 0; *VR(d) = r; record(s, &r, rc); }
void vx_cmpgtub(PPC* s, int d, int a, int b, int rc) { V r; for (int i = 0; i < 16; i++) r.b[i] = VR(a)->b[i] > VR(b)->b[i] ? 0xFF : 0; *VR(d) = r; record(s, &r, rc); }
void vx_cmpequh(PPC* s, int d, int a, int b, int rc) { V r; for (int i = 0; i < 8; i++) sh(&r, i, gh(VR(a), i) == gh(VR(b), i) ? 0xFFFF : 0); *VR(d) = r; record(s, &r, rc); }

// ---- VMX128's own
void vx_rlimi(PPC* s, int d, int b, int mask, int rotate) {    // the chosen elements of b, rotated left by whole elements, into d
    V r = *VR(d);
    for (int i = 0; i < 4; i++) if (mask & (8 >> i)) sw(&r, i, gw(VR(b), (i + rotate) & 3));
    *VR(d) = r;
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
