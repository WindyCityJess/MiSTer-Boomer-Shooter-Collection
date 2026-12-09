// 32-bit unsigned division on the Cortex-A9 (no divide instruction):
// libgcc's __udivsi3 against a VFP double divide with an exact fix-up.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }

static inline uint32_t div_soft(uint32_t n, uint32_t d) { return n / d; }

static inline uint32_t div_vfp(uint32_t n, uint32_t d)
{
    uint32_t q = (uint32_t)((double)n / (double)d);
    uint32_t r = n - q * d;             // wraps when q is one too big
    if ((int32_t)r < 0) q--;
    else if (r >= d) q++;
    return q;
}

// a 64/32 divide with a 64-bit numerator that fits 53 bits, as scale() makes
static inline uint32_t div64_vfp(uint64_t n, uint32_t d)
{
    double dq = (double)n / (double)d;
    uint32_t q = (uint32_t)dq;
    int64_t r = (int64_t)(n - (uint64_t)q * d);
    if (r < 0) q--;
    else if ((uint64_t)r >= d) q++;
    return q;
}

int main(void)
{
    enum { N = 1 << 20 };
    uint32_t *a = malloc(N * 4), *b = malloc(N * 4);
    uint64_t *c = malloc(N * 8);
    srand(1);
    for (int i = 0; i < N; i++)
    {
        a[i] = ((uint32_t)rand() << 8) ^ rand();
        b[i] = 16384 + (rand() & 0xfffff);        // divisors past the divide table
        c[i] = ((uint64_t)(rand() & 0xfffff) << 24) ^ rand();
    }
    uint32_t sink = 0;
    double t0 = now();
    for (int i = 0; i < N; i++) sink += div_soft(a[i], b[i]);
    double t1 = now();
    for (int i = 0; i < N; i++) sink += div_vfp(a[i], b[i]);
    double t2 = now();
    for (int i = 0; i < N; i++) sink += (uint32_t)(c[i] / b[i]);
    double t3 = now();
    for (int i = 0; i < N; i++) sink += div64_vfp(c[i], b[i]);
    double t4 = now();
    int bad = 0;
    for (int i = 0; i < N; i++) bad += div_soft(a[i], b[i]) != div_vfp(a[i], b[i]);
    for (int i = 0; i < N; i++) bad += (uint32_t)(c[i] / b[i]) != div64_vfp(c[i], b[i]);
    printf("32/32: libgcc %.1f ns, vfp %.1f ns; 64/32: libgcc %.1f ns, vfp %.1f ns; mismatches %d (sink %u)\n",
           (t1 - t0) * 1e6 / N, (t2 - t1) * 1e6 / N, (t3 - t2) * 1e6 / N, (t4 - t3) * 1e6 / N, bad, sink);
    return 0;
}
