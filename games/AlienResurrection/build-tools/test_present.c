/* test_present.c: present_rows.h's NEON row conversions against the loops as they were (WindyCityJess, 2026-12-23,
 * developed with the assistance of AI). Random video memory lines; every mode width (320, 640) with every picture
 * width the game and its films use and some odd ones, the display area's first column anywhere (so the row also
 * wraps around the line's end): the same RGB565 values, or the first difference is printed. Then the time of each
 * for the game's case (368 columns to 320) and a film's (320 to 320, 24 bits).
 * Build and run: build-tools/test_present.sh (needs NEON: the MiSTer, or qemu-arm). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "present_rows.h"

static uint16_t lut[32768];
static uint32_t rng = 0x12345678u;
static uint32_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

int main(void) {
    static uint16_t line[1024 + 8];
    static uint16_t a[PRESENT_MAX_W + 16], b[PRESENT_MAX_W + 16];
    static int xmap[PRESENT_MAX_W];
    static const int modes[] = {320, 640, 317, 8, 7, 1};
    static const int widths[] = {256, 320, 368, 384, 512, 640, 1024, 319, 1};
    long rows = 0, bad = 0;
    for (int p = 0; p < 32768; p++) {
        int r = p & 31, g = (p >> 5) & 31, bl = (p >> 10) & 31;
        lut[p] = (uint16_t)((r << 11) | (((g << 1) | (g >> 4)) << 5) | bl);
    }
    for (int round = 0; round < 400; round++) {
        for (int i = 0; i < 1024; i++) line[i] = (uint16_t)rnd();
        for (unsigned m = 0; m < sizeof modes / sizeof modes[0]; m++)
            for (unsigned w = 0; w < sizeof widths / sizeof widths[0]; w++) {
                int W = modes[m], sw = widths[w];
                for (int x = 0; x < W; x++) xmap[x] = x * sw / W;
                int ident = sw == W;
                for (int k = 0; k < 6; k++) {
                    int dx = k == 0 ? 0 : k == 1 ? 1023 : k == 2 ? 1024 - W : (int)(rnd() & 1023);
                    for (int bits = 15; bits <= 24; bits += 9) {
                        memset(a, 0xA5, sizeof a); memset(b, 0xA5, sizeof b);   /* the guard past W must stay */
                        if (bits == 15) {
                            present_row15_ref(a, line, dx, xmap, W, lut);
                            present_row15(b, line, dx, xmap, W, ident, lut);
                        } else {
                            present_row24_ref(a, (const uint8_t *)line, dx, xmap, W);
                            present_row24(b, (const uint8_t *)line, dx, xmap, W, ident);
                        }
                        rows++;
                        if (memcmp(a, b, sizeof a)) {
                            if (bad++ < 5) {
                                int x = 0;
                                while (x < PRESENT_MAX_W + 16 && a[x] == b[x]) x++;
                                printf("DIFFERENT: %d bits, mode %d, picture %d, first column %d: pixel %d is %04x, was %04x\n",
                                       bits, W, sw, dx, x, b[x], a[x]);
                            }
                        }
                    }
                }
            }
    }
    printf("%ld rows compared, %ld differ\n", rows, bad);

    /* the time: 240 rows a frame */
    static const struct { const char *what; int bits, W, sw; } cases[] = {
        {"game, 15 bits, 368 columns to 320", 15, 320, 368}, {"game, 15 bits, 320 to 320", 15, 320, 320},
        {"film, 24 bits, 320 to 320", 24, 320, 320}, {"film, 24 bits, 368 to 320", 24, 320, 368},
        {"15 bits, 640 to 640", 15, 640, 640}};
    for (unsigned c = 0; c < sizeof cases / sizeof cases[0]; c++) {
        int W = cases[c].W, sw = cases[c].sw, ident = sw == W;
        for (int x = 0; x < W; x++) xmap[x] = x * sw / W;
        double t[2];
        unsigned sum = 0;
        for (int v = 0; v < 2; v++) {
            double t0 = now();
            for (int n = 0; n < 240 * 300; n++) {
                int dx = n & 63;
                if (cases[c].bits == 15) {
                    if (v) present_row15(a, line, dx, xmap, W, ident, lut); else present_row15_ref(a, line, dx, xmap, W, lut);
                } else {
                    if (v) present_row24(a, (const uint8_t *)line, dx, xmap, W, ident); else present_row24_ref(a, (const uint8_t *)line, dx, xmap, W);
                }
                sum += a[n % W];
            }
            t[v] = (now() - t0) / 300 * 1000;
        }
        printf("%-36s %6.3f ms a frame as it was, %6.3f ms now (%.1fx)  [%u]\n", cases[c].what, t[0], t[1], t[0] / t[1], sum);
    }
    return bad ? 1 : 0;
}
