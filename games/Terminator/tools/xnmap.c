/* xnmap: the MAP files of The Terminator: Future Shock and SkyNET on the PC (WindyCityJess, written with AI
 * assistance, 2026-12-04). Phase 1 of the MiSTer port. The format follows nautilusbits/skynet-godot (GPL-3.0),
 * godot_project/scripts/loaders/map_file.gd: +0 u32 entity count, +4 u32 grid width, +8 u32 grid height, +12 u32
 * 0x253C (the cell grid), +16 0xFFFFFFFF, +20 8-byte mesh names (as many as the entities index), +9028 u32 1 =
 * outdoor (a WLD heightmap goes with it). The cell grid: width * height u32 offsets of the first entity of each
 * cell; an entity block: +0 u32 next in the cell (-2 ends it), +8/+12/+16 i32 x, y (down), z, +20 flags (bits 0-1 the
 * variant: 1 mesh or actor (48 bytes; +25: 3 x i32 pitch/yaw/roll in 2048ths, u16 name index), 2 a light (35
 * bytes), 3 a billboard or a marker (36 bytes; +25 u16 sprite, (sprite >> 7) == 299 = a marker, & 0x7f its kind,
 * 2 = an enemy start whose type is the byte at +35); bit 3 = skipped).
 *
 *   xnmap info <MAP.NNN>        the header, the counts, the mesh names, the markers
 *   xnmap entities <MAP.NNN>    every entity: cell, position, variant, name / sprite / light
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

static unsigned u16(const uint8_t *b) { return b[0] | (b[1] << 8); }
static unsigned u32(const uint8_t *b) { return b[0] | (b[1] << 8) | (b[2] << 16) | ((unsigned)b[3] << 24); }
static int s32(const uint8_t *b) { return (int)u32(b); }

int main(int argc, char **argv) {
    FILE *f; long size; uint8_t *b; unsigned gw, gh, cx, cz, n = 0, nv[4] = {0}, nmark = 0, nenemy = 0, maxname = 0, i;
    int list; unsigned char *seen;
    if (argc < 3) { fprintf(stderr, "usage: xnmap info|entities <MAP.NNN>\n"); return 2; }
    list = !strcmp(argv[1], "entities");
    f = fopen(argv[2], "rb"); if (!f) { perror(argv[2]); return 1; }
    fseek(f, 0, SEEK_END); size = ftell(f); fseek(f, 0, SEEK_SET);
    b = malloc(size); if (fread(b, 1, size, f) != (size_t)size) return 1; fclose(f);
    if (size < 0x253C || u32(b + 12) != 0x253C || u32(b + 16) != 0xFFFFFFFF) { fprintf(stderr, "not a MAP file\n"); return 1; }
    gw = u32(b + 4); gh = u32(b + 8);
    printf("%s: %u entities in the header, grid %ux%u cells, %s\n", argv[2], u32(b), gw, gh,
           size > 9032 ? (u32(b + 9028) == 1 ? "outdoor (with a WLD)" : "indoor") : "?");
    if (gw == 0 || gh == 0 || gw > 1024 || gh > 1024 || 0x253C + (long)gw * gh * 4 > size) { fprintf(stderr, "bad grid\n"); return 1; }
    seen = calloc(size / 35 + 1, 1);
    for (cz = 0; cz < gh; cz++) for (cx = 0; cx < gw; cx++) {
        unsigned off = u32(b + 0x253C + (cz * gw + cx) * 4), guard = 0;
        while (off != 0 && off != 0xFFFFFFFF && off != 0xFFFFFFFE && off + 35 <= (unsigned)size && guard++ < 1024) {
            unsigned next = u32(b + off), flags = b[off + 20], variant = flags & 3, sub = off + 25;
            unsigned len = variant == 1 ? 48 : variant == 2 ? 35 : 36;
            if (seen[off / 35]) break;
            seen[off / 35] = 1;
            if (off + len > (unsigned)size) break;
            if (!(flags & 8)) {
                int x = s32(b + off + 8), y = s32(b + off + 12), z = s32(b + off + 16);
                n++; nv[variant]++;
                if (variant == 1) {
                    unsigned name = u16(b + sub + 12);
                    if (name + 1 > maxname) maxname = name + 1;
                    if (list) printf("  cell %3u,%3u  %8d %7d %8d  mesh%s name %3u \"%.8s\"  yaw %4d\n", cx, cz, x, y, z, (flags & 0x40) ? "(actor)" : "",
                                     name, 20 + name * 8 + 8 <= 0x253C ? (const char *)(b + 20 + name * 8) : "?", s32(b + sub + 4) & 0x7ff);
                } else if (variant == 2) {
                    if (list) printf("  cell %3u,%3u  %8d %7d %8d  light %u%s\n", cx, cz, x, y, z, u16(b + sub), (int)(short)u16(b + sub + 8) > 0 ? " on" : "");
                } else {
                    unsigned spr = u16(b + sub);
                    if ((spr >> 7) == 299) {
                        nmark++;
                        if ((spr & 0x7f) == 2) nenemy++;
                        if (list) printf("  cell %3u,%3u  %8d %7d %8d  marker %u%s\n", cx, cz, x, y, z, spr & 0x7f,
                                         (spr & 0x7f) == 2 ? "" : "");
                        if (list && (spr & 0x7f) == 2) printf("    enemy type %u%s\n", b[sub + 10] & 0x7f, (b[sub + 10] & 0x80) ? " (convoy)" : "");
                    } else if (list) printf("  cell %3u,%3u  %8d %7d %8d  sprite %u (bank %u, record %u)\n", cx, cz, x, y, z, spr, spr >> 7, spr & 0x7f);
                }
            }
            if (next == off) break;
            off = next;
        }
    }
    printf("  %u entities walked: %u meshes/actors, %u lights, %u sprites (of them %u markers, %u enemy starts)\n", n, nv[1], nv[2], nv[3], nmark, nenemy);
    printf("  %u mesh names:", maxname);
    for (i = 0; i < maxname && 20 + i * 8 + 8 <= 0x253C; i++) {
        char nm[9]; memcpy(nm, b + 20 + i * 8, 8); nm[8] = 0;
        printf(" %s", nm);
    }
    printf("\n");
    free(seen); free(b);
    return 0;
}
