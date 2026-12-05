/* xntex: the TEXTURE.NNN banks of The Terminator: Future Shock and SkyNET on the PC (WindyCityJess, written with AI
 * assistance, 2026-12-04). Phase 1 of the MiSTer port. The format follows nautilusbits/skynet-godot (GPL-3.0),
 * godot_project/scripts/loaders/texture_nnn.gd: a bank is a u16 record count, a 16-byte name, and from offset 28
 * a 20-byte outer record per entry whose first u32 is the offset of a 28-byte descriptor (+4 u16 width, +6 u16
 * height, +14 u32 pixel offset relative to the descriptor, +18 u16 row gap, +20 u16 depth = frames). Row gap != 0:
 * a wall, rows at stride width + gap. Row gap 0: a sprite, a u32 frame offset table of `depth` entries, each frame
 * u16 w, u16 h then either h * (w + 2) bytes (a 2-byte prefix and w pixels a row) or rows of (transparent run,
 * opaque run, opaque pixels...) pairs. A descriptor offset of 0 is a solid colour (TEXTURE.000/001): the palette
 * index is the byte before the outer record. The palette (SKYNET.COL etc.): 768 bytes of RGB, 6-bit (<= 63) or
 * 8-bit, with an optional 8-byte header.
 *
 *   xntex info <TEXTURE.NNN>                       the records: width, height, frames, layout
 *   xntex bmp <TEXTURE.NNN> <palette.COL> <out dir>  every record's first frame as a 24-bit BMP (index 0 = magenta)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/stat.h>

static uint8_t *slurp(const char *path, size_t *n) {
    FILE *f = fopen(path, "rb"); uint8_t *d; long sz;
    if (!f) { perror(path); return NULL; }
    fseek(f, 0, SEEK_END); sz = ftell(f); fseek(f, 0, SEEK_SET);
    d = malloc(sz + 1); if (fread(d, 1, sz, f) != (size_t)sz) { free(d); fclose(f); return NULL; }
    fclose(f); *n = sz; return d;
}
static unsigned u16(const uint8_t *b) { return b[0] | (b[1] << 8); }
static unsigned u32(const uint8_t *b) { return b[0] | (b[1] << 8) | (b[2] << 16) | ((unsigned)b[3] << 24); }

typedef struct { int w, h, frames, solid; uint8_t *px; const char *layout; } rec_t;

/* the sparse sprite rows: (transparent, opaque, pixels...) pairs a row; index 0 where nothing is drawn */
static int decode_sparse(const uint8_t *s, size_t size, int w, int h, uint8_t *dst) {
    const uint8_t *end = s + size; int y;
    memset(dst, 0, (size_t)w * h);
    for (y = 0; y < h; y++) {
        int x = 0;
        while (x < w) {
            int trans, opaque, n;
            if (s + 2 > end) return 0;
            trans = s[0]; opaque = s[1]; s += 2;
            x += trans;
            if (s + opaque > end) return 0;
            n = opaque; if (x + n > w) n = w - x;
            if (n > 0 && x < w) memcpy(dst + (size_t)y * w + x, s, n);
            s += opaque; x += opaque;
        }
    }
    return 1;
}

static int parse_record(const uint8_t *b, size_t n, int ro, rec_t *r) {
    unsigned desc = u32(b + ro);
    memset(r, 0, sizeof *r);
    if (desc == 0) { r->w = r->h = 1; r->frames = 1; r->solid = b[ro - 1]; r->layout = "solid"; r->px = malloc(1); r->px[0] = b[ro - 1]; return 1; }
    if (desc + 28 > n) return 0;
    {
        int w = u16(b + desc + 4), h = u16(b + desc + 6);
        unsigned pix = desc + u32(b + desc + 14);
        int gap = u16(b + desc + 18), depth = u16(b + desc + 20);
        if (w == 0 || h == 0 || w > 1024 || h > 1024) return 0;
        r->frames = depth;
        if (gap == 0 && w == 256 && pix + (size_t)w * h <= n) {   /* a 256-wide wall looks like a sprite */
            unsigned f0 = u32(b + pix);
            if (depth < 1 || f0 < (unsigned)depth * 4 || pix + f0 + 4 > n || u16(b + pix + f0) != (unsigned)w) gap = -1;
        }
        if (gap != 0) {
            int stride = w + (gap > 0 ? gap : 0), y;
            size_t span = (size_t)(h - 1) * stride + w;
            if (pix + span > n) { stride = w; span = (size_t)w * h; if (pix + span > n) return 0; }
            r->w = w; r->h = h; r->layout = gap > 0 ? "wall" : "wall256"; r->px = malloc((size_t)w * h);
            for (y = 0; y < h; y++) memcpy(r->px + (size_t)y * w, b + pix + (size_t)y * stride, w);
            return 1;
        } else {
            unsigned f0, f1, fs, data, dsize; int fw, fh, y;
            if (depth < 1 || pix + (unsigned)depth * 4 + 4 > n) return 0;
            f0 = u32(b + pix);
            f1 = depth >= 2 ? u32(b + pix + 4) : (unsigned)(n - pix);
            if (f0 < (unsigned)depth * 4 || f1 <= f0 || pix + f1 > n) return 0;
            fs = pix + f0; if (fs + 4 > n) return 0;
            fw = u16(b + fs); fh = u16(b + fs + 2);
            if (fw == 0 || fh == 0 || fw > 1024 || fh > 1024) return 0;
            data = fs + 4; dsize = (pix + f1) - data;
            if (data + dsize > n || (int)dsize <= 0) return 0;
            r->w = fw; r->h = fh; r->px = malloc((size_t)fw * fh);
            if (dsize == (unsigned)fh * (fw + 2)) {
                r->layout = "sprite-raw";
                for (y = 0; y < fh; y++) memcpy(r->px + (size_t)y * fw, b + data + (size_t)y * (fw + 2) + 2, fw);
            } else {
                r->layout = "sprite-rle";
                if (!decode_sparse(b + data, dsize, fw, fh, r->px)) { free(r->px); r->px = NULL; return 0; }
            }
            return 1;
        }
    }
}

static int load_palette(const char *path, uint8_t pal[768]) {
    size_t n; uint8_t *d = slurp(path, &n); int i, mx = 0;
    if (!d || n < 768) { free(d); return 0; }
    memcpy(pal, d + (n - 768), 768); free(d);
    for (i = 0; i < 768; i++) if (pal[i] > mx) mx = pal[i];
    if (mx <= 63) for (i = 0; i < 768; i++) pal[i] = (pal[i] << 2) | (pal[i] >> 4);
    return 1;
}

static void write_bmp(const char *path, const rec_t *r, const uint8_t pal[768]) {
    FILE *o = fopen(path, "wb"); int rowbytes = (r->w * 3 + 3) & ~3, y, x;
    uint32_t size = 54 + (uint32_t)rowbytes * r->h; uint8_t hdr[54] = {0};
    if (!o) { perror(path); return; }
    hdr[0] = 'B'; hdr[1] = 'M'; memcpy(hdr + 2, &size, 4); hdr[10] = 54; hdr[14] = 40;
    memcpy(hdr + 18, &r->w, 4); memcpy(hdr + 22, &r->h, 4); hdr[26] = 1; hdr[28] = 24;
    fwrite(hdr, 1, 54, o);
    for (y = r->h - 1; y >= 0; y--) {
        uint8_t row[1024 * 3 + 4]; memset(row, 0, sizeof row);
        for (x = 0; x < r->w; x++) {
            int i = r->px[(size_t)y * r->w + x];
            if (i == 0 && strncmp(r->layout, "sprite", 6) == 0) { row[x * 3] = 255; row[x * 3 + 1] = 0; row[x * 3 + 2] = 255; }
            else { row[x * 3] = pal[i * 3 + 2]; row[x * 3 + 1] = pal[i * 3 + 1]; row[x * 3 + 2] = pal[i * 3]; }
        }
        fwrite(row, 1, rowbytes, o);
    }
    fclose(o);
}

int main(int argc, char **argv) {
    size_t n; uint8_t *b; unsigned tag, i; char name[17]; uint8_t pal[768];
    if (argc < 3) { fprintf(stderr, "usage: xntex info <TEXTURE.NNN> | bmp <TEXTURE.NNN> <palette> <out dir>\n"); return 2; }
    b = slurp(argv[2], &n); if (!b || n < 48) return 1;
    tag = u16(b); memcpy(name, b + 2, 16); name[16] = 0;
    if (!strcmp(argv[1], "bmp")) { if (argc < 5 || !load_palette(argv[3], pal)) return 1; mkdir(argv[4], 0777); }
    printf("%s: \"%s\", %u records\n", argv[2], name, tag);
    for (i = 0; i < tag && i < 256; i++) {
        int ro = 28 + i * 20; rec_t r;
        if (ro + 18 > (int)n) break;
        if (!parse_record(b, n, ro, &r)) { printf("  %3u: unreadable\n", i); continue; }
        printf("  %3u: %4dx%-4d frames %2d %s%s\n", i, r.w, r.h, r.frames, r.layout, r.layout[0] == 's' && r.layout[1] == 'o' ? " (colour)" : "");
        if (!strcmp(argv[1], "bmp") && r.layout[0] != 's' ) {
            char out[1024]; snprintf(out, sizeof out, "%s/rec%03u.bmp", argv[4], i); write_bmp(out, &r, pal);
        } else if (!strcmp(argv[1], "bmp") && strncmp(r.layout, "sprite", 6) == 0) {
            char out[1024]; snprintf(out, sizeof out, "%s/rec%03u.bmp", argv[4], i); write_bmp(out, &r, pal);
        }
        free(r.px);
    }
    free(b);
    return 0;
}
