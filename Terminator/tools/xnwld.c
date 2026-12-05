/* xnwld: the WLD heightmaps of The Terminator: Future Shock and SkyNET on the PC (WindyCityJess, written with AI
 * assistance, 2026-12-04). Phase 1 of the MiSTer port. The format follows nautilusbits/skynet-godot (GPL-3.0),
 * godot_project/scripts/loaders/wld_terrain.gd: +4 u32 chunks across, +8 u32 chunks down (2 x 2), +0x90 u32 chunk
 * offsets; a chunk is a 22-byte header and four 128 x 128 layers: 0 the heights (bits 0..6 an index into the
 * 128-entry height curve, bit 7 "the cell is not planar"), 1 the decorations (byte >> 2 = the spawn id), 2 the
 * materials (byte & 0x3f, remapped and blended by the game), 3 unknown. The grid is 256 x 256 cells of 256 world
 * units; column = (x >> 8) & 255, row = ((65536 - z) >> 8) & 255 (row 0 = north).
 *
 *   xnwld info <WLD.NNN>                 the chunks, the height range, the materials used
 *   xnwld pgm <WLD.NNN> <out.pgm>        the 256 x 256 heights as an 8-bit PGM (the curve's value / 32)
 *   xnwld layer <WLD.NNN> <n> <out.pgm>  layer n (0..3) raw bytes as a PGM
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

static const int HEIGHT_CURVE[128] = {
    0, 40, 40, 40, 80, 80, 80, 120, 120, 120, 160, 160, 160, 200, 200, 200, 240, 240, 240, 280,
    280, 320, 320, 320, 360, 360, 400, 400, 400, 440, 440, 480, 480, 480, 520, 520, 560, 560, 600, 600,
    600, 640, 640, 680, 680, 720, 720, 760, 760, 800, 800, 840, 840, 880, 880, 920, 920, 960, 1000, 1000,
    1040, 1040, 1080, 1120, 1120, 1160, 1160, 1200, 1240, 1240, 1280, 1320, 1320, 1360, 1400, 1440, 1440, 1480, 1520, 1560,
    1600, 1600, 1640, 1680, 1720, 1760, 1800, 1840, 1880, 1920, 1960, 2000, 2040, 2080, 2120, 2200, 2240, 2280, 2320, 2400,
    2440, 2520, 2560, 2640, 2680, 2760, 2840, 2920, 3000, 3080, 3160, 3240, 3360, 3440, 3560, 3680, 3800, 3960, 4080, 4280,
    4440, 4680, 4920, 5200, 5560, 6040, 6680, 7760 };

static unsigned u32(const uint8_t *b) { return b[0] | (b[1] << 8) | (b[2] << 16) | ((unsigned)b[3] << 24); }

int main(int argc, char **argv) {
    FILE *f; long size; uint8_t *b, *grid[4]; unsigned cx, cy, nx, ny, i, layer = 0; int minh = 1 << 30, maxh = -1; unsigned mats[64] = {0};
    const char *cmd, *out = NULL;
    if (argc < 3) { fprintf(stderr, "usage: xnwld info <WLD> | pgm <WLD> <out.pgm> | layer <WLD> <n> <out.pgm>\n"); return 2; }
    cmd = argv[1];
    f = fopen(argv[2], "rb"); if (!f) { perror(argv[2]); return 1; }
    fseek(f, 0, SEEK_END); size = ftell(f); fseek(f, 0, SEEK_SET);
    b = malloc(size); if (fread(b, 1, size, f) != (size_t)size) return 1; fclose(f);
    if (size < 0x90 + 16) { fprintf(stderr, "too small\n"); return 1; }
    nx = u32(b + 4); ny = u32(b + 8);
    if (nx == 0 || ny == 0 || nx * 128 > 1024 || ny * 128 > 1024) { fprintf(stderr, "bad chunk counts %u x %u\n", nx, ny); return 1; }
    for (i = 0; i < 4; i++) grid[i] = calloc((size_t)nx * 128 * ny * 128, 1);
    printf("%s: %u x %u chunks of 128 x 128 cells (%u x %u cells)\n", argv[2], nx, ny, nx * 128, ny * 128);
    for (cy = 0; cy < ny; cy++) for (cx = 0; cx < nx; cx++) {
        unsigned off = u32(b + 0x90 + (cy * nx + cx) * 4), L, r;
        printf("  chunk %u,%u at 0x%x\n", cx, cy, off);
        if (off + 22 + 4 * 16384 > (unsigned)size) { printf("    past the end of the file\n"); continue; }
        for (L = 0; L < 4; L++) for (r = 0; r < 128; r++)
            memcpy(grid[L] + (size_t)(cy * 128 + r) * (nx * 128) + cx * 128, b + off + 22 + L * 16384 + r * 128, 128);
    }
    for (i = 0; i < (size_t)nx * 128 * ny * 128; i++) {
        int h = HEIGHT_CURVE[grid[0][i] & 0x7f];
        if (h < minh) minh = h; if (h > maxh) maxh = h;
        mats[grid[2][i] & 0x3f]++;
    }
    printf("  heights %d..%d (curve units); materials used:", minh, maxh);
    for (i = 0; i < 64; i++) if (mats[i]) printf(" %u(x%u)", i, mats[i]);
    printf("\n");
    if (!strcmp(cmd, "pgm") && argc >= 4) { out = argv[3]; layer = 99; }
    else if (!strcmp(cmd, "layer") && argc >= 5) { layer = atoi(argv[3]) & 3; out = argv[4]; }
    if (out) {
        FILE *o = fopen(out, "wb"); unsigned w = nx * 128, h = ny * 128;
        if (!o) { perror(out); return 1; }
        fprintf(o, "P5\n%u %u\n255\n", w, h);
        for (i = 0; i < (size_t)w * h; i++) {
            int v = layer == 99 ? HEIGHT_CURVE[grid[0][i] & 0x7f] / 32 : grid[layer][i];
            fputc(v > 255 ? 255 : v, o);
        }
        fclose(o); printf("  -> %s\n", out);
    }
    return 0;
}
