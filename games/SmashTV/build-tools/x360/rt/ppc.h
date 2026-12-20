// ppc.h: the guest machine of the translated Xbox 360 program (ppc2c.py's output): registers, memory, the
// instruction helpers. The guest is big-endian; its memory is one arena, guest address -> arena + (address & mask).
// MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>

typedef union { double d; uint64_t u; } PPCFloat;
typedef struct { uint8_t b[16]; } PPCVector;

typedef struct PPC {
    uint64_t r[32];
    uint64_t lr, ctr;
    uint64_t ca;            // XER's carry
    uint8_t cr[8];          // each field: 8 less, 4 greater, 2 equal, 1 summary overflow
    uint32_t fpscr;
    PPCFloat f[32];
    PPCVector v[128];
} PPC;

typedef void (*PPCFunction)(PPC* s);
typedef struct { uint32_t address; PPCFunction function; } PPCEntry;
extern const PPCEntry ppc_functions[];
extern const unsigned ppc_function_count;
extern const uint32_t ppc_text_start, ppc_text_end;
extern PPCFunction* ppc_direct;        // every instruction address of the code -> its function or null (rt_main.c)
extern uint32_t ppc_direct_count;      // 0 until the table is made (the first ppc_call)

// the arena: guest addresses 0x80000000..0x8FFFFFFF (the program at 0x82000000, heaps and stacks given out above it)
#define PPC_ARENA_MASK 0x0FFFFFFFu
extern uint8_t* ppc_mem;
#define HOSTP(a) (ppc_mem + ((uint32_t)(a) & PPC_ARENA_MASK))

static inline uint8_t M8(uint32_t a) { return *HOSTP(a); }
static inline uint16_t M16R(uint32_t a) { uint16_t v; memcpy(&v, HOSTP(a), 2); return v; }
static inline uint32_t M32R(uint32_t a) { uint32_t v; memcpy(&v, HOSTP(a), 4); return v; }
static inline uint64_t M64R(uint32_t a) { uint64_t v; memcpy(&v, HOSTP(a), 8); return v; }
static inline uint16_t M16(uint32_t a) { return __builtin_bswap16(M16R(a)); }
static inline uint32_t M32(uint32_t a) { return __builtin_bswap32(M32R(a)); }
static inline uint64_t M64(uint32_t a) { return __builtin_bswap64(M64R(a)); }
static inline void W8(uint32_t a, uint64_t v) { *HOSTP(a) = (uint8_t)v; }
static inline void W16R(uint32_t a, uint64_t v) { uint16_t x = (uint16_t)v; memcpy(HOSTP(a), &x, 2); }
static inline void W32R(uint32_t a, uint64_t v) { uint32_t x = (uint32_t)v; memcpy(HOSTP(a), &x, 4); }
static inline void W64R(uint32_t a, uint64_t v) { memcpy(HOSTP(a), &v, 8); }
static inline void W16(uint32_t a, uint64_t v) { W16R(a, __builtin_bswap16((uint16_t)v)); }
static inline void W32(uint32_t a, uint64_t v) { W32R(a, __builtin_bswap32((uint32_t)v)); }
static inline void W64(uint32_t a, uint64_t v) { W64R(a, __builtin_bswap64(v)); }

static inline double LOADF(uint32_t a) { uint32_t u = M32(a); float f; memcpy(&f, &u, 4); return (double)f; }
static inline double LOADD(uint32_t a) { uint64_t u = M64(a); double d; memcpy(&d, &u, 8); return d; }
static inline void STOREF(uint32_t a, double d) { float f = (float)d; uint32_t u; memcpy(&u, &f, 4); W32(a, u); }
static inline void STORED(uint32_t a, double d) { uint64_t u; memcpy(&u, &d, 8); W64(a, u); }

#define CMP(a, b) ((uint8_t)((a) < (b) ? 8 : (a) > (b) ? 4 : 2))
#define CR0(s, v) ((s)->cr[0] = CMP((int64_t)(v), (int64_t)0))
#define CR1(s) ((void)0)
static inline uint8_t FCMP(double a, double b) { return a < b ? 8 : a > b ? 4 : a == b ? 2 : 1; }

static inline uint64_t ROTL32W(uint64_t v, unsigned n) {      // the low word rotated, in both halves (as rlwinm sees it)
    uint32_t x = (uint32_t)v;
    n &= 31;
    x = n ? (x << n) | (x >> (32 - n)) : x;
    return ((uint64_t)x << 32) | x;
}
static inline uint64_t ROTL64(uint64_t v, unsigned n) { n &= 63; return n ? (v << n) | (v >> (64 - n)) : v; }
static inline uint64_t SLW(uint64_t v, uint64_t n) { return (n & 0x20) ? 0 : (uint64_t)(uint32_t)((uint32_t)v << (n & 31)); }
static inline uint64_t SRW(uint64_t v, uint64_t n) { return (n & 0x20) ? 0 : (uint64_t)((uint32_t)v >> (n & 31)); }
static inline uint64_t SLD(uint64_t v, uint64_t n) { return (n & 0x40) ? 0 : v << (n & 63); }
static inline uint64_t SRD(uint64_t v, uint64_t n) { return (n & 0x40) ? 0 : v >> (n & 63); }
static inline uint64_t SRAW(PPC* s, uint64_t v, uint64_t n) {
    int32_t x = (int32_t)v;
    if (n & 0x20) { s->ca = x < 0; return (uint64_t)(int64_t)(x >> 31); }
    n &= 31;
    s->ca = x < 0 && n && ((uint32_t)x & ((1u << n) - 1)) != 0;
    return (uint64_t)(int64_t)(x >> n);
}
static inline uint64_t SRAD(PPC* s, uint64_t v, uint64_t n) {
    int64_t x = (int64_t)v;
    if (n & 0x40) { s->ca = x < 0; return (uint64_t)(x >> 63); }
    n &= 63;
    s->ca = x < 0 && n && ((uint64_t)x & ((1ull << n) - 1)) != 0;
    return (uint64_t)(x >> n);
}
static inline uint64_t CLZ32(uint64_t v) { return (uint32_t)v ? (uint64_t)__builtin_clz((uint32_t)v) : 32; }
static inline uint64_t CLZ64(uint64_t v) { return v ? (uint64_t)__builtin_clzll(v) : 64; }
static inline uint64_t DIVW(uint64_t a, uint64_t b) {
    int32_t x = (int32_t)a, y = (int32_t)b;
    if (y == 0 || (x == INT32_MIN && y == -1)) return 0;
    return (uint64_t)(uint32_t)(x / y);
}
static inline uint64_t DIVWU(uint64_t a, uint64_t b) { return (uint32_t)b ? (uint64_t)((uint32_t)a / (uint32_t)b) : 0; }
static inline uint64_t DIVD(uint64_t a, uint64_t b) {
    int64_t x = (int64_t)a, y = (int64_t)b;
    if (y == 0 || (x == INT64_MIN && y == -1)) return 0;
    return (uint64_t)(x / y);
}
static inline uint64_t DIVDU(uint64_t a, uint64_t b) { return b ? a / b : 0; }
static inline uint64_t MULHDU(uint64_t a, uint64_t b) {         // the high half of the 128-bit product (no __int128 on 32-bit ARM)
    uint64_t al = (uint32_t)a, ah = a >> 32, bl = (uint32_t)b, bh = b >> 32;
    uint64_t mid = ah * bl + ((al * bl) >> 32), mid2 = al * bh + (uint32_t)mid;
    return ah * bh + (mid >> 32) + (mid2 >> 32);
}
static inline uint64_t MULHD(uint64_t a, uint64_t b) {
    uint64_t h = MULHDU(a, b);
    if ((int64_t)a < 0) h -= b;
    if ((int64_t)b < 0) h -= a;
    return h;
}
static inline int32_t FCTIWZ(double d) { return d >= 2147483647.0 ? INT32_MAX : d <= -2147483648.0 ? INT32_MIN : d != d ? INT32_MIN : (int32_t)d; }
static inline int32_t FCTIW(double d) { return FCTIWZ(nearbyint(d)); }
static inline int64_t FCTIDZ(double d) { return d >= 9223372036854775807.0 ? INT64_MAX : d <= -9223372036854775808.0 ? INT64_MIN : d != d ? INT64_MIN : (int64_t)d; }
static inline int64_t FCTID(double d) { return FCTIDZ(nearbyint(d)); }
static inline uint64_t MFCR(PPC* s) {
    uint32_t v = 0;
    for (int i = 0; i < 8; i++) v = (v << 4) | (s->cr[i] & 15);
    return v;
}
static inline void MTCRF(PPC* s, unsigned mask, uint64_t v) {
    for (int i = 0; i < 8; i++) if (mask & (0x80 >> i)) s->cr[i] = (uint8_t)((v >> (28 - 4 * i)) & 15);
}

// the runtime's side (rt_main.c)
void ppc_call(PPC* s, uint32_t address);                         // an indirect call or jump
void ppc_import(PPC* s, int library, int ordinal, uint32_t thunk);
void ppc_bad_target(PPC* s, uint32_t from, uint32_t to);
void ppc_trap(PPC* s, uint32_t at);
void ppc_unimpl(PPC* s, uint32_t at, uint32_t word, const char* what);
uint64_t ppc_mfspr(PPC* s, int spr);
static inline void ppc_dcbz(uint32_t a, unsigned n) { memset(HOSTP(a & ~(n - 1)), 0, n); }
#define UNIMPL(s, at, word, what) ppc_unimpl(s, at, word, what)
// Guest threads take turns (one lock); a loop that never calls the system gives its turn up here when the
// runtime's ticker has asked for it.
extern volatile int ppc_preempt_flag;
void ppc_preempt(void);
void ppc_spin(void);           // a loop that waits for the GPU: hand over to it now
#define PREEMPT() do { if (__builtin_expect(ppc_preempt_flag, 0)) ppc_preempt(); } while (0)
