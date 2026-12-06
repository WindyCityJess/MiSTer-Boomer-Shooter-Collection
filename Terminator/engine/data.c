/* xnengine data: BSA archives, palettes and HAZE.000, TEXTURE.NNN banks, .3D meshes, MAP and WLD files.
 * Formats: nautilusbits/skynet-sdl docs/formats (MIT); the phase-1 tools in ../tools checked them on the real data. */
#include "xn.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <math.h>

char g_datadir[512];
int g_game;
uint32_t g_pal[256];
uint8_t g_haze[64][256];

static unsigned u16(const uint8_t *b) { return b[0] | (b[1] << 8); }
static unsigned u32(const uint8_t *b) { return b[0] | (b[1] << 8) | (b[2] << 16) | ((unsigned)b[3] << 24); }
static int s32(const uint8_t *b) { return (int)u32(b); }
static int s16(const uint8_t *b) { return (int16_t)u16(b); }

/* ------------------------------------------------------------------ BSA */
static const char *PASSPHRASES[] = { "d1mOforVIrring", "moRt1nErDej7lig", "kaJogANDrea" };

static int derive_key(const char *pass, uint8_t key[21]) {
    size_t n = strlen(pass), i; int r; uint8_t digits[64];
    for (i = 0; i < n; i++) {
        int c = (unsigned char)pass[i];
        if (c >= 'a' && c <= 'z') digits[i] = c - 'a';
        else if (c >= '0' && c <= '9') digits[i] = c - '0' + 26;
        else if (c >= 'A' && c <= 'Y') digits[i] = c - 'A' + 36;
        else return 0;
    }
    memset(key, 0, 21);
    for (r = 0; r < 28; r++) {
        unsigned carry = digits[r % n];
        for (i = 0; i < 21; i++) { unsigned v = (unsigned)key[i] * 62u + carry; key[i] = v & 0xFF; carry = v >> 8; }
    }
    return 1;
}

int bsa_open(bsa_t *a, const char *path, int keyvariant) {
    uint8_t hdr[2], *toc; long size; unsigned n, i; uint32_t cursor = 2;
    memset(a, 0, sizeof *a);
    a->f = fopen(path, "rb");
    if (!a->f) return 0;
    if (fread(hdr, 1, 2, a->f) != 2) { fclose(a->f); a->f = NULL; return 0; }
    n = hdr[0] | (hdr[1] << 8);
    fseek(a->f, 0, SEEK_END); size = ftell(a->f);
    if (n == 0 || (long)n * 18 + 2 > size) { fclose(a->f); a->f = NULL; return 0; }
    toc = malloc((size_t)n * 18);
    fseek(a->f, size - (long)n * 18, SEEK_SET);
    if (fread(toc, 18, n, a->f) != n) { free(toc); fclose(a->f); a->f = NULL; return 0; }
    a->e = calloc(n, sizeof *a->e);
    for (i = 0; i < n; i++) {
        const uint8_t *e = toc + i * 18;
        memcpy(a->e[i].name, e, 13); a->e[i].name[13] = 0;
        a->e[i].flags = e[13];
        a->e[i].size = u32(e + 14);
        a->e[i].offset = cursor;
        cursor += a->e[i].size;
        if ((long)a->e[i].offset + a->e[i].size > size) a->e[i].flags |= 0x80;
    }
    free(toc);
    a->n = (int)n;
    a->haskey = derive_key(PASSPHRASES[keyvariant], a->key);
    return 1;
}

uint8_t *bsa_read(bsa_t *a, const char *name, uint32_t *size) {
    int i; uint8_t *d; uint32_t k;
    for (i = 0; i < a->n; i++) if (!strcasecmp(a->e[i].name, name)) break;
    if (i == a->n || (a->e[i].flags & 0x80)) return NULL;
    d = malloc(a->e[i].size + 1);
    fseek(a->f, a->e[i].offset, SEEK_SET);
    if (fread(d, 1, a->e[i].size, a->f) != a->e[i].size) { free(d); return NULL; }
    if (a->e[i].flags & 1) for (k = 0; k < a->e[i].size; k++) d[k] = (uint8_t)(d[k] - a->key[k % 21]);
    if (size) *size = a->e[i].size;
    return d;
}

void bsa_close(bsa_t *a) { if (a->f) fclose(a->f); free(a->e); memset(a, 0, sizeof *a); }

/* the archives stay open: a handful of names */
static struct { char name[16]; bsa_t a; int ok; } s_arch[8];

uint8_t *archive_read(const char *archive, const char *name, uint32_t *size) {
    int i;
    for (i = 0; i < 8; i++) if (s_arch[i].name[0] && !strcasecmp(s_arch[i].name, archive)) break;
    if (i == 8) {
        char path[640];
        for (i = 0; i < 8 && s_arch[i].name[0]; i++) ;
        if (i == 8) return NULL;
        snprintf(s_arch[i].name, sizeof s_arch[i].name, "%s", archive);
        snprintf(path, sizeof path, "%s/%s", g_datadir, archive);
        s_arch[i].ok = bsa_open(&s_arch[i].a, path, g_game == GAME_SKYNET ? 2 : 1);
        if (!s_arch[i].ok) fprintf(stderr, "xn: cannot open %s\n", path);
    }
    return s_arch[i].ok ? bsa_read(&s_arch[i].a, name, size) : NULL;
}

uint8_t *file_read(const char *name, uint32_t *size) {
    char path[640]; FILE *f; long n; uint8_t *d;
    snprintf(path, sizeof path, "%s/%s", g_datadir, name);
    f = fopen(path, "rb");
    if (!f) {   /* the DOS names are upper case; a copy may be lower case */
        char low[64]; size_t i;
        for (i = 0; name[i] && i < sizeof low - 1; i++) low[i] = (name[i] >= 'A' && name[i] <= 'Z') ? name[i] + 32 : name[i];
        low[i] = 0;
        snprintf(path, sizeof path, "%s/%s", g_datadir, low);
        f = fopen(path, "rb");
        if (!f) return NULL;
    }
    fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
    d = malloc(n + 1);
    if (fread(d, 1, n, f) != (size_t)n) { free(d); fclose(f); return NULL; }
    fclose(f);
    if (size) *size = (uint32_t)n;
    return d;
}

/* ------------------------------------------------------------------ palette, haze */
static int parse_col(const uint8_t *d, uint32_t n) {
    int i, mx = 0; const uint8_t *p;
    if (!d || n < 768) return 0;
    p = n == 776 ? d + 8 : d + (n - 768);
    for (i = 0; i < 768; i++) if (p[i] > mx) mx = p[i];
    for (i = 0; i < 256; i++) {
        unsigned r = p[i * 3], g = p[i * 3 + 1], b = p[i * 3 + 2];
        if (mx <= 63) { r = (r << 2) | (r >> 4); g = (g << 2) | (g >> 4); b = (b << 2) | (b >> 4); }
        g_pal[i] = (r << 16) | (g << 8) | b;
    }
    return 1;
}

int load_palette(void) {
    uint32_t n = 0; uint8_t *d; int ok = 0;
    if (g_game == GAME_SKYNET) d = archive_read("MDMDIMGS.BSA", "SKYNET.COL", &n);
    else { d = file_read("SHOCK.COL", &n); if (!d) d = archive_read("MDMDIMGS.BSA", "SHOCK.COL", &n); }
    if (!d) d = archive_read("MDMDIMGS.BSA", "SKYNET.COL", &n);
    ok = parse_col(d, n); free(d);
    d = file_read("HAZE.000", &n);
    if (d && n >= 16384) memcpy(g_haze, d + (n - 16384), 16384);
    else { int r, c; for (r = 0; r < 64; r++) for (c = 0; c < 256; c++) g_haze[r][c] = (uint8_t)c; }
    free(d);
    return ok;
}

/* ------------------------------------------------------------------ textures */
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

static void tex_finish(tex_t *t) {
    t->pow2 = (t->w & (t->w - 1)) == 0 && (t->h & (t->h - 1)) == 0;
    t->wmask = t->w - 1; t->hmask = t->h - 1;
}

static tex_t *parse_record(const uint8_t *b, size_t n, int ro) {
    unsigned desc = u32(b + ro);
    tex_t *t = calloc(1, sizeof *t);
    t->colour = b[ro - 1];
    if (desc == 0) {
        t->w = t->h = 1; t->frames = 1; t->px = malloc(sizeof *t->px); t->px[0] = malloc(1); t->px[0][0] = b[ro - 1];
        tex_finish(t); return t;
    }
    if (desc + 28 > n) goto bad;
    {
        int w = u16(b + desc + 4), h = u16(b + desc + 6);
        unsigned pix = desc + u32(b + desc + 14);
        int gap = u16(b + desc + 18), depth = u16(b + desc + 20), y, k;
        if (w == 0 || h == 0 || w > 1024 || h > 1024) goto bad;
        if (gap == 0 && w == 256 && pix + (size_t)w * h <= n) {
            unsigned f0 = u32(b + pix);
            if (depth < 1 || f0 < (unsigned)depth * 4 || pix + f0 + 4 > n || u16(b + pix + f0) != (unsigned)w) gap = -1;
        }
        if (gap != 0) {
            int stride = w + (gap > 0 ? gap : 0);
            size_t span = (size_t)(h - 1) * stride + w;
            if (pix + span > n) { stride = w; span = (size_t)w * h; if (pix + span > n) goto bad; }
            t->w = w; t->h = h; t->frames = 1;
            t->px = malloc(sizeof *t->px); t->px[0] = malloc((size_t)w * h);
            for (y = 0; y < h; y++) memcpy(t->px[0] + (size_t)y * w, b + pix + (size_t)y * stride, w);
            tex_finish(t); return t;
        }
        if (depth < 1 || depth > 64 || pix + (unsigned)depth * 4 > n) goto bad;
        t->sprite = 1; t->frames = depth;
        t->px = calloc(depth, sizeof *t->px); t->fw = calloc(depth, sizeof(int)); t->fh = calloc(depth, sizeof(int));
        for (k = 0; k < depth; k++) {
            unsigned f0 = u32(b + pix + k * 4), f1 = k + 1 < depth ? u32(b + pix + (k + 1) * 4) : (unsigned)(n - pix);
            unsigned fs = pix + f0, data, dsize; int fw, fh;
            if (f1 <= f0 || pix + f1 > n || fs + 4 > n) { t->frames = k; break; }
            fw = u16(b + fs); fh = u16(b + fs + 2);
            if (fw == 0 || fh == 0 || fw > 1024 || fh > 1024) { t->frames = k; break; }
            data = fs + 4; dsize = (pix + f1) - data;
            t->px[k] = malloc((size_t)fw * fh); t->fw[k] = fw; t->fh[k] = fh;
            if (dsize == (unsigned)fh * (fw + 2)) {
                for (y = 0; y < fh; y++) memcpy(t->px[k] + (size_t)y * fw, b + data + (size_t)y * (fw + 2) + 2, fw);
            } else if (!decode_sparse(b + data, dsize, fw, fh, t->px[k])) { free(t->px[k]); t->px[k] = NULL; t->frames = k; break; }
        }
        if (t->frames < 1) goto bad;
        t->w = t->fw[0]; t->h = t->fh[0];
        tex_finish(t); return t;
    }
bad:
    free(t->px); free(t->fw); free(t->fh); free(t);
    return NULL;
}

#define MAX_BANKS 1024
static struct bank { int loaded; int count; tex_t **rec; } s_banks[MAX_BANKS];

tex_t *tex_get(int bank, int record) {
    struct bank *bk;
    if (bank < 0 || bank >= MAX_BANKS || record < 0 || record > 255) return NULL;
    bk = &s_banks[bank];
    if (!bk->loaded) {
        char name[32]; uint32_t n; uint8_t *b; int i;
        bk->loaded = 1;
        snprintf(name, sizeof name, "TEXTURE.%03d", bank);
        b = file_read(name, &n);
        if (!b || n < 48) { free(b); return NULL; }
        bk->count = u16(b); if (bk->count > 256) bk->count = 256;
        bk->rec = calloc(bk->count, sizeof *bk->rec);
        for (i = 0; i < bk->count; i++) {
            int ro = 28 + i * 20;
            if (ro + 4 > (int)n) break;
            bk->rec[i] = parse_record(b, n, ro);
        }
        free(b);
    }
    return record < bk->count ? bk->rec[record] : NULL;
}

/* ------------------------------------------------------------------ meshes */
static mesh_t *mesh_parse(const uint8_t *b, uint32_t size) {
    unsigned nv, nf, nframes, ftab, v0, foff, base, off, fi, i; int div; mesh_t *m;
    if (size < 64 || b[0] != 'v' || b[1] != '2' || b[2] != '.') return NULL;
    nv = u32(b + 4); nf = u32(b + 8); nframes = u32(b + 0x10); ftab = u32(b + 0x14); v0 = u32(b + 0x30);
    foff = u32(b + 0x3c);
    div = b[3] >= '6' ? 12 : 4;
    if (nv == 0 || nv > 65536 || nf == 0 || nf > 65536 || foff < 48 || foff >= size) return NULL;
    /* the frames: the frame table's vertex blocks, else blocks packed from 0x30 up to the faces (3d.md) */
    {
        static uint32_t offs[512];
        int no = 0, k;
        if (nframes > 0 && nframes <= 4096 && ftab >= 64 && ftab + 16 <= size) {
            for (k = 0; k < (int)nframes && k < 512; k++) {
                int32_t o = (int32_t)u32(b + ftab + k * 16);
                if (o < 48 || (uint32_t)o + nv * 12 > size) break;
                offs[no++] = (uint32_t)o;
            }
        } else if (v0 >= 48 && foff > v0) {
            uint32_t stride = nv * 12;
            for (k = 0; k < 512 && v0 + (k + 1) * stride <= foff; k++) offs[no++] = v0 + k * stride;
        }
        if (no == 0) return NULL;
        base = offs[0];
        m = calloc(1, sizeof *m);
        m->nv = (int)nv;
        m->nframes = no;
        m->fv = malloc(sizeof(float) * 3 * nv * no);
        for (k = 0; k < no; k++) for (i = 0; i < nv; i++) {
            float *o = m->fv + ((size_t)k * nv + i) * 3;
            o[0] = (int32_t)u32(b + offs[k] + i * 12) / 256.f;
            o[1] = -(int32_t)u32(b + offs[k] + i * 12 + 4) / 256.f;
            o[2] = -(int32_t)u32(b + offs[k] + i * 12 + 8) / 256.f;
        }
    }
    if (base < 48 || base + nv * 12 > size) return NULL;
    m->v = malloc(sizeof(float) * 3 * nv);
    m->minx = m->miny = m->minz = 1e30f; m->maxx = m->maxy = m->maxz = -1e30f;
    for (i = 0; i < nv; i++) {
        float x = s32(b + base + i * 12) / 256.f, y = -s32(b + base + i * 12 + 4) / 256.f, z = -s32(b + base + i * 12 + 8) / 256.f;
        float r = sqrtf(x * x + y * y + z * z);
        m->v[i * 3] = x; m->v[i * 3 + 1] = y; m->v[i * 3 + 2] = z;
        if (r > m->rad) m->rad = r;
        if (x < m->minx) m->minx = x; if (x > m->maxx) m->maxx = x;
        if (y < m->miny) m->miny = y; if (y > m->maxy) m->maxy = y;
        if (z < m->minz) m->minz = z; if (z > m->maxz) m->maxz = z;
    }
    {
        unsigned total = 0; off = foff;
        for (fi = 0; fi < nf && off + 8 <= size; fi++) { unsigned vc = b[off]; if (off + 8 + vc * 8 > size) break; total += vc; off += 8 + vc * 8; }
        m->f = calloc(nf, sizeof *m->f); m->idx = malloc(sizeof(int) * (total + 1)); m->uv = malloc(sizeof(float) * 2 * (total + 1));
    }
    off = foff;
    for (fi = 0; fi < nf && off + 8 <= size; fi++) {
        unsigned vc = b[off], ty = u16(b + off + 2), stride = 8 + vc * 8, k; int ok = 1;
        if (off + stride > size) break;
        if (vc >= 3) for (k = 0; k < vc; k++) if (u32(b + off + 8 + k * 8) / div >= nv) ok = 0;
        if (vc >= 3 && ok) {
            face_t *f = &m->f[m->nf++];
            int u = 0, v = 0;
            float *uv = m->uv + m->nidx * 2;
            f->n = (int)vc; f->first = m->nidx; f->type = (uint16_t)ty;
            for (k = 0; k < vc; k++) m->idx[m->nidx + k] = (int)(u32(b + off + 8 + k * 8) / div);
            for (k = 0; k < vc && k < 3; k++) {
                if (k == 0) { u = s16(b + off + 12); v = s16(b + off + 14); }
                else { u += s16(b + off + 12 + k * 8); v += s16(b + off + 14 + k * 8); }
                uv[k * 2] = u / 16.f; uv[k * 2 + 1] = v / 16.f;
            }
            {
                const float *A = m->v + m->idx[f->first] * 3, *B = m->v + m->idx[f->first + 1] * 3, *C = m->v + m->idx[f->first + 2] * 3;
                float e0[3] = { B[0] - A[0], B[1] - A[1], B[2] - A[2] }, e1[3] = { C[0] - A[0], C[1] - A[1], C[2] - A[2] };
                float d00 = e0[0] * e0[0] + e0[1] * e0[1] + e0[2] * e0[2], d01 = e0[0] * e1[0] + e0[1] * e1[1] + e0[2] * e1[2];
                float d11 = e1[0] * e1[0] + e1[1] * e1[1] + e1[2] * e1[2], den = d00 * d11 - d01 * d01, l;
                f->nx = e0[1] * e1[2] - e0[2] * e1[1]; f->ny = e0[2] * e1[0] - e0[0] * e1[2]; f->nz = e0[0] * e1[1] - e0[1] * e1[0];
                l = sqrtf(f->nx * f->nx + f->ny * f->ny + f->nz * f->nz);
                if (l > 0) { f->nx /= l; f->ny /= l; f->nz /= l; }
                for (k = 3; k < vc; k++) {
                    const float *P = m->v + m->idx[f->first + k] * 3;
                    float e2[3] = { P[0] - A[0], P[1] - A[1], P[2] - A[2] }, s, t;
                    if (fabsf(den) < 1e-9f) { uv[k * 2] = uv[0]; uv[k * 2 + 1] = uv[1]; continue; }
                    { float d20 = e2[0] * e0[0] + e2[1] * e0[1] + e2[2] * e0[2], d21 = e2[0] * e1[0] + e2[1] * e1[1] + e2[2] * e1[2];
                      s = (d11 * d20 - d01 * d21) / den; t = (d00 * d21 - d01 * d20) / den; }
                    uv[k * 2] = uv[0] + (uv[2] - uv[0]) * s + (uv[4] - uv[0]) * t;
                    uv[k * 2 + 1] = uv[1] + (uv[3] - uv[1]) * s + (uv[5] - uv[1]) * t;
                }
            }
            m->nidx += (int)vc;
        }
        off += stride;
    }
    return m;
}

#define MAX_MESHES 512
static struct { char name[16]; mesh_t *m; } s_mesh[MAX_MESHES];
static int s_nmesh;

mesh_t *mesh_get(const char *name) {
    int i; char fn[24]; uint32_t n; uint8_t *b; mesh_t *m;
    for (i = 0; i < s_nmesh; i++) if (!strcasecmp(s_mesh[i].name, name)) return s_mesh[i].m;
    snprintf(fn, sizeof fn, "%s.3D", name);
    b = archive_read("MDMDOBJS.BSA", fn, &n);
    if (!b) b = archive_read("MDMDENMS.BSA", fn, &n);
    m = b ? mesh_parse(b, n) : NULL;
    free(b);
    if (s_nmesh < MAX_MESHES) { snprintf(s_mesh[s_nmesh].name, sizeof s_mesh[s_nmesh].name, "%s", name); s_mesh[s_nmesh++].m = m; }
    return m;
}

/* ------------------------------------------------------------------ MAP */
map_t *map_load(int number) {
    char name[16]; uint32_t size; uint8_t *b; map_t *m; unsigned cx, cz; int cap = 1024, maxname = -1, i;
    uint8_t *seen;
    snprintf(name, sizeof name, "MAP.%03d", number);
    b = archive_read(g_game == GAME_SKYNET ? "MDMDMAP2.BSA" : "MDMDMAPS.BSA", name, &size);
    if (!b) return NULL;
    if (size < 0x253C || u32(b + 12) != 0x253C) { free(b); return NULL; }
    m = calloc(1, sizeof *m);
    m->gw = (int)u32(b + 4); m->gh = (int)u32(b + 8);
    m->outdoor = size > 9032 && u32(b + 9028) == 1;
    if (m->gw <= 0 || m->gh <= 0 || m->gw > 1024 || m->gh > 1024 || 0x253C + (long)m->gw * m->gh * 4 > (long)size) { free(b); free(m); return NULL; }
    m->ent = malloc(sizeof *m->ent * cap);
    seen = calloc(size, 1);
    for (cz = 0; cz < (unsigned)m->gh; cz++) for (cx = 0; cx < (unsigned)m->gw; cx++) {
        unsigned off = u32(b + 0x253C + (cz * m->gw + cx) * 4), guard = 0;
        while (off != 0 && off != 0xFFFFFFFF && off != 0xFFFFFFFE && off + 35 <= size && guard++ < 4096) {
            unsigned next = u32(b + off), flags = b[off + 20], variant = flags & 3, sub = off + 25;
            unsigned len = variant == 1 ? 48 : variant == 2 ? 35 : 36;
            ent_t *e;
            if (seen[off] || off + len > size) break;
            seen[off] = 1;
            if (!(flags & 8) && variant != 0) {
                if (m->nent == cap) { cap *= 2; m->ent = realloc(m->ent, sizeof *m->ent * cap); }
                e = &m->ent[m->nent++];
                memset(e, 0, sizeof *e);
                e->variant = (int)variant; e->flags = (int)flags; e->off = off; e->marker = -1;
                e->x = s32(b + off + 8); e->y = s32(b + off + 12); e->z = s32(b + off + 16);
                e->next = -1;
                if (variant == 1) {
                    int link;
                    e->pitch = s32(b + sub); e->yaw = s32(b + sub + 4); e->roll = s32(b + sub + 8);
                    e->name = (int)u16(b + sub + 12); e->hp = (int)u16(b + sub + 0x0E); e->state = b[sub + 0x12];
                    link = s32(b + sub + 0x13);
                    if (link >= 1 && (uint32_t)link + 10 <= size) {
                        e->haslink = 1; e->dtype = b[link]; e->blast = s16(b + link + 1); e->contact = (int)u16(b + link + 3);
                        e->next = s32(b + link + 5); e->act = b[link + 9];
                    }
                    if (e->name > maxname) maxname = e->name;
                } else if (variant == 2) {
                    e->light = (int)u16(b + sub); e->state = b[sub + 2]; e->act = b[sub + 3]; e->next = s32(b + sub + 4); e->gate = s16(b + sub + 8);
                } else if (variant == 3) {
                    e->sprite = (int)u16(b + sub); e->p2 = (int)u16(b + sub + 2); e->p4 = b[sub + 4];
                    e->state = b[sub + 5]; e->next = s32(b + sub + 6); e->act = b[sub + 10];
                    if ((e->sprite >> 7) == 299) e->marker = e->sprite & 0x7F;
                }
            }
            if (next == off) break;
            off = next;
        }
    }
    free(seen);
    /* the per-name defaults (0x233C): a mesh with no link record of its own, not an actor, takes hp, state and link
     * from the node of its name */
    {
        int node = s32(b + 0x233C), guard = 0;
        while (node > 0 && (uint32_t)node + 13 <= size && guard++ < 4096) {
            int nm = s16(b + node + 4), link = s32(b + node + 6), hp = (int)u16(b + node + 10), st = b[node + 12], k;
            for (k = 0; k < m->nent; k++) {
                ent_t *e = &m->ent[k];
                if (e->variant != 1 || e->haslink || (e->flags & 0x40) || e->name != nm) continue;
                e->hp = hp; e->state = st;
                if (link >= 1 && (uint32_t)link + 10 <= size) {
                    e->dtype = b[link]; e->blast = s16(b + link + 1); e->contact = (int)u16(b + link + 3);
                    e->next = s32(b + link + 5); e->act = b[link + 9];
                }
            }
            node = s32(b + node);
        }
    }
    /* the links as entity indices */
    {
        int k, j;
        for (k = 0; k < m->nent; k++) {
            int off = m->ent[k].next;
            m->ent[k].next = -1;
            if (off <= 0) continue;
            for (j = 0; j < m->nent; j++) if ((int)m->ent[j].off == off) { m->ent[k].next = j; break; }
        }
    }
    m->nnames = maxname + 1;
    m->names = calloc(m->nnames > 0 ? m->nnames : 1, sizeof *m->names);
    for (i = 0; i < m->nnames && 20 + i * 8 + 8 <= 0x233C; i++) {
        const uint8_t *s = b + 20 + i * 8;
        int k, ok = (s[0] >= '0' && s[0] <= '9') || (s[0] >= 'A' && s[0] <= 'Z') || (s[0] >= 'a' && s[0] <= 'z');
        for (k = 0; k < 8 && s[k]; k++) {
            int c = s[k];
            if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_' || c == '-' || c == '!' || c == '#' || c == '$' || c == '&')) ok = 0;
        }
        if (ok) { memcpy(m->names[i], s, k); m->names[i][k] = 0; }
    }
    free(b);
    return m;
}

void map_free(map_t *m) { if (m) { free(m->ent); free(m->names); free(m); } }

/* ------------------------------------------------------------------ WLD */
const int HEIGHT_CURVE[128] = {
    0, 40, 40, 40, 80, 80, 80, 120, 120, 120, 160, 160, 160, 200, 200, 200, 240, 240, 240, 280,
    280, 320, 320, 320, 360, 360, 400, 400, 400, 440, 440, 480, 480, 480, 520, 520, 560, 560, 600, 600,
    600, 640, 640, 680, 680, 720, 720, 760, 760, 800, 800, 840, 840, 880, 880, 920, 920, 960, 1000, 1000,
    1040, 1040, 1080, 1120, 1120, 1160, 1160, 1200, 1240, 1240, 1280, 1320, 1320, 1360, 1400, 1440, 1440, 1480, 1520, 1560,
    1600, 1600, 1640, 1680, 1720, 1760, 1800, 1840, 1880, 1920, 1960, 2000, 2040, 2080, 2120, 2200, 2240, 2280, 2320, 2400,
    2440, 2520, 2560, 2640, 2680, 2760, 2840, 2920, 3000, 3080, 3160, 3240, 3360, 3440, 3560, 3680, 3800, 3960, 4080, 4280,
    4440, 4680, 4920, 5200, 5560, 6040, 6680, 7760 };

static const uint8_t MATERIAL_BLEND[16] = { 0x00, 0x04, 0x13, 0x1D, 0x08, 0x01, 0x09, 0x1C, 0x17, 0x0D, 0x02, 0x0E, 0x21, 0x1C, 0x12, 0x03 };
static const uint8_t MATERIAL_REMAP[64] = {
    0x00, 0x01, 0x02, 0x03, 0x00, 0xFF, 0xFF, 0xFF, 0x01, 0x01, 0xFF, 0xFF, 0xFF, 0x02, 0x02, 0xFF,
    0xFF, 0xFF, 0x03, 0x00, 0xFF, 0xFF, 0xFF, 0x02, 0x01, 0xFF, 0xFF, 0xFF, 0x03, 0x00, 0xFF, 0xFF,
    0xFF, 0x03, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
static const uint8_t COALESCE_TILE[256] = {
    0xFF, 0xC5, 0xD4, 0xDE, 0x45, 0x70, 0xFE, 0xFE, 0x54, 0xFE, 0x16, 0xFE, 0x5E, 0xFE, 0xFE, 0x72,
    0x05, 0xC6, 0x22, 0x24, 0x06, 0x07, 0x0B, 0x26, 0x62, 0x0B, 0xFE, 0xFE, 0x24, 0x1A, 0xFE, 0xFE,
    0x14, 0x28, 0xD5, 0x29, 0x22, 0xFE, 0x28, 0xFE, 0x55, 0x0B, 0x16, 0x10, 0x29, 0xFE, 0x10, 0xFE,
    0x1E, 0xE4, 0xE3, 0xDF, 0x24, 0xFE, 0xFE, 0x1B, 0x23, 0xFE, 0xFE, 0xEC, 0x1F, 0x1A, 0x10, 0x20,
    0x85, 0x86, 0xD5, 0xA4, 0x46, 0x87, 0x22, 0x66, 0x15, 0x22, 0xFE, 0xFE, 0x64, 0xA6, 0xFE, 0xFE,
    0x30, 0xC7, 0xFE, 0xFE, 0x47, 0xFF, 0xCA, 0xD9, 0xFE, 0x4A, 0x73, 0xFE, 0xFE, 0x59, 0xFE, 0x74,
    0xFE, 0x25, 0x15, 0xFE, 0x22, 0x0A, 0xCB, 0x67, 0x15, 0x0B, 0x0C, 0x2A, 0xFE, 0xA7, 0x6A, 0xFE,
    0xFE, 0x26, 0xFE, 0xEB, 0x24, 0x19, 0x67, 0xDA, 0xFE, 0x27, 0xFE, 0x6D, 0x2B, 0x1A, 0x2D, 0x1B,
    0x94, 0xE2, 0xD5, 0xE3, 0x22, 0xFE, 0x55, 0xFE, 0x95, 0x28, 0x96, 0x23, 0x1F, 0xFE, 0x23, 0xFE,
    0xFE, 0xE5, 0x25, 0xFE, 0x46, 0x8A, 0x8B, 0x27, 0x22, 0x4B, 0x8C, 0x6A, 0xFE, 0x67, 0xAA, 0xFE,
    0x31, 0xFE, 0xD6, 0xFE, 0xFE, 0x33, 0xCC, 0xFE, 0x56, 0x4C, 0xFF, 0xCF, 0xFE, 0xFE, 0x4F, 0x75,
    0xFE, 0xFE, 0x29, 0xEC, 0xFE, 0xFE, 0x2A, 0xED, 0x69, 0x6A, 0x0F, 0xD0, 0x2C, 0x2D, 0x10, 0x11,
    0x9E, 0x24, 0x23, 0x9F, 0x64, 0xFE, 0xFE, 0xAB, 0x63, 0xFE, 0xFE, 0xAC, 0x5F, 0x6B, 0x6C, 0xA0,
    0xFE, 0xE6, 0xFE, 0x2B, 0x26, 0x99, 0x27, 0x9A, 0xFE, 0xE7, 0xFE, 0xAD, 0x6B, 0x5A, 0x6D, 0x9B,
    0xFE, 0xFE, 0xE9, 0x2C, 0xFE, 0xFE, 0xEA, 0x2D, 0x29, 0x2A, 0x8F, 0x90, 0x6C, 0x6D, 0x50, 0x91,
    0x32, 0xFE, 0xFE, 0xE0, 0xFE, 0x34, 0xFE, 0xDB, 0xFE, 0xFE, 0x35, 0xD1, 0x60, 0x5B, 0x51, 0xFF };

/* the DOS load-time passes on the material layer (wld.md): neighbour smoothing, then the 2 x 2 coalesce */
static void smooth_materials(uint8_t *L2) {
    int row, col;
    for (row = 1; row < 255; row++) for (col = 1; col < 255; col++) {
        int idx = row * 256 + col, c = L2[idx];
        if (MATERIAL_REMAP[c & 0x3F] == 0xFF) continue;
        {
            int w = L2[idx - 1], e = L2[idx + 1], n = L2[idx - 256], s = L2[idx + 256];
            if (w == e && w == n && w == s) L2[idx] = MATERIAL_BLEND[((w & 3) << 2) | (c & 3)];
        }
    }
    for (row = 0; row < 255; row++) {
        int guard = 0;
        col = 0;
        while (col < 255) {
            int idx = row * 256 + col, TL = L2[idx], TR = L2[idx + 1], BL = L2[idx + 256], BR = L2[idx + 257];
            int rTL = MATERIAL_REMAP[TL & 0x3F], rTR = MATERIAL_REMAP[TR & 0x3F], rBL = MATERIAL_REMAP[BL & 0x3F], rBR = MATERIAL_REMAP[BR & 0x3F];
            if (rTL != 0xFF && rTR != 0xFF && rBL != 0xFF && rBR != 0xFF) {
                int out = COALESCE_TILE[((rTL & 3) << 4) | ((rBL & 3) << 2) | (rTR & 3) | ((rBR & 3) << 6)];
                if (out == 0xFE && guard++ < 4) { L2[idx + 257] = (uint8_t)TR; continue; }
                if (out != 0xFF && out != 0xFE) L2[idx] = (uint8_t)out;
            }
            guard = 0;
            col++;
        }
    }
}

wld_t *wld_load(int number) {
    char name[16]; uint32_t size; uint8_t *b; wld_t *w; unsigned nx, ny, cx, cy, L, r;
    snprintf(name, sizeof name, "WLD.%03d", number);
    b = file_read(name, &size);
    if (!b) return NULL;
    nx = u32(b + 4); ny = u32(b + 8);
    if (size < 0x90 + 16 || nx != 2 || ny != 2) { free(b); return NULL; }
    w = calloc(1, sizeof *w);
    for (cy = 0; cy < ny; cy++) for (cx = 0; cx < nx; cx++) {
        unsigned off = u32(b + 0x90 + (cy * nx + cx) * 4);
        if (off + 22 + 4 * 16384 > size) continue;
        for (L = 0; L < 4; L++) for (r = 0; r < 128; r++)
            memcpy(w->l[L] + (size_t)(cy * 128 + r) * 256 + cx * 128, b + off + 22 + L * 16384 + r * 128, 128);
    }
    free(b);
    smooth_materials(w->l[2]);
    return w;
}

static float corner(const wld_t *w, int col, int row) {
    if (col < 0) col = 0;
    if (col > 255) col = 255;
    if (row < 0) row = 0;
    if (row > 255) row = 255;
    return (float)HEIGHT_CURVE[w->l[0][row * 256 + col] & 0x7F];
}

/* world z (south) is -DOS z; row = (65536 - dos z) / 256 = (65536 + wz) / 256 */
float wld_height(const wld_t *w, float wx, float wz) {
    float fx = wx / 256.f, fz = (65536.f + wz) / 256.f, u, v, hnw, hne, hsw, hse;
    int c = (int)floorf(fx), r = (int)floorf(fz);
    u = fx - c; v = fz - r;
    c &= 255; r &= 255;
    hnw = corner(w, c, r); hne = corner(w, c + 1, r); hsw = corner(w, c, r + 1); hse = corner(w, c + 1, r + 1);
    if (u >= v) return hnw + u * (hne - hnw) + v * (hse - hne);
    return hnw + v * (hsw - hnw) + u * (hse - hsw);
}
