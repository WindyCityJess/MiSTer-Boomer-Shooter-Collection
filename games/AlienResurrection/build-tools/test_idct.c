/* test_idct.c: mdec_idct_neon.h against the original inverse DCT of AlienReRecomp's src/hw/mdec.c (copied
 * below, with the scale table as an argument): the same output for every block tried, and the time of each.
 * Blocks: random within the decoder's range (-1024..1023), sparse ones as a film has them (a few coefficients),
 * the extremes; scale tables: the PlayStation's own, random ones and the extremes of int16.
 * It needs NEON, so it runs on the MiSTer (or under qemu-arm): build-tools/test_idct.sh builds it.
 * WindyCityJess, 2026-12-22. Developed with the assistance of AI. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "mdec_idct_neon.h"

static void idct_original(int16_t blk[64], const int16_t scale[64]) {
    int32_t tmp[64];
    int16_t *src = blk;
    for (int x = 0; x < 8; x++)
        for (int y = 0; y < 8; y++) {
            int32_t sum = 0;
            for (int z = 0; z < 8; z++)
                sum += src[y + z * 8] * (scale[x + z * 8] / 8);
            tmp[x + y * 8] = (sum + 0xFFF) >> 13;
        }
    for (int x = 0; x < 8; x++)
        for (int y = 0; y < 8; y++) {
            int32_t sum = 0;
            for (int z = 0; z < 8; z++)
                sum += tmp[y + z * 8] * (scale[x + z * 8] / 8);
            int32_t v = (sum + 0xFFF) >> 13;
            blk[x + y * 8] = (int16_t)(v < -32768 ? -32768 : (v > 32767 ? 32767 : v));
        }
}

/* the PlayStation's scale table as games load it (the BIOS's, also in every MDEC description) */
static const int16_t k_scale[64] = {
    0x5A82, 0x5A82, 0x5A82, 0x5A82, 0x5A82, 0x5A82, 0x5A82, 0x5A82,
    0x7D8A, 0x6A6D, 0x471C, 0x18F8, (int16_t)0xE707, (int16_t)0xB8E3, (int16_t)0x9592, (int16_t)0x8275,
    0x7641, 0x30FB, (int16_t)0xCF04, (int16_t)0x89BE, (int16_t)0x89BE, (int16_t)0xCF04, 0x30FB, 0x7641,
    0x6A6D, (int16_t)0xE707, (int16_t)0x8275, (int16_t)0xB8E3, 0x471C, 0x7D8A, 0x18F8, (int16_t)0x9592,
    0x5A82, (int16_t)0xA57D, (int16_t)0xA57D, 0x5A82, 0x5A82, (int16_t)0xA57D, (int16_t)0xA57D, 0x5A82,
    0x471C, (int16_t)0x8275, 0x18F8, 0x6A6D, (int16_t)0x9592, (int16_t)0xE707, 0x7D8A, (int16_t)0xB8E3,
    0x30FB, (int16_t)0x89BE, 0x7641, (int16_t)0xCF04, (int16_t)0xCF04, 0x7641, (int16_t)0x89BE, 0x30FB,
    0x18F8, (int16_t)0xB8E3, 0x6A6D, (int16_t)0x8275, 0x7D8A, (int16_t)0x9592, 0x471C, (int16_t)0xE707,
};

static uint32_t rng = 0x12345678u;
static uint32_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

int main(void) {
    int16_t scale[64], blk[64], a[64], b[64];
    unsigned long tried = 0, bad = 0;
    for (int table = 0; table < 40; table++) {
        for (int i = 0; i < 64; i++)
            scale[i] = table == 0 ? k_scale[i] : table == 1 ? 32767 : table == 2 ? -32768 : table == 3 ? (int16_t)-1
                     : table == 4 ? (int16_t)((i & 1) ? 32767 : -32768) : (int16_t)rnd();
        for (int n = 0; n < 50000; n++) {
            const int kind = n % 5;
            for (int i = 0; i < 64; i++)
                blk[i] = kind == 0 ? (int16_t)((int)(rnd() % 2048) - 1024)                       /* dense, the full range */
                       : kind == 1 ? (int16_t)((rnd() % 8) ? 0 : (int)(rnd() % 2048) - 1024)      /* sparse, as a film */
                       : kind == 2 ? (int16_t)((rnd() & 1) ? 1023 : -1024)                        /* the extremes */
                       : kind == 3 ? (int16_t)(i == (n / 5) % 64 ? ((n & 8) ? 1023 : -1024) : 0)  /* one coefficient */
                       : (int16_t)((int)(rnd() % 64) - 32);                                       /* small values */
            memcpy(a, blk, sizeof a); memcpy(b, blk, sizeof b);
            idct_original(a, scale);
            mdec_idct_neon(b, scale);
            tried++;
            if (memcmp(a, b, sizeof a)) {
                if (bad++ < 3) printf("differs: table %d block %d\n", table, n);
            }
        }
    }
    /* the time of each on film-like blocks with the PlayStation's table */
    static int16_t set[2000][64];
    for (int n = 0; n < 2000; n++) for (int i = 0; i < 64; i++) set[n][i] = (int16_t)((rnd() % 8) ? 0 : (int)(rnd() % 2048) - 1024);
    volatile int sink = 0;
    double t0 = now();
    for (int r = 0; r < 50; r++) for (int n = 0; n < 2000; n++) { memcpy(a, set[n], sizeof a); idct_original(a, k_scale); sink += a[r & 63]; }
    double t1 = now();
    for (int r = 0; r < 50; r++) for (int n = 0; n < 2000; n++) { memcpy(b, set[n], sizeof b); mdec_idct_neon(b, k_scale); sink += b[r & 63]; }
    double t2 = now();
    printf("%lu blocks tried, %lu differ\n", tried, bad);
    printf("100000 blocks: original %.3f s (%.2f us a block), NEON %.3f s (%.2f us a block), %.1f times as fast\n",
           t1 - t0, (t1 - t0) * 10, t2 - t1, (t2 - t1) * 10, (t1 - t0) / (t2 - t1));
    return bad ? 1 : 0;
}
