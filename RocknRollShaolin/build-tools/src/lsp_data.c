// Rock'n Shaolin on the MiSTer: the game's files. (WindyCityJess, written with AI assistance)
// The two archives are bare offset tables (LMART000.DAT: 35 maps in Build map format 4;
// LVART000.DAT: a title PCX, two palettes, 100 VOC sounds, 17 MIDI songs, 14 PCX pictures),
// the tiles are two Build ART files with overlapping numbers (L1ART000.DAT for the levels,
// L0ART000.DAT for the hub map and the intro: loaded at HUBBASE), PALETTE.DAT is the 1994
// format (jfbuild recomputes its shade and translucency tables: the file's own are put back),
// and the movies are FLI animations (L[CFG]ART000.DAT).
#include "lsp.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    unsigned char *data;
    int len, count;
    int offs[136];
} lsparchive_t;

static lsparchive_t res, maps;
static int tilebase = 0;
extern unsigned char *transluc;   // the engine's translucency table (engine.c)

int loadpicsextra(char *filename, int tilebase);   // the engine patch (patch_lspart.py)

static int rd16(const unsigned char *p) { return (short)(p[0] | (p[1] << 8)); }
static int rd32(const unsigned char *p) { return (int)(p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned)p[3] << 24)); }

static int openarchive(lsparchive_t *a, const char *name, int count)
{
    int fil, i;

    if ((fil = kopen4load((char *)name, 0)) < 0) {
        buildprintf("lsp: %s not found\n", name);
        return -1;
    }
    a->len = kfilelength(fil);
    a->data = (unsigned char *)malloc(a->len);
    if (!a->data || kread(fil, a->data, a->len) != a->len) {
        buildprintf("lsp: %s: read error\n", name);
        kclose(fil);
        return -1;
    }
    kclose(fil);
    a->count = count;
    for (i = 0; i < count; i++) a->offs[i] = rd32(a->data + i * 4);
    buildprintf("lsp: %s: %d files, %d bytes\n", name, count, a->len);
    return 0;
}

static unsigned char *archfile(lsparchive_t *a, int idx, int *len)
{
    int o, next;

    if (!a->data || idx < 0 || idx >= a->count) return NULL;
    o = a->offs[idx];
    next = idx + 1 < a->count ? a->offs[idx + 1] : a->len;
    if (o <= 0 || o >= a->len || next <= o) return NULL;
    if (next > a->len) next = a->len;
    *len = next - o;
    return a->data + o;
}

unsigned char *lsp_resfile(int idx, int *len)
{
    return archfile(&res, idx, len);
}

void lsp_tilebase(int base)
{
    tilebase = base;
}

// The 1994 PALETTE.DAT: the 256 colours, 32 shade tables and the translucency table as the upper
// half of a triangle. jfbuild (loadpalette) took the colours and recomputed the rest; the file's
// tables go back in, as the Java port reads them.
static void fixpalette(void)
{
    int fil, i, j;
    unsigned char tmp[256];

    if ((fil = kopen4load("PALETTE.DAT", 0)) < 0 || !palookup[0] || !transluc) return;
    if (kfilelength(fil) != 768 + 32 * 256 + 32640) { kclose(fil); return; }
    klseek(fil, 768, SEEK_SET);
    kread(fil, palookup[0], 32 * 256);
    for (i = 0; i < 255; i++) {
        kread(fil, tmp, 255 - i);
        memcpy(transluc + (i << 8) + i + 1, tmp, 255 - i);
        for (j = i + 1; j < 256; j++) transluc[(j << 8) + i] = transluc[(i << 8) + j];
    }
    for (i = 0; i < 256; i++) transluc[(i << 8) + i] = (unsigned char)i;
    kclose(fil);
    buildprintf("lsp: PALETTE.DAT shade and translucency tables loaded\n");
}

int lsp_data_init(void)
{
    if (openarchive(&res, "LVART000.DAT", 135) || openarchive(&maps, "LMART000.DAT", 36)) return -1;
    if (loadpics("L1ART000.DAT", 24 << 20)) {
        buildprintf("lsp: L1ART000.DAT: cannot load\n");
        return -1;
    }
    if (loadpicsextra("L0ART000.DAT", HUBBASE)) {
        buildprintf("lsp: L0ART000.DAT: cannot load\n");
        return -1;
    }
    fixpalette();
    return 0;
}

// Map format 4 from the archive (Factory/LSPEngine.java loadboard, Types/SECTORV4, WALLV4).
int lsp_loadmap(int num, int *x, int *y, int *z, short *ang, short *sect)
{
    const unsigned char *p, *end;
    int len, i, numsprites, h;

    p = archfile(&maps, num, &len);
    if (!p) { buildprintf("lsp: map %d not in LMART000.DAT\n", num); return -1; }
    end = p + len;
    if (rd32(p) != 4) { buildprintf("lsp: map %d: version %d, not 4\n", num, rd32(p)); return -1; }
    p += 4;

    initspritelists();
    memset(show2dsector, 0, sizeof show2dsector);
    memset(show2dsprite, 0, sizeof show2dsprite);
    memset(show2dwall, 0, sizeof show2dwall);

    *x = rd32(p); *y = rd32(p + 4); *z = rd32(p + 8); *ang = (short)rd16(p + 12); *sect = (short)rd16(p + 14); p += 16;
    numsectors = (short)rd16(p); numwalls = (short)rd16(p + 2); numsprites = rd16(p + 4); p += 6;
    if (numsectors > MAXSECTORS || numwalls > MAXWALLS || numsprites > MAXSPRITES) return -1;
    if (p + numsectors * 32 + numwalls * 32 + numsprites * 40 > end) { buildprintf("lsp: map %d truncated\n", num); return -1; }

    for (i = 0; i < numsectors; i++, p += 32) {
        sectortype *s = &sector[i];
        memset(s, 0, sizeof *s);
        s->wallptr = (short)rd16(p); s->wallnum = (short)rd16(p + 2);
        s->ceilingstat = p[4]; s->ceilingxpanning = p[5]; s->ceilingypanning = p[6]; s->ceilingshade = (signed char)p[7];
        s->ceilingz = rd32(p + 8); s->ceilingpicnum = (short)(rd16(p + 12) + tilebase);
        h = rd16(p + 14) << 5; s->ceilingheinum = (short)lsp_clamp(h, -32768, 32767);
        s->floorstat = p[16]; s->floorxpanning = p[17]; s->floorypanning = p[18]; s->floorshade = (signed char)p[19];
        s->floorz = rd32(p + 20); s->floorpicnum = (short)(rd16(p + 24) + tilebase);
        h = rd16(p + 26) << 5; s->floorheinum = (short)lsp_clamp(h, -32768, 32767);
        s->lotag = (short)rd16(p + 28); s->hitag = (short)rd16(p + 30);
        s->extra = -1;
    }
    for (i = 0; i < numwalls; i++, p += 32) {
        walltype *w = &wall[i];
        memset(w, 0, sizeof *w);
        w->x = rd32(p); w->y = rd32(p + 4); w->point2 = (short)rd16(p + 8);
        w->cstat = p[10]; w->shade = (signed char)p[11];
        w->xrepeat = p[12]; w->yrepeat = p[13]; w->xpanning = p[14]; w->ypanning = p[15];
        w->picnum = (short)(rd16(p + 16) + tilebase);
        w->overpicnum = (short)rd16(p + 18);
        if (w->overpicnum > 0 || (w->cstat & (16 | 32))) w->overpicnum = (short)(w->overpicnum + tilebase);
        w->nextsector = (short)rd16(p + 20); w->nextwall = (short)rd16(p + 22);
        // +24: nextsector2, nextwall2 of the two-sided wall of format 4
        w->lotag = (short)rd16(p + 28); w->hitag = (short)rd16(p + 30);
        w->extra = -1;
    }
    for (i = 0; i < numsprites; i++, p += 40) {
        spritetype *s = &sprite[i];
        memset(s, 0, sizeof *s);
        s->x = rd32(p); s->y = rd32(p + 4); s->z = rd32(p + 8);
        s->cstat = p[12]; s->shade = (signed char)p[13];
        s->xrepeat = p[14]; s->yrepeat = p[15];
        s->picnum = (short)(rd16(p + 16) + tilebase); s->ang = (short)rd16(p + 18);
        s->xvel = (short)rd16(p + 20); s->yvel = (short)rd16(p + 22); s->zvel = (short)rd16(p + 24);
        s->owner = (short)rd16(p + 26); s->sectnum = (short)rd16(p + 28); s->statnum = (short)rd16(p + 30);
        s->lotag = (short)rd16(p + 32); s->hitag = (short)rd16(p + 34);
        s->extra = -1;
        s->clipdist = 32;
        if ((s->cstat & 48) == 48) s->cstat &= ~48;
        if (s->sectnum < 0 || s->sectnum >= numsectors || s->statnum < 0 || s->statnum >= MAXSTATUS) continue;
        insertsprite(s->sectnum, s->statnum);
    }
    updatesector(*x, *y, sect);
    if (*sect < 0) buildprintf("lsp: map %d: the start is in no sector\n", num);
    buildprintf("lsp: map %d: %d sectors, %d walls, %d sprites, start %d,%d,%d ang %d sector %d\n",
        num, numsectors, numwalls, numsprites, *x, *y, *z, *ang, *sect);
    return 0;
}

// ---- FLI movies (Types/MovieFile.java) ----
static unsigned char *movie;         // the whole file
static int movielen, movieframes, moviespeed;
static int movieframeoffs[1024];
static unsigned char moviepal[768], moviebuf[320 * 200];
static int moviehaspal;

int lsp_movie_open(const char *name)
{
    int fil, p, i;

    lsp_movie_close();
    if ((fil = kopen4load((char *)name, 0)) < 0) return -1;
    movielen = kfilelength(fil);
    movie = (unsigned char *)malloc(movielen);
    if (!movie || kread(fil, movie, movielen) != movielen) { kclose(fil); lsp_movie_close(); return -1; }
    kclose(fil);
    if (movielen < 128 || (rd16(movie + 4) & 0xffff) != 0xaf11 || rd16(movie + 8) != 320 || rd16(movie + 10) != 200) {
        buildprintf("lsp: %s is not a 320x200 FLI\n", name);
        lsp_movie_close();
        return -1;
    }
    movieframes = rd16(movie + 6);
    moviespeed = rd16(movie + 16);             // in 1/70 s
    if (moviespeed <= 0) moviespeed = 8;
    if (movieframes > 1024) movieframes = 1024;
    for (p = 128, i = 0; i < movieframes && p + 16 <= movielen; i++) {
        int size = rd32(movie + p);
        movieframeoffs[i] = p;
        if (size < 16) break;
        p += size;
    }
    movieframes = i;
    moviehaspal = 0;
    memset(moviebuf, 0, sizeof moviebuf);
    // the first palette, so the screen can be set before the first frame
    for (i = 0; i < movieframes && !moviehaspal; i++) {
        int fp = movieframeoffs[i], chunks = rd16(movie + fp + 6), c, cp = fp + 16;
        for (c = 0; c < chunks && cp + 6 <= movielen; c++) {
            int csize = rd32(movie + cp), ctype = rd16(movie + cp + 4) & 0xffff;
            if (ctype == 0x0b && cp + 10 + 768 <= movielen) {
                int k;
                for (k = 0; k < 768; k++) moviepal[k] = (unsigned char)(movie[cp + 10 + k] << 2);
                moviehaspal = 1;
                break;
            }
            if (csize < 6) break;
            cp += csize;
        }
    }
    buildprintf("lsp: movie %s: %d frames, speed %d/70 s\n", name, movieframes, moviespeed);
    return 0;
}

int lsp_movie_frames(void) { return movieframes; }
int lsp_movie_rate(void) { return moviespeed; }
const unsigned char *lsp_movie_palette(void) { return moviehaspal ? moviepal : NULL; }

const unsigned char *lsp_movie_frame(int frame)
{
    int fp, chunks, c, cp;

    if (!movie || frame < 0 || frame >= movieframes) return NULL;
    fp = movieframeoffs[frame];
    if ((rd16(movie + fp + 4) & 0xffff) != 0xf1fa) return moviebuf;
    chunks = rd16(movie + fp + 6);
    cp = fp + 16;
    for (c = 0; c < chunks && cp + 6 <= movielen; c++) {
        int csize = rd32(movie + cp), ctype = rd16(movie + cp + 4) & 0xffff;
        const unsigned char *d = movie + cp + 6, *dend = movie + cp + (csize < 6 ? 6 : csize);
        if (dend > movie + movielen) dend = movie + movielen;
        switch (ctype) {
        case 0x0b: {   // the palette, 6 bits a channel
            int k;
            if (d + 4 + 768 <= dend) for (k = 0; k < 768; k++) moviepal[k] = (unsigned char)(d[4 + k] << 2);
            moviehaspal = 1;
            break;
        }
        case 0x0c: {   // line compressed delta
            int line = 320 * rd16(d), lines = rd16(d + 2), l;
            d += 4;
            for (l = 0; l < lines && d < dend; l++) {
                int packets = *d++, k, pos = line;
                for (k = 0; k < packets && d < dend; k++) {
                    int n;
                    pos += *d++;
                    n = *d++;
                    if (n < 128) {
                        int m;
                        for (m = 0; m < n && d < dend; m++) if (pos + m < 320 * 200) moviebuf[pos + m] = *d++; else d++;
                        pos += n;
                    } else if (n > 128) {
                        int cnt = 256 - n, m;
                        unsigned char col = *d++;
                        for (m = 0; m < cnt; m++) if (pos + m < 320 * 200) moviebuf[pos + m] = col;
                        pos += cnt;
                    }
                }
                line += 320;
            }
            break;
        }
        case 0x0f: {   // byte run of the whole frame
            int l;
            for (l = 0; l < 200 && d < dend; l++) {
                int packets = *d++, k, pos = l * 320;
                for (k = 0; k < packets && d < dend; k++) {
                    int n = *d++;
                    if (n > 128) {
                        int cnt = 256 - n, m;
                        for (m = 0; m < cnt && d < dend; m++) if (pos + m < 320 * 200) moviebuf[pos + m] = *d++; else d++;
                        pos += cnt;
                    } else if (n < 128) {
                        unsigned char col = *d++;
                        int m;
                        for (m = 0; m < n; m++) if (pos + m < 320 * 200) moviebuf[pos + m] = col;
                        pos += n;
                    }
                }
            }
            break;
        }
        case 0x10:   // uncompressed
            if (d + 320 * 200 <= dend) memcpy(moviebuf, d, 320 * 200);
            break;
        }
        if (csize < 6) break;
        cp += csize;
    }
    return moviebuf;
}

void lsp_movie_close(void)
{
    if (movie) free(movie);
    movie = NULL;
    movielen = movieframes = 0;
}

// ---- PCX (Types/PCXFile.java): 8-bit RLE, into a tile (column by column, as Build keeps them) ----
int lsp_pcx_totile(int idx, int tile, unsigned char *pal768)
{
    const unsigned char *p, *end;
    int len, w, h, x, y;
    unsigned char *tp;

    p = archfile(&res, idx, &len);
    if (!p || len < 128 + 769) return -1;
    end = p + len;
    if (p[0] != 10 || p[1] != 5 || p[2] != 1 || p[3] != 8) return -1;
    w = rd16(p + 8) + 1; h = rd16(p + 10) + 1;
    if (w <= 0 || h <= 0 || w > 1024 || h > 1024) return -1;
    if (pal768 && end[-769] == 12) memcpy(pal768, end - 768, 768);
    tp = (unsigned char *)allocatepermanenttile((short)tile, w, h);
    if (!tp) return -1;
    p += 128;
    for (y = 0; y < h; y++) {
        x = 0;
        while (x < w && p < end - 769) {
            int c = *p++, n = 1;
            if ((c & 0xc0) == 0xc0) { n = c & 0x3f; c = *p++; }
            while (n-- > 0 && x < w) { tp[x * h + y] = (unsigned char)c; x++; }
        }
    }
    return 0;
}
