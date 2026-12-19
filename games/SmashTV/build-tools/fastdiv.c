// 64-bit division for the MiSTer's ARM (Cortex-A9: no divide instruction), in the place of libgcc's __udivmoddi4
// and __divmoddi4, which work the quotient out bit by bit. Smash T.V.'s recompiled board keeps its time in
// picoseconds and attoseconds and divides 64-bit numbers thousands of times a frame: a tenth to a seventh of the
// whole program's time went there (profile on the SS1, 2026-12-18).
//
// The quotient is estimated with the FPU's double division (a little low, never high), the remainder corrected with
// integer arithmetic, and the estimate repeated on what is left: exact for every input.
// Test on a PC: cc -DFASTDIV_TEST -O2 fastdiv.c -o fastdiv_test && ./fastdiv_test
// WindyCityJess 2026-12-18. Developed with the assistance of AI.
#include <stdint.h>

#ifdef FASTDIV_TEST
#define UDIVMOD fast_udivmoddi4
#define DIVMOD fast_divmoddi4
#else
#define UDIVMOD __udivmoddi4
#define DIVMOD __divmoddi4
#endif

static inline double u64_to_double(uint64_t v) {
    return (double)(uint32_t)(v >> 32) * 4294967296.0 + (double)(uint32_t)v;
}

// floor(x) for 0 <= x < 2^64, without the library's double-to-long conversion
static inline uint64_t double_to_u64(double x) {
    uint32_t hi = (uint32_t)(x * (1.0 / 4294967296.0));
    double rest = x - (double)hi * 4294967296.0;
    if (rest < 0) { --hi; rest += 4294967296.0; }
    if (rest >= 4294967296.0) { ++hi; rest -= 4294967296.0; }
    return ((uint64_t)hi << 32) | (uint32_t)rest;
}

#ifdef FASTDIV_STATS
// -DFASTDIV_STATS: counts the divisions by divisor and prints the list when the program ends (which constants the
// program divides by most, to find the code that does)
#include <stdio.h>
static struct { uint64_t d; unsigned long n; } stats[64];
static void __attribute__((destructor)) stats_print(void) {
    for (int i = 0; i < 64 && stats[i].n; ++i) fprintf(stderr, "fastdiv: %12lu divisions by %llu\n", stats[i].n, (unsigned long long)stats[i].d);
}
static void stats_count(uint64_t d) {
    for (int i = 0; i < 64; ++i) {
        if (stats[i].n && stats[i].d != d) continue;
        stats[i].d = d; ++stats[i].n; return;
    }
}
#endif

uint64_t UDIVMOD(uint64_t n, uint64_t d, uint64_t* rem) {
#ifdef FASTDIV_STATS
    stats_count(d);
#endif
    if (d == 0) { if (rem) *rem = 0; return 0; }
    if (n < d) { if (rem) *rem = n; return 0; }
    if (((n | d) >> 32) == 0) {
        const uint32_t q = (uint32_t)n / (uint32_t)d;
        if (rem) *rem = (uint32_t)n - q * (uint32_t)d;
        return q;
    }
    const double fd = u64_to_double(d);
    const double low = 1.0 - 1.0 / 281474976710656.0;      // 1 - 2^-48: the estimate is never too high
    uint64_t q = 0, r = n;
    for (int pass = 0; pass < 3 && r >= d; ++pass) {
        const uint64_t e = double_to_u64(u64_to_double(r) / fd * low);
        if (e == 0) break;
        q += e;
        r -= e * d;
    }
    while (r >= d) { r -= d; ++q; }
    if (rem) *rem = r;
    return q;
}

int64_t DIVMOD(int64_t n, int64_t d, int64_t* rem) {
    const uint64_t un = n < 0 ? 0 - (uint64_t)n : (uint64_t)n, ud = d < 0 ? 0 - (uint64_t)d : (uint64_t)d;
    uint64_t r;
    const uint64_t q = UDIVMOD(un, ud, &r);
    if (rem) *rem = n < 0 ? (int64_t)(0 - r) : (int64_t)r;
    return (n < 0) != (d < 0) ? (int64_t)(0 - q) : (int64_t)q;
}

#ifdef FASTDIV_TEST
#include <stdio.h>
#include <stdlib.h>
static uint64_t rnd(void) {
    static uint64_t s = 88172645463325252ull;
    s ^= s << 13; s ^= s >> 7; s ^= s << 17;
    return s;
}
int main(void) {
    static const uint64_t fixed[] = {1, 2, 3, 0xffffffffull, 0x100000000ull, 1000000000ull, 1000000000000ull,
                                     1000000000000000000ull, 200000, 500000000000ull, 2000000, 5000000, 127000000,
                                     0x7fffffffffffffffull, 0x8000000000000000ull, 0xffffffffffffffffull};
    const int nf = (int)(sizeof fixed / sizeof fixed[0]);
    long bad = 0, count = 0;
    for (long i = 0; i < 40000000; ++i) {
        uint64_t n = rnd() >> (rnd() & 63), d = rnd() >> (rnd() & 63);
        if (i % 3 == 0) d = fixed[rnd() % nf];
        if (i % 7 == 0) n = fixed[rnd() % nf] * (rnd() & 0xffff) + (rnd() & 3) - 1;
        if (d == 0) d = 1;
        uint64_t r;
        const uint64_t q = fast_udivmoddi4(n, d, &r);
        if (q != n / d || r != n % d) { if (bad++ < 5) printf("BAD %llu / %llu\n", (unsigned long long)n, (unsigned long long)d); }
        const int64_t sn = (int64_t)n, sd = (int64_t)d;
        if (!(sn == INT64_MIN && sd == -1)) {
            int64_t sr;
            const int64_t sq = fast_divmoddi4(sn, sd, &sr);
            if (sq != sn / sd || sr != sn % sd) { if (bad++ < 5) printf("BAD signed %lld / %lld\n", (long long)sn, (long long)sd); }
        }
        ++count;
    }
    printf("%ld divisions, %ld wrong\n", count, bad);
    return bad != 0;
}
#endif
