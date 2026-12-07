/* xnmesh: the .3D meshes of The Terminator: Future Shock and SkyNET on the PC (WindyCityJess, written with AI
 * assistance, 2026-12-04). Phase 1 of the MiSTer port. The format follows nautilusbits/skynet-godot (GPL-3.0),
 * godot_project/scripts/loaders/mesh_3d.gd: "v2.X" magic, +4 u32 vertex count (a frame), +8 u32 face count, +0x10
 * u32 frame count (0 = static), +0x14 u32 frame table (16-byte entries, the first u32 the frame's vertex block),
 * +0x30 u32 the frame-0 vertex block (only without a table), +0x3c u32 the face array. A vertex is s32 x, y, z
 * (1/256 of a world unit; DOS is Y down). A face: u8 vertex count, u8, u16 texture type (archive = type >> 7,
 * record = type & 0x7f), u32, then per vertex u32 vertex reference (a byte offset, /12, in v2.6 and v2.7; an index
 * * 4 before) and s16 du, s16 dv. Faces are wound counter-clockwise as seen from outside.
 *
 *   xnmesh info <file.3D>            the header, the frames, the face types
 *   xnmesh obj <file.3D> <out.obj>   frame 0 as a Wavefront OBJ (Y up: y and z negated), one group per texture type
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

static unsigned u16(const uint8_t *b) { return b[0] | (b[1] << 8); }
static unsigned u32(const uint8_t *b) { return b[0] | (b[1] << 8) | (b[2] << 16) | ((unsigned)b[3] << 24); }
static int s32(const uint8_t *b) { return (int)u32(b); }
static int s16(const uint8_t *b) { int v = u16(b); return v >= 0x8000 ? v - 0x10000 : v; }

int main(int argc, char **argv) {
    FILE *f; long size; uint8_t *b; unsigned nv, nf, nframes, ftab, v0, foff, i, fi, nfo = 0; unsigned *frames;
    int div; char magic[5];
    if (argc < 3) { fprintf(stderr, "usage: xnmesh info <file.3D> | obj <file.3D> <out.obj>\n"); return 2; }
    f = fopen(argv[2], "rb"); if (!f) { perror(argv[2]); return 1; }
    fseek(f, 0, SEEK_END); size = ftell(f); fseek(f, 0, SEEK_SET);
    b = malloc(size); if (fread(b, 1, size, f) != (size_t)size) return 1; fclose(f);
    if (size < 64 || b[0] != 'v' || b[1] != '2' || b[2] != '.') { fprintf(stderr, "not a .3D mesh\n"); return 1; }
    memcpy(magic, b, 4); magic[4] = 0;
    nv = u32(b + 4); nf = u32(b + 8); nframes = u32(b + 0x10); ftab = u32(b + 0x14); v0 = u32(b + 0x30); foff = u32(b + 0x3c);
    div = b[3] >= '6' ? 12 : 4;
    if (nv == 0 || nf == 0 || foff < 48 || foff > (unsigned)size) { fprintf(stderr, "bad header\n"); return 1; }
    frames = calloc(nframes > 0 ? nframes : 4096, sizeof *frames);
    if (nframes > 0 && nframes <= 4096 && ftab >= 64 && ftab + nframes * 16 <= (unsigned)size) {
        for (fi = 0; fi < nframes; fi++) frames[nfo++] = u32(b + ftab + fi * 16);
    } else {
        unsigned stride = nv * 12, vbytes;
        if (v0 < 48 || v0 >= (unsigned)size || foff <= v0) { fprintf(stderr, "bad vertex block\n"); return 1; }
        vbytes = foff - v0;
        for (fi = 0; fi < vbytes / stride && fi < 4096; fi++) frames[nfo++] = v0 + fi * stride;
    }
    printf("%s: %s, %u vertices, %u faces, %u frame%s (%s), vertex reference / %d\n", argv[2], magic, nv, nf, nfo, nfo == 1 ? "" : "s",
           nframes ? "frame table" : "packed blocks", div);
    {
        int minx = 1 << 30, miny = 1 << 30, minz = 1 << 30, maxx = -(1 << 30), maxy = -(1 << 30), maxz = -(1 << 30);
        unsigned base = frames[0];
        for (i = 0; i < nv && base + i * 12 + 12 <= (unsigned)size; i++) {
            int x = s32(b + base + i * 12), y = s32(b + base + i * 12 + 4), z = s32(b + base + i * 12 + 8);
            if (x < minx) minx = x; if (x > maxx) maxx = x; if (y < miny) miny = y; if (y > maxy) maxy = y; if (z < minz) minz = z; if (z > maxz) maxz = z;
        }
        printf("  frame 0 bounds (1/256 units): x %d..%d  y %d..%d  z %d..%d\n", minx, maxx, miny, maxy, minz, maxz);
    }
    {
        unsigned off = foff, nok = 0, types[64], ntypes = 0, maxvc = 0; FILE *o = NULL;
        if (!strcmp(argv[1], "obj")) {
            unsigned base = frames[0];
            if (argc < 4) { fprintf(stderr, "obj needs an output file\n"); return 2; }
            o = fopen(argv[3], "w"); if (!o) { perror(argv[3]); return 1; }
            fprintf(o, "# %s from %s (xnmesh); DOS y and z negated\n", magic, argv[2]);
            for (i = 0; i < nv; i++)
                fprintf(o, "v %g %g %g\n", s32(b + base + i * 12) / 256.0, -s32(b + base + i * 12 + 4) / 256.0, -s32(b + base + i * 12 + 8) / 256.0);
        }
        for (fi = 0; fi < nf && off + 8 <= (unsigned)size; fi++) {
            unsigned vc = b[off], ty = u16(b + off + 2), stride = 8 + vc * 8, k, ok = 1, t;
            if (off + stride > (unsigned)size) break;
            if (vc >= 3) {
                for (k = 0; k < vc; k++) if (u32(b + off + 8 + k * 8) / div >= nv) ok = 0;
                if (ok) {
                    nok++;
                    if (vc > maxvc) maxvc = vc;
                    for (t = 0; t < ntypes; t++) if (types[t] == ty) break;
                    if (t == ntypes && ntypes < 64) types[ntypes++] = ty;
                    if (o) {
                        fprintf(o, "g type_%u_archive_%u_record_%u\nf", ty, ty >> 7, ty & 0x7f);
                        /* OBJ wants counter-clockwise front faces, as the game stores them */
                        for (k = 0; k < vc; k++) fprintf(o, " %u", u32(b + off + 8 + k * 8) / div + 1);
                        fprintf(o, "\n");
                    }
                }
            }
            off += stride;
        }
        printf("  %u faces decoded, up to %u vertices a face; texture types:", nok, maxvc);
        for (i = 0; i < ntypes; i++) printf(" %u(%u/%u)", types[i], types[i] >> 7, types[i] & 0x7f);
        printf("%s\n", ntypes == 64 ? " ..." : "");
        if (o) { fclose(o); printf("  -> %s\n", argv[3]); }
        (void)s16;
    }
    free(b); free(frames);
    return 0;
}
