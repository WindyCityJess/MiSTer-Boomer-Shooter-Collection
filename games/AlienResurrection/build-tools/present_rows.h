/* present_rows.h: one row of the PS1 display area converted to the core's RGB565, for mister/mister_main.c's
 * present_frame() (WindyCityJess, 2026-12-23, developed with the assistance of AI).
 *
 * A perf profile on the MiSTer had present_frame() at 12 % of the program while a film plays (2026-12-22): one
 * pixel at a time, three masked byte loads for a 24-bit film pixel, or a load and a look-up in a 64 KB table (twice
 * the processor's first cache) for a 15-bit one. Here a row is converted 8 pixels at a time with NEON; when the
 * picture is scaled across (the game's 368 columns to 320) or wraps around the video memory's edge, the row's
 * pixels are first collected into a small buffer, then converted the same way.
 *
 * present_row15_ref() and present_row24_ref() are the loops as they were; present_row15() and present_row24() give
 * the same values for every input (build-tools/test_present.c compares them). Without NEON they are the old loops.
 *
 *   dst   W pixels of RGB565
 *   xmap  the source column of every output column (xmap[x] = x * sw / W)
 *   ident xmap[x] == x for every x (the picture is as wide as the mode)
 */
#ifndef PRESENT_ROWS_H
#define PRESENT_ROWS_H
#include <stdint.h>

#define PRESENT_MAX_W 1024

static inline uint16_t present_rgb565(int r, int g, int b) {
    return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

/* a 15-bit row: row = the 1024 pixels of the video memory's line, dx = the display area's first column */
static inline void present_row15_ref(uint16_t *dst, const uint16_t *row, int dx, const int *xmap, int W, const uint16_t *lut) {
    for (int x = 0; x < W; x++)
        dst[x] = lut[row[(dx + xmap[x]) & 1023] & 0x7FFF];
}

/* a 24-bit row (a film): bytes = the same line as 2048 bytes, three to a pixel from byte dx * 2 */
static inline void present_row24_ref(uint16_t *dst, const uint8_t *bytes, int dx, const int *xmap, int W) {
    for (int x = 0; x < W; x++) {
        int bo = dx * 2 + xmap[x] * 3;
        dst[x] = present_rgb565(bytes[bo & 2047], bytes[(bo + 1) & 2047], bytes[(bo + 2) & 2047]);
    }
}

#if defined(__ARM_NEON) || defined(__ARM_NEON__)
#include <arm_neon.h>

/* PS1 BGR555 (red in the low bits) to RGB565, as build_lut()'s table: green's top bit repeated below it */
static inline uint16_t present_555(uint16_t p) {
    int r = p & 31, g = (p >> 5) & 31, b = (p >> 10) & 31;
    return (uint16_t)((r << 11) | (((g << 1) | (g >> 4)) << 5) | b);
}

static inline void present_row15(uint16_t *dst, const uint16_t *row, int dx, const int *xmap, int W, int ident, const uint16_t *lut) {
    uint16_t tmp[PRESENT_MAX_W];
    const uint16_t *src;
    (void)lut;
    if (W > PRESENT_MAX_W) { present_row15_ref(dst, row, dx, xmap, W, lut); return; }
    if (ident && dx >= 0 && dx + W <= 1024) {
        src = row + dx;                     /* the pixels lie next to each other */
    } else {
        for (int x = 0; x < W; x++)
            tmp[x] = row[(dx + xmap[x]) & 1023];
        src = tmp;
    }
    const uint16x8_t m31 = vdupq_n_u16(31);
    int x = 0;
    for (; x + 8 <= W; x += 8) {
        uint16x8_t p = vld1q_u16(src + x);
        uint16x8_t g5 = vandq_u16(vshrq_n_u16(p, 5), m31);
        uint16x8_t g6 = vorrq_u16(vshlq_n_u16(g5, 1), vshrq_n_u16(g5, 4));
        uint16x8_t out = vorrq_u16(vshlq_n_u16(p, 11), vshlq_n_u16(g6, 5));     /* red: the shift drops the rest */
        out = vorrq_u16(out, vandq_u16(vshrq_n_u16(p, 10), m31));
        vst1q_u16(dst + x, out);
    }
    for (; x < W; x++)
        dst[x] = present_555(src[x]);
}

static inline void present_row24(uint16_t *dst, const uint8_t *bytes, int dx, const int *xmap, int W, int ident) {
    uint8_t tmp[PRESENT_MAX_W * 3];
    const uint8_t *src;
    if (W > PRESENT_MAX_W) { present_row24_ref(dst, bytes, dx, xmap, W); return; }
    if (ident && dx >= 0 && dx * 2 + W * 3 <= 2048) {
        src = bytes + dx * 2;
    } else {
        for (int x = 0; x < W; x++) {
            int bo = dx * 2 + xmap[x] * 3;
            tmp[3 * x] = bytes[bo & 2047];
            tmp[3 * x + 1] = bytes[(bo + 1) & 2047];
            tmp[3 * x + 2] = bytes[(bo + 2) & 2047];
        }
        src = tmp;
    }
    int x = 0;
    for (; x + 8 <= W; x += 8) {
        uint8x8x3_t c = vld3_u8(src + 3 * x);               /* red, green, blue of 8 pixels */
        uint16x8_t out = vshll_n_u8(c.val[0], 8);             /* rrrrrrrr 00000000 */
        out = vsriq_n_u16(out, vshll_n_u8(c.val[1], 8), 5);   /* rrrrr gggggggg 000 */
        out = vsriq_n_u16(out, vshll_n_u8(c.val[2], 8), 11);  /* rrrrr gggggg bbbbb */
        vst1q_u16(dst + x, out);
    }
    for (; x < W; x++)
        dst[x] = present_rgb565(src[3 * x], src[3 * x + 1], src[3 * x + 2]);
}

#else   /* no NEON: the loops as they were */

static inline void present_row15(uint16_t *dst, const uint16_t *row, int dx, const int *xmap, int W, int ident, const uint16_t *lut) {
    (void)ident;
    present_row15_ref(dst, row, dx, xmap, W, lut);
}
static inline void present_row24(uint16_t *dst, const uint8_t *bytes, int dx, const int *xmap, int W, int ident) {
    (void)ident;
    present_row24_ref(dst, bytes, dx, xmap, W);
}
#endif

#endif
