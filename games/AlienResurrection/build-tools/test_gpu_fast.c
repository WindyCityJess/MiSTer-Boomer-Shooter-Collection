/*
 * test_gpu_fast.c: the MiSTer rasterizer (mister/gpu_fast.c) against the port's reference (src/hw/gpu_sw.c) on
 * random triangles and rectangles with random GPU state (WindyCityJess, 2026-12-12, developed with the
 * assistance of AI). Built and run on the PC by build-tools/test_gpu_fast.sh.
 *   test_gpu_fast [count] [seed]   -> exit 0 when every primitive gives the same VRAM
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gpu.h"
#include "psx.h"

uint16_t g_vram[VRAM_W * VRAM_H];
const GpuBackend *g_gpu_backend = &g_gpu_sw;
int g_log_level = LOG_INFO;
void log_msg(int level, const char *sys, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    fprintf(stderr, "[%s] ", sys);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
}
extern GpuBackend g_gpu_fast;
void gpu_fast_install(void);

static uint32_t st = 12345;
static uint32_t rnd(void) { st = st * 1664525u + 1013904223u; return st >> 8; }
static int rr(int lo, int hi) { return lo + (int)(rnd() % (uint32_t)(hi - lo + 1)); }

static uint16_t before[VRAM_W * VRAM_H], ref[VRAM_W * VRAM_H];

int main(int argc, char **argv) {
    long n = argc > 1 ? atol(argv[1]) : 200000;
    st = argc > 2 ? (uint32_t)atol(argv[2]) : 12345;
    gpu_fast_install();
    for (int i = 0; i < VRAM_W * VRAM_H; i++)
        g_vram[i] = (uint16_t)rnd();
    long bad = 0, badpx = 0;
    for (long k = 0; k < n; k++) {
        GpuState s;
        memset(&s, 0, sizeof s);
        s.dither = rnd() & 1;
        s.check_mask = (rnd() & 7) == 0;
        s.set_mask = (rnd() & 7) == 0;
        s.tw_mask_x = (rnd() & 3) ? 0 : (uint8_t)rr(0, 31);
        s.tw_mask_y = (rnd() & 3) ? 0 : (uint8_t)rr(0, 31);
        s.tw_off_x = (uint8_t)rr(0, 31);
        s.tw_off_y = (uint8_t)rr(0, 31);
        s.area_x1 = rr(0, 400), s.area_y1 = rr(0, 300);
        s.area_x2 = s.area_x1 + rr(0, 500), s.area_y2 = s.area_y1 + rr(0, 260);
        if (s.area_x2 > 1023) s.area_x2 = 1023;
        if (s.area_y2 > 511) s.area_y2 = 511;
        s.tpage = (uint16_t)rnd();
        s.rect_flip_x = (rnd() & 7) == 0;
        s.rect_flip_y = (rnd() & 7) == 0;
        uint32_t flags = rnd() & (PRIM_SHADED | PRIM_TEXTURED | PRIM_SEMI | PRIM_RAW);
        uint16_t clut = (uint16_t)rnd(), tpage = (uint16_t)rnd();
        memcpy(before, g_vram, sizeof g_vram);
        bool tri = rnd() % 4 != 0;
        GVtx v[3];
        memset(v, 0, sizeof v);
        int span = (rnd() & 3) == 0 ? 1023 : (rnd() & 1) ? 300 : 40;
        int cx = rr(-100, 900), cy = rr(-100, 500);
        for (int i = 0; i < 3; i++) {
            v[i].x = cx + rr(-span, span);
            v[i].y = cy + rr(-span / 2, span / 2);
            v[i].r = (uint8_t)rnd(), v[i].g = (uint8_t)rnd(), v[i].b = (uint8_t)rnd();
            v[i].u = (uint8_t)rnd(), v[i].v = (uint8_t)rnd();
        }
        int w = rr(1, 256), h = rr(1, 256);
        if (tri)
            g_gpu_sw.triangle(&s, v, flags, clut, tpage);
        else
            g_gpu_sw.rect(&s, v, w, h, flags, clut);
        memcpy(ref, g_vram, sizeof g_vram);
        memcpy(g_vram, before, sizeof g_vram);
        if (tri)
            g_gpu_fast.triangle(&s, v, flags, clut, tpage);
        else
            g_gpu_fast.rect(&s, v, w, h, flags, clut);
        long d = 0;
        for (int i = 0; i < VRAM_W * VRAM_H; i++)
            d += g_vram[i] != ref[i];
        if (d) {
            bad++, badpx += d;
            if (bad <= 10)
                printf("#%ld %s flags %x differs in %ld pixels: (%d,%d) (%d,%d) (%d,%d) w %d h %d\n", k,
                       tri ? "triangle" : "rect", flags, d, v[0].x, v[0].y, v[1].x, v[1].y, v[2].x, v[2].y, w, h);
        }
    }
    printf("%ld primitives, %ld differ (%ld pixels)\n", n, bad, badpx);
    return bad != 0;
}
