// rt_texture.c: an Xbox 360 texture in guest memory as plain pixels (0xAARRGGBB), for looking at what the
// translated program draws with and, later, for showing the emulator's screen. Handles the layouts met so far:
// 16- and 32-bit colours and the block-compressed DXT1 / DXT3 / DXT5, linear or "tiled" (the console's
// 32 x 32-texel address scrambling), with the texture's byte order. The tiling arithmetic is the one documented
// in the Xenia project's texture code.
// MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
#include "rt.h"
#include <stdlib.h>

static uint32_t tiled_row(uint32_t y, uint32_t width, uint32_t log2_bpp) {
    uint32_t macro = ((y / 32) * (width / 32)) << (log2_bpp + 7);
    uint32_t micro = ((y & 6) << 2) << log2_bpp;
    return macro + ((micro & ~0xFu) << 1) + (micro & 0xF) + ((y & 8) << (3 + log2_bpp)) + ((y & 1) << 4);
}
static uint32_t tiled_column(uint32_t x, uint32_t y, uint32_t log2_bpp, uint32_t base) {
    uint32_t macro = (x / 32) << (log2_bpp + 7);
    uint32_t micro = (x & 7) << log2_bpp;
    uint32_t offset = base + (macro + ((micro & ~0xFu) << 1) + (micro & 0xF));
    return ((offset & ~0x1FFu) << 3) + ((offset & 0x1C0) << 2) + (offset & 0x3F) + ((y & 16) << 7) + (((((y & 8) >> 2) + (x >> 3)) & 3) << 6);
}

static uint32_t c565(uint16_t c) {
    uint32_t r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
    return 0xFF000000u | ((r * 255 / 31) << 16) | ((g * 255 / 63) << 8) | (b * 255 / 31);
}

// one unit (a texel, or a 4 x 4 block) of `bytes` bytes at unit position (x, y), in the byte order DXT and the
// 16-bit formats are defined in (little-endian), whatever the texture's own order
static uint32_t row_units;      // a linear texture's row length in units (its pitch), when the texture says one
static void unit(uint8_t* out, uint32_t base, uint32_t x, uint32_t y, uint32_t units_wide, uint32_t bytes, int tiled, uint32_t endian) {
    uint32_t log2 = bytes == 1 ? 0 : bytes == 2 ? 1 : bytes == 4 ? 2 : bytes == 8 ? 3 : 4;
    uint32_t aligned = (units_wide + 31) & ~31u;
    uint32_t offset = tiled ? tiled_column(x, y, log2, tiled_row(y, aligned, log2)) : (y * (row_units ? row_units : aligned) + x) * bytes;
    memcpy(out, HOSTP(base + offset), bytes);
    if (endian == 1) for (uint32_t i = 0; i + 1 < bytes; i += 2) { uint8_t t = out[i]; out[i] = out[i + 1]; out[i + 1] = t; }
    else if (endian == 2) for (uint32_t i = 0; i + 3 < bytes; i += 4) { uint8_t t = out[i]; out[i] = out[i + 3]; out[i + 3] = t; t = out[i + 1]; out[i + 1] = out[i + 2]; out[i + 2] = t; }
    else if (endian == 3) for (uint32_t i = 0; i + 3 < bytes; i += 4) { uint8_t t = out[i]; out[i] = out[i + 2]; out[i + 2] = t; t = out[i + 1]; out[i + 1] = out[i + 3]; out[i + 3] = t; }
}

// the pixels of a texture, width * height of 0xAARRGGBB; 0 when the format is not one handled here
int rt_texture_pixels(uint32_t base, uint32_t width, uint32_t height, uint32_t format, int tiled, uint32_t endian, uint32_t pitch, uint32_t* pixels) {
    uint8_t u[16];
    row_units = pitch ? (format >= 18 && format <= 20 ? pitch / 4 : pitch) : 0;
    if (format == 18 || format == 19 || format == 20) {      // DXT1, DXT3, DXT5
        uint32_t bw = (width + 3) / 4, bh = (height + 3) / 4, bytes = format == 18 ? 8 : 16;
        for (uint32_t by = 0; by < bh; by++)
            for (uint32_t bx = 0; bx < bw; bx++) {
                unit(u, base, bx, by, bw, bytes, tiled, endian);
                const uint8_t* colour = u + (bytes == 16 ? 8 : 0);
                uint16_t c0 = (uint16_t)(colour[0] | (colour[1] << 8)), c1 = (uint16_t)(colour[2] | (colour[3] << 8));
                uint32_t palette[4] = {c565(c0), c565(c1), 0, 0};
                for (int k = 0; k < 3; k++) {
                    uint32_t a = (palette[0] >> (k * 8)) & 255, b = (palette[1] >> (k * 8)) & 255;
                    if (c0 > c1 || bytes == 16) { palette[2] |= ((2 * a + b) / 3) << (k * 8); palette[3] |= ((a + 2 * b) / 3) << (k * 8); }
                    else palette[2] |= ((a + b) / 2) << (k * 8);
                }
                palette[2] |= 0xFF000000u;
                if (c0 > c1 || bytes == 16) palette[3] |= 0xFF000000u;
                uint8_t alphas[8] = {0};
                if (format == 20) {
                    alphas[0] = u[0]; alphas[1] = u[1];
                    for (int k = 2; k < 8; k++)
                        alphas[k] = alphas[0] > alphas[1] ? (uint8_t)(((8 - k) * alphas[0] + (k - 1) * alphas[1]) / 7)
                                  : k < 6 ? (uint8_t)(((6 - k) * alphas[0] + (k - 1) * alphas[1]) / 5) : (k == 6 ? 0 : 255);
                }
                uint64_t alpha_bits = 0;
                for (int k = 0; k < 6; k++) alpha_bits |= (uint64_t)u[2 + k] << (8 * k);
                for (uint32_t py = 0; py < 4; py++)
                    for (uint32_t px = 0; px < 4; px++) {
                        uint32_t x = bx * 4 + px, y = by * 4 + py, n = py * 4 + px;
                        if (x >= width || y >= height) continue;
                        uint32_t c = palette[(colour[4 + py] >> (px * 2)) & 3];
                        if (format == 19) c = (c & 0xFFFFFFu) | ((uint32_t)(((u[n / 2] >> ((n & 1) * 4)) & 15) * 17) << 24);
                        if (format == 20) c = (c & 0xFFFFFFu) | ((uint32_t)alphas[(alpha_bits >> (n * 3)) & 7] << 24);
                        pixels[y * width + x] = c;
                    }
            }
        return 1;
    }
    uint32_t bytes = format == 6 || format == 7 ? 4 : format == 2 ? 1 : format == 3 || format == 4 || format == 15 || format == 10 ? 2 : 0;
    if (!bytes) return 0;
    for (uint32_t y = 0; y < height; y++)
        for (uint32_t x = 0; x < width; x++) {
            unit(u, base, x, y, width, bytes, tiled, endian);
            uint32_t c;
            if (bytes == 4) c = (uint32_t)u[0] | ((uint32_t)u[1] << 8) | ((uint32_t)u[2] << 16) | ((uint32_t)u[3] << 24);
            else if (bytes == 1) c = 0xFF000000u | u[0] * 0x010101u;
            else {
                uint16_t v = (uint16_t)(u[0] | (u[1] << 8));
                if (format == 4) c = c565(v);
                else if (format == 15) c = ((uint32_t)((v >> 12) * 17) << 24) | ((uint32_t)(((v >> 8) & 15) * 17) << 16) | ((uint32_t)(((v >> 4) & 15) * 17) << 8) | ((v & 15) * 17u);
                else if (format == 3) c = ((v & 0x8000) ? 0xFF000000u : 0) | ((uint32_t)(((v >> 10) & 31) * 255 / 31) << 16) | ((uint32_t)(((v >> 5) & 31) * 255 / 31) << 8) | ((v & 31) * 255u / 31);
                else c = 0xFF000000u | ((uint32_t)u[1] << 16) | ((uint32_t)u[0] << 8);
            }
            pixels[y * width + x] = c;
        }
    return 1;
}

// a picture file (PPM; transparent pixels on a grey checkerboard) of a texture
void rt_texture_dump(const char* path, uint32_t base, uint32_t width, uint32_t height, uint32_t format, int tiled, uint32_t endian, uint32_t pitch) {
    uint32_t* pixels = calloc((size_t)width * height, 4);
    if (!rt_texture_pixels(base, width, height, format, tiled, endian, pitch, pixels)) { free(pixels); return; }
    FILE* f = fopen(path, "wb");
    if (f) {
        fprintf(f, "P6\n%u %u\n255\n", width, height);
        for (uint32_t y = 0; y < height; y++)
            for (uint32_t x = 0; x < width; x++) {
                uint32_t c = pixels[y * width + x], a = c >> 24, back = ((x / 8 + y / 8) & 1) ? 0x60 : 0x40;
                uint8_t rgb[3] = {(uint8_t)((((c >> 16) & 255) * a + back * (255 - a)) / 255), (uint8_t)((((c >> 8) & 255) * a + back * (255 - a)) / 255),
                                  (uint8_t)(((c & 255) * a + back * (255 - a)) / 255)};
                fwrite(rgb, 1, 3, f);
            }
        fclose(f);
    }
    free(pixels);
}
