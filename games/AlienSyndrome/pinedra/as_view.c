/* Alien Syndrome on the Pinedra GPU core: stage renderer, first step of the port.
 *
 * Draws a stage (scene file made by build-tools/rw2bench.py) with OpenGL 1.x through the Pinedra
 * runtime's SDL2, from the game's overhead camera. Two uses:
 *
 *   speed test:   AS_BENCH=<frames> as_view scene.bin     the same camera loop as build-tools/bench/swr_bench.c
 *   walk around:  as_view scene.bin [p1.bin [p2.bin [coll.bin]]]   left stick or d-pad runs player 1 around;
 *                                                          Start + Select for 2 s ends it
 *
 * p1.bin, p2.bin: skinned characters with their animations (build-tools/rwchar.py pack). Player 1 plays the
 * idle or run animation; player 2 stands at his start point. coll.bin: the stage's walls and floor
 * (build-tools/rwcoll.py); with it walls stop player 1 and so does the floor's edge.
 * AS_DEMO=1 moves player 1 without a pad; AS_DEMO=2 runs him at full speed into two walls.
 *
 * Environment: AS_W, AS_H (640x480), AS_SECS (walk-around time limit, 120), AS_VSYNC (0/1), AS_NOMIPS=1,
 * AS_SHOT=<prefix> (writes <prefix>NNNN.ppm at three points of the speed test), AS_NOMH=1 (no MiSTer library).
 *
 * Built for the MiSTer with -DMISTER_PINEDRA (pad through the hybrid library's Pinedra bridge); without it,
 * a PC build with plain SDL2 for checking the picture.
 */
#include <SDL2/SDL.h>
#include <GL/gl.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef MISTER_PINEDRA
#include "mister_hybrid.h"
#include "mister_pinedra.h"
#endif

#ifndef GL_UNSIGNED_SHORT_5_6_5
#define GL_UNSIGNED_SHORT_5_6_5 0x8363
#endif

typedef struct { float x, y, z, u, v; uint8_t r, g, b, a; } Vert;
typedef struct { uint16_t a, b, c; int16_t tex; } Tri;
typedef struct { int tex; uint32_t first, count; } Batch;      /* a run of indices with one texture */
typedef struct { uint32_t nv, nt; float bb[6]; Vert *v; uint16_t *idx; Batch *batch; uint32_t nbatch; } Mesh;

static GLuint *texid;
static Mesh *meshes;
static uint32_t ntex, nmesh;
static int W = 640, H = 480;
static const float znear = 20.0f, zfar = 30000.0f, fov_half_deg = 20.0f;
static unsigned long long tris_drawn, batches_drawn;

static void die(const char *m) { fprintf(stderr, "as_view: %s\n", m); exit(1); }

static double seconds(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

static int tri_cmp(const void *a, const void *b)
{
    return ((const Tri *)a)->tex - ((const Tri *)b)->tex;
}

/* Uploads an RGBA picture to the bound texture, with mip levels made by 2x2 averaging (the disc's textures
 * have none). The picture is overwritten. */
static void upload(uint8_t *px, uint32_t w, uint32_t h, int mips)
{
    uint32_t level = 0;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mips ? GL_LINEAR_MIPMAP_NEAREST : GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, (GLsizei)w, (GLsizei)h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    while (mips && (w > 1 || h > 1)) {
        uint32_t nw = w > 1 ? w / 2 : 1, nh = h > 1 ? h / 2 : 1, x, y, c;
        for (y = 0; y < nh; y++)
            for (x = 0; x < nw; x++) {
                uint32_t x0 = w > 1 ? x * 2 : 0, x1 = w > 1 ? x * 2 + 1 : 0;
                uint32_t y0 = h > 1 ? y * 2 : 0, y1 = h > 1 ? y * 2 + 1 : 0;
                for (c = 0; c < 4; c++)
                    px[(y * nw + x) * 4 + c] = (uint8_t)((px[(y0 * w + x0) * 4 + c] + px[(y0 * w + x1) * 4 + c]
                        + px[(y1 * w + x0) * 4 + c] + px[(y1 * w + x1) * 4 + c] + 2) >> 2);
            }
        w = nw; h = nh;
        glTexImage2D(GL_TEXTURE_2D, (GLint)++level, GL_RGBA, (GLsizei)w, (GLsizei)h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    }
}

/* ---- skinned characters (file made by build-tools/rwchar.py pack) ---- */
typedef struct { float x, y, z, u, v; uint8_t c[4]; uint8_t bone[4]; float w[4]; } CVert;
typedef struct { int32_t id; uint32_t flags; float inv[16]; } Bone;
typedef struct { float t, q[4], p[3]; } Key;
typedef struct { char name[32]; float dur; uint32_t *nkeys; Key **keys; } Anim;
typedef struct {
    uint32_t ntex, nv, nt, nb, na;
    GLuint *tex;
    uint32_t *alpha;
    CVert *v;
    Vert *out;                  /* the posed vertices, drawn */
    uint16_t *idx;
    Batch *batch;
    uint32_t nbatch;
    Bone *bone;
    Anim *anim;
    float (*mat)[12];           /* per bone: rows right, up, at, pos */
} Char;

#define RD(p, n, f) do { if (fread(p, 1, n, f) != (size_t)(n)) die("short character file"); } while (0)

static Char *load_char(const char *path, int mips)
{
    FILE *f = fopen(path, "rb");
    Char *c = calloc(1, sizeof(Char));
    char magic[4];
    uint32_t i, k;
    Tri *t;
    if (!f) die("cannot open character file");
    RD(magic, 4, f);
    if (memcmp(magic, "ASC1", 4)) die("not a character file");
    RD(&c->ntex, 20, f);
    c->tex = calloc(c->ntex ? c->ntex : 1, sizeof(GLuint));
    c->alpha = calloc(c->ntex ? c->ntex : 1, sizeof(uint32_t));
    glGenTextures((GLsizei)c->ntex, c->tex);
    for (i = 0; i < c->ntex; i++) {
        uint32_t hd[3];
        uint8_t *px;
        RD(hd, 12, f);
        px = malloc(hd[0] * hd[1] * 4);
        RD(px, hd[0] * hd[1] * 4, f);
        c->alpha[i] = hd[2];
        glBindTexture(GL_TEXTURE_2D, c->tex[i]);
        upload(px, hd[0], hd[1], mips);
        free(px);
    }
    c->v = malloc(c->nv * sizeof(CVert));
    c->out = malloc(c->nv * sizeof(Vert));
    RD(c->v, c->nv * sizeof(CVert), f);
    for (i = 0; i < c->nv; i++) {
        c->out[i].u = c->v[i].u; c->out[i].v = c->v[i].v;
        memcpy(&c->out[i].r, c->v[i].c, 4);
        c->out[i].a = 255;
    }
    t = malloc(c->nt * sizeof(Tri));
    RD(t, c->nt * sizeof(Tri), f);
    c->idx = malloc(c->nt * 3 * sizeof(uint16_t));
    c->batch = malloc((c->nt ? c->nt : 1) * sizeof(Batch));
    for (k = 0; k < c->nt; k++) {
        int tex = (t[k].tex >= 0 && (uint32_t)t[k].tex < c->ntex) ? t[k].tex : -1;
        c->idx[k * 3] = t[k].a; c->idx[k * 3 + 1] = t[k].b; c->idx[k * 3 + 2] = t[k].c;
        if (c->nbatch == 0 || c->batch[c->nbatch - 1].tex != tex) {
            c->batch[c->nbatch].tex = tex;
            c->batch[c->nbatch].first = k * 3;
            c->batch[c->nbatch].count = 0;
            c->nbatch++;
        }
        c->batch[c->nbatch - 1].count += 3;
    }
    free(t);
    c->bone = malloc(c->nb * sizeof(Bone));
    c->mat = malloc(c->nb * sizeof(*c->mat));
    RD(c->bone, c->nb * sizeof(Bone), f);
    c->anim = calloc(c->na ? c->na : 1, sizeof(Anim));
    for (i = 0; i < c->na; i++) {
        Anim *a = &c->anim[i];
        RD(a->name, 32, f);
        RD(&a->dur, 4, f);
        a->nkeys = malloc(c->nb * 4);
        a->keys = malloc(c->nb * sizeof(Key *));
        RD(a->nkeys, c->nb * 4, f);
        for (k = 0; k < c->nb; k++) {
            a->keys[k] = malloc(a->nkeys[k] * sizeof(Key));
            RD(a->keys[k], a->nkeys[k] * sizeof(Key), f);
        }
    }
    fclose(f);
    return c;
}

static const Anim *find_anim(const Char *c, const char *suffix)
{
    uint32_t i;
    size_t n = strlen(suffix);
    for (i = 0; i < c->na; i++) {
        size_t l = strlen(c->anim[i].name);
        if (l >= n && !strcmp(c->anim[i].name + l - n, suffix)) return &c->anim[i];
    }
    return c->na ? &c->anim[0] : NULL;
}

/* c = a * b for matrices of rows right, up, at, pos (RenderWare's row-vector convention) */
static void mat_mul(float *c, const float *a, const float *b)
{
    int i, j;
    for (i = 0; i < 4; i++)
        for (j = 0; j < 3; j++)
            c[i * 3 + j] = a[i * 3] * b[j] + a[i * 3 + 1] * b[3 + j] + a[i * 3 + 2] * b[6 + j] + (i == 3 ? b[9 + j] : 0.0f);
}

/* Poses the character: animation a at time t (seconds), turned by yaw degrees about Y and moved to pos. */
static void pose_char(Char *c, const Anim *a, float t, float yaw, const float *pos)
{
    float root[12], stack[16][12], parent[12], rad = yaw * 3.14159265f / 180.0f, cs = cosf(rad), sn = sinf(rad);
    uint32_t i, k;
    int sp = 0;
    /* rotation about Y: +z goes to (sin, 0, cos) */
    root[0] = cs; root[1] = 0; root[2] = -sn;
    root[3] = 0; root[4] = 1; root[5] = 0;
    root[6] = sn; root[7] = 0; root[8] = cs;
    root[9] = pos[0]; root[10] = pos[1]; root[11] = pos[2];
    memcpy(parent, root, sizeof parent);
    for (i = 0; i < c->nb; i++) {
        const Key *ks = a->keys[i], *k0 = ks, *k1 = ks;
        float q[4], p[3], local[12], fr = 0, l, dot;
        uint32_t n = a->nkeys[i];
        for (k = 1; k < n; k++)
            if (ks[k].t >= t) { k0 = &ks[k - 1]; k1 = &ks[k]; break; }
        if (k >= n) k0 = k1 = &ks[n - 1];
        if (k1->t > k0->t) fr = (t - k0->t) / (k1->t - k0->t);
        dot = k0->q[0] * k1->q[0] + k0->q[1] * k1->q[1] + k0->q[2] * k1->q[2] + k0->q[3] * k1->q[3];
        for (k = 0; k < 4; k++) q[k] = k0->q[k] + ((dot < 0 ? -k1->q[k] : k1->q[k]) - k0->q[k]) * fr;
        for (k = 0; k < 3; k++) p[k] = k0->p[k] + (k1->p[k] - k0->p[k]) * fr;
        l = 1.0f / sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
        q[0] *= l; q[1] *= l; q[2] *= l; q[3] *= l;
        local[0] = 1 - 2 * (q[1] * q[1] + q[2] * q[2]); local[1] = 2 * (q[0] * q[1] + q[3] * q[2]); local[2] = 2 * (q[0] * q[2] - q[3] * q[1]);
        local[3] = 2 * (q[0] * q[1] - q[3] * q[2]); local[4] = 1 - 2 * (q[0] * q[0] + q[2] * q[2]); local[5] = 2 * (q[1] * q[2] + q[3] * q[0]);
        local[6] = 2 * (q[0] * q[2] + q[3] * q[1]); local[7] = 2 * (q[1] * q[2] - q[3] * q[0]); local[8] = 1 - 2 * (q[0] * q[0] + q[1] * q[1]);
        local[9] = p[0]; local[10] = p[1]; local[11] = p[2];
        if ((c->bone[i].flags & 2) && sp < 16) memcpy(stack[sp++], parent, sizeof parent);
        mat_mul(c->mat[i], local, parent);
        if (c->bone[i].flags & 1) {
            if (sp > 0) memcpy(parent, stack[--sp], sizeof parent);
            else memcpy(parent, root, sizeof parent);
        } else memcpy(parent, c->mat[i], sizeof parent);
    }
    /* skin matrix = inverse bind * bone, then blend the vertices */
    for (i = 0; i < c->nb; i++) {
        const float *v = c->bone[i].inv;
        float inv[12] = { v[0], v[1], v[2], v[4], v[5], v[6], v[8], v[9], v[10], v[12], v[13], v[14] }, m[12];
        mat_mul(m, inv, c->mat[i]);
        memcpy(c->mat[i], m, sizeof m);
    }
    for (i = 0; i < c->nv; i++) {
        const CVert *v = &c->v[i];
        float x = 0, y = 0, z = 0;
        for (k = 0; k < 4; k++) {
            const float *m = c->mat[v->bone[k]], w = v->w[k];
            if (w == 0.0f) continue;
            x += w * (v->x * m[0] + v->y * m[3] + v->z * m[6] + m[9]);
            y += w * (v->x * m[1] + v->y * m[4] + v->z * m[7] + m[10]);
            z += w * (v->x * m[2] + v->y * m[5] + v->z * m[8] + m[11]);
        }
        c->out[i].x = x; c->out[i].y = y; c->out[i].z = z;
    }
}

static void draw_char(const Char *c)
{
    uint32_t k;
    glEnable(GL_TEXTURE_2D);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glVertexPointer(3, GL_FLOAT, sizeof(Vert), &c->out[0].x);
    glTexCoordPointer(2, GL_FLOAT, sizeof(Vert), &c->out[0].u);
    glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Vert), &c->out[0].r);
    for (k = 0; k < c->nbatch; k++) {
        const Batch *b = &c->batch[k];
        if (b->tex < 0) glDisable(GL_TEXTURE_2D);
        else {
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, c->tex[b->tex]);
            if (c->alpha[b->tex]) { glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0.5f); }
            else glDisable(GL_ALPHA_TEST);
        }
        glDrawElements(GL_TRIANGLES, (GLsizei)b->count, GL_UNSIGNED_SHORT, c->idx + b->first);
        tris_drawn += b->count / 3;
        batches_drawn++;
    }
    glDisable(GL_ALPHA_TEST);
    glEnable(GL_TEXTURE_2D);
    glDisableClientState(GL_VERTEX_ARRAY);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_COLOR_ARRAY);
}

static void load(const char *path, int mips)
{
    FILE *f = fopen(path, "rb");
    char magic[4];
    uint32_t i, k;
    if (!f) die("cannot open scene file");
    if (fread(magic, 1, 4, f) != 4 || memcmp(magic, "ASB1", 4)) die("not a scene file");
    if (fread(&ntex, 4, 1, f) != 1 || fread(&nmesh, 4, 1, f) != 1) die("short file");
    texid = calloc(ntex ? ntex : 1, sizeof(GLuint));
    meshes = calloc(nmesh, sizeof(Mesh));
    glGenTextures((GLsizei)ntex, texid);
    for (i = 0; i < ntex; i++) {
        uint32_t w, h, n;
        uint16_t *src;
        uint8_t *px;
        if (fread(&w, 4, 1, f) != 1 || fread(&h, 4, 1, f) != 1) die("short file");
        n = w * h;
        src = malloc(n * 2);
        px = malloc(n * 4);
        if (fread(src, 2, n, f) != n) die("short file");
        for (k = 0; k < n; k++) {
            uint16_t c = src[k];
            px[k * 4] = (uint8_t)(((c >> 11) * 255 + 15) / 31);
            px[k * 4 + 1] = (uint8_t)((((c >> 5) & 63) * 255 + 31) / 63);
            px[k * 4 + 2] = (uint8_t)(((c & 31) * 255 + 15) / 31);
            px[k * 4 + 3] = 255;
        }
        free(src);
        glBindTexture(GL_TEXTURE_2D, texid[i]);
        upload(px, w, h, mips);
        free(px);
    }
    for (i = 0; i < nmesh; i++) {
        Mesh *m = &meshes[i];
        Tri *t;
        if (fread(&m->nv, 4, 1, f) != 1 || fread(&m->nt, 4, 1, f) != 1 || fread(m->bb, 4, 6, f) != 6) die("short file");
        m->v = malloc(m->nv * sizeof(Vert));
        t = malloc(m->nt * sizeof(Tri));
        if (fread(m->v, sizeof(Vert), m->nv, f) != m->nv || fread(t, sizeof(Tri), m->nt, f) != m->nt) die("short file");
        /* PS2 vertex colors: 128 is full brightness. GL cannot go above 1.0, so brighter ones are clamped. */
        for (k = 0; k < m->nv; k++) {
            Vert *v = &m->v[k];
            v->r = (uint8_t)(v->r >= 128 ? 255 : v->r * 2);
            v->g = (uint8_t)(v->g >= 128 ? 255 : v->g * 2);
            v->b = (uint8_t)(v->b >= 128 ? 255 : v->b * 2);
            v->a = 255;
        }
        /* one draw call per texture */
        qsort(t, m->nt, sizeof(Tri), tri_cmp);
        m->idx = malloc(m->nt * 3 * sizeof(uint16_t));
        m->batch = malloc((m->nt ? m->nt : 1) * sizeof(Batch));
        for (k = 0; k < m->nt; k++) {
            int tex = (t[k].tex >= 0 && (uint32_t)t[k].tex < ntex) ? t[k].tex : -1;
            m->idx[k * 3] = t[k].a; m->idx[k * 3 + 1] = t[k].b; m->idx[k * 3 + 2] = t[k].c;
            if (m->nbatch == 0 || m->batch[m->nbatch - 1].tex != tex) {
                m->batch[m->nbatch].tex = tex;
                m->batch[m->nbatch].first = k * 3;
                m->batch[m->nbatch].count = 0;
                m->nbatch++;
            }
            m->batch[m->nbatch - 1].count += 3;
        }
        free(t);
    }
    fclose(f);
}

/* ---- camera ---- */
static float eye[3], rgt[3], up[3], fwd[3];

static void norm(float *v)
{
    float l = 1.0f / sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    v[0] *= l; v[1] *= l; v[2] *= l;
}

static void cross(float *o, const float *a, const float *b)
{
    o[0] = a[1] * b[2] - a[2] * b[1];
    o[1] = a[2] * b[0] - a[0] * b[2];
    o[2] = a[0] * b[1] - a[1] * b[0];
}

static void look(const float *e, const float *target)
{
    float wup[3] = { 0, 1, 0 };
    float m[16];
    eye[0] = e[0]; eye[1] = e[1]; eye[2] = e[2];
    fwd[0] = target[0] - e[0]; fwd[1] = target[1] - e[1]; fwd[2] = target[2] - e[2];
    norm(fwd);
    /* right-handed, as the game shows it: looking toward -z, +x is on the right of the screen (the stick's
     * left moves the player toward -x). swr_bench.c has it the other way round and draws a mirror image. */
    cross(rgt, fwd, wup);
    norm(rgt);
    cross(up, rgt, fwd);
    /* GL eye space: x = right, y = up, z = -forward (column-major) */
    m[0] = rgt[0]; m[4] = rgt[1]; m[8] = rgt[2];   m[12] = -(rgt[0] * e[0] + rgt[1] * e[1] + rgt[2] * e[2]);
    m[1] = up[0];  m[5] = up[1];  m[9] = up[2];    m[13] = -(up[0] * e[0] + up[1] * e[1] + up[2] * e[2]);
    m[2] = -fwd[0]; m[6] = -fwd[1]; m[10] = -fwd[2]; m[14] = fwd[0] * e[0] + fwd[1] * e[1] + fwd[2] * e[2];
    m[3] = 0; m[7] = 0; m[11] = 0; m[15] = 1;
    glMatrixMode(GL_MODELVIEW);
    glLoadMatrixf(m);
}

static void projection(void)
{
    float ky = tanf(fov_half_deg * 3.14159265f / 180.0f), kx = ky * (float)W / (float)H;
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glFrustum(-kx * znear, kx * znear, -ky * znear, ky * znear, znear, zfar);
}

/* 1 if the box is entirely outside one frustum plane */
static int box_outside(const float *bb)
{
    int i, out_n = 0, out_l = 0, out_r = 0, out_t = 0, out_b = 0;
    float ky = tanf(fov_half_deg * 3.14159265f / 180.0f), kx = ky * (float)W / (float)H;
    for (i = 0; i < 8; i++) {
        float x = bb[(i & 1) ? 3 : 0] - eye[0], y = bb[(i & 2) ? 4 : 1] - eye[1], z = bb[(i & 4) ? 5 : 2] - eye[2];
        float cx = x * rgt[0] + y * rgt[1] + z * rgt[2];
        float cy = x * up[0] + y * up[1] + z * up[2];
        float cz = x * fwd[0] + y * fwd[1] + z * fwd[2];
        out_n += cz < znear;
        out_l += cx < -cz * kx;
        out_r += cx > cz * kx;
        out_b += cy < -cz * ky;
        out_t += cy > cz * ky;
    }
    return out_n == 8 || out_l == 8 || out_r == 8 || out_t == 8 || out_b == 8;
}

static void draw_scene(void)
{
    uint32_t i, k;
    int bound = -2;
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    for (i = 0; i < nmesh; i++) {
        const Mesh *m = &meshes[i];
        if (box_outside(m->bb)) continue;
        glVertexPointer(3, GL_FLOAT, sizeof(Vert), &m->v[0].x);
        glTexCoordPointer(2, GL_FLOAT, sizeof(Vert), &m->v[0].u);
        glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Vert), &m->v[0].r);
        for (k = 0; k < m->nbatch; k++) {
            const Batch *b = &m->batch[k];
            if (b->tex != bound) {
                if (b->tex < 0) glDisable(GL_TEXTURE_2D);
                else {
                    if (bound < 0) glEnable(GL_TEXTURE_2D);
                    glBindTexture(GL_TEXTURE_2D, texid[b->tex]);
                }
                bound = b->tex;
            }
            glDrawElements(GL_TRIANGLES, (GLsizei)b->count, GL_UNSIGNED_SHORT, m->idx + b->first);
            tris_drawn += b->count / 3;
            batches_drawn++;
        }
    }
    glDisableClientState(GL_VERTEX_ARRAY);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_COLOR_ARRAY);
}

/* a marker where the player would stand: an upright diamond of the player's radius (135) */
static void draw_marker(const float *p)
{
    static const float r = 135.0f;
    int i;
    glDisable(GL_TEXTURE_2D);
    glBegin(GL_TRIANGLES);
    for (i = 0; i < 4; i++) {
        float a0 = (float)i * 1.5707963f, a1 = a0 + 1.5707963f;
        glColor3f(1.0f, 0.85f, 0.2f);
        glVertex3f(p[0], p[1] + 2 * r, p[2]);
        glColor3f(0.9f, 0.3f, 0.1f);
        glVertex3f(p[0] + r * cosf(a0), p[1] + r, p[2] + r * sinf(a0));
        glVertex3f(p[0] + r * cosf(a1), p[1] + r, p[2] + r * sinf(a1));
        glColor3f(0.5f, 0.1f, 0.05f);
        glVertex3f(p[0], p[1], p[2]);
        glColor3f(0.9f, 0.3f, 0.1f);
        glVertex3f(p[0] + r * cosf(a1), p[1] + r, p[2] + r * sinf(a1));
        glVertex3f(p[0] + r * cosf(a0), p[1] + r, p[2] + r * sinf(a0));
    }
    glEnd();
    glEnable(GL_TEXTURE_2D);
}

static void write_ppm(const char *prefix, int frame)
{
    char name[512];
    unsigned char *buf = malloc((size_t)W * H * 4);
    FILE *f;
    int y, x;
    snprintf(name, sizeof name, "%s%04d.ppm", prefix, frame);
    glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, buf);
    f = fopen(name, "wb");
    if (f) {
        fprintf(f, "P6\n%d %d\n255\n", W, H);
        for (y = H - 1; y >= 0; y--)
            for (x = 0; x < W; x++) fwrite(buf + ((size_t)y * W + x) * 4, 1, 3, f);
        fclose(f);
    }
    free(buf);
}

/* ---- collision: the stage's wall and floor worlds (build-tools/rwcoll.py) ---- */
static float *coll;                 /* 9 floats per triangle, walls first */
static uint32_t nwall, nfloor;

static void load_coll(const char *path)
{
    FILE *f = fopen(path, "rb");
    char magic[4];
    uint32_t n[2];
    if (!f) return;
    if (fread(magic, 1, 4, f) == 4 && !memcmp(magic, "ASW1", 4) && fread(n, 4, 2, f) == 2) {
        coll = malloc((size_t)(n[0] + n[1]) * 36);
        if (fread(coll, 36, n[0] + n[1], f) == n[0] + n[1]) { nwall = n[0]; nfloor = n[1]; }
    }
    fclose(f);
}

static float dot3(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

/* closest point of triangle t to p (Ericson, Real-Time Collision Detection 5.1.5) */
static void closest_on_tri(float *o, const float *p, const float *t)
{
    const float *a = t, *b = t + 3, *c = t + 6;
    float ab[3], ac[3], ap[3], bp[3], cp[3], d1, d2, d3, d4, d5, d6, va, vb, vc, v, w, den;
    int i;
    for (i = 0; i < 3; i++) { ab[i] = b[i] - a[i]; ac[i] = c[i] - a[i]; ap[i] = p[i] - a[i]; bp[i] = p[i] - b[i]; cp[i] = p[i] - c[i]; }
    d1 = dot3(ab, ap); d2 = dot3(ac, ap);
    if (d1 <= 0 && d2 <= 0) { memcpy(o, a, 12); return; }
    d3 = dot3(ab, bp); d4 = dot3(ac, bp);
    if (d3 >= 0 && d4 <= d3) { memcpy(o, b, 12); return; }
    vc = d1 * d4 - d3 * d2;
    if (vc <= 0 && d1 >= 0 && d3 <= 0) { v = d1 / (d1 - d3); for (i = 0; i < 3; i++) o[i] = a[i] + v * ab[i]; return; }
    d5 = dot3(ab, cp); d6 = dot3(ac, cp);
    if (d6 >= 0 && d5 <= d6) { memcpy(o, c, 12); return; }
    vb = d5 * d2 - d1 * d6;
    if (vb <= 0 && d2 >= 0 && d6 <= 0) { w = d2 / (d2 - d6); for (i = 0; i < 3; i++) o[i] = a[i] + w * ac[i]; return; }
    va = d3 * d6 - d5 * d4;
    if (va <= 0 && (d4 - d3) >= 0 && (d5 - d6) >= 0) {
        w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        for (i = 0; i < 3; i++) o[i] = b[i] + w * (c[i] - b[i]);
        return;
    }
    den = 1.0f / (va + vb + vc); v = vb * den; w = vc * den;
    for (i = 0; i < 3; i++) o[i] = a[i] + ab[i] * v + ac[i] * w;
}

/* The game's wall rule (docs/logic_stage_player.md): a sphere of the player's radius, centered one radius
 * above the feet, is pushed out of the wall model with y ignored. Returns the number of pushes. */
static int push_out_of_walls(float *pos, float radius)
{
    int pass, hits = 0;
    uint32_t i;
    for (pass = 0; pass < 3; pass++) {
        int any = 0;
        for (i = 0; i < nwall; i++) {
            float c[3] = { pos[0], pos[1] + radius, pos[2] }, q[3], dx, dz, d2, d;
            closest_on_tri(q, c, coll + i * 9);
            dx = c[0] - q[0]; dz = c[2] - q[2];
            d2 = dx * dx + (c[1] - q[1]) * (c[1] - q[1]) + dz * dz;
            if (d2 >= radius * radius) continue;
            d = sqrtf(dx * dx + dz * dz);
            if (d < 0.001f) continue;                /* center on the wall's plane: the caller steps back */
            pos[0] += dx / d * (radius - sqrtf(d2));
            pos[2] += dz / d * (radius - sqrtf(d2));
            any = 1; hits++;
        }
        if (!any) break;
    }
    return hits;
}

/* is there floor under the point? (x and z inside a floor triangle) */
static int over_floor(const float *pos)
{
    uint32_t i;
    for (i = nwall; i < nwall + nfloor; i++) {
        const float *t = coll + i * 9;
        float s1 = (t[3] - t[0]) * (pos[2] - t[2]) - (t[5] - t[2]) * (pos[0] - t[0]);
        float s2 = (t[6] - t[3]) * (pos[2] - t[5]) - (t[8] - t[5]) * (pos[0] - t[3]);
        float s3 = (t[0] - t[6]) * (pos[2] - t[8]) - (t[2] - t[8]) * (pos[0] - t[6]);
        if ((s1 >= 0 && s2 >= 0 && s3 >= 0) || (s1 <= 0 && s2 <= 0 && s3 <= 0)) return 1;
    }
    return nfloor == 0;
}

int main(int argc, char **argv)
{
    const char *e, *shot = getenv("AS_SHOT");
    int bench = (e = getenv("AS_BENCH")) ? atoi(e) : 0;
    int mips = getenv("AS_NOMIPS") == NULL;
    int vsync = (e = getenv("AS_VSYNC")) ? atoi(e) : !bench;
    double limit = (e = getenv("AS_SECS")) ? atof(e) : 120.0;
    double t0, tprev, tlast, worst = 0, quit_hold = 0;
    float target[3] = { 0.0f, 0.0f, 225.0f };       /* stage 0's start point */
    int frame = 0, running = 1, mh = 0, lastn = 0, nchar = 0, moving = 0, demo = getenv("AS_DEMO") != NULL;
    int wall_hits = 0, edge_stops = 0, demo_far = (e = getenv("AS_DEMO")) && atoi(e) == 2;
    Char *chr[2] = { NULL, NULL };
    float yaw = 0.0f, anim_t[2] = { 0.0f, 0.0f };
    float dist = (e = getenv("AS_DIST")) ? (float)atof(e) : 1750.0f;       /* camera distance; the game starts at 1750 */
    const float p2pos[3] = { 135.0f, 0.0f, 225.0f };
    SDL_Window *win;
    SDL_GLContext gl;
    GLenum err;

    if (argc < 2) die("usage: as_view scene.bin   (see the top of as_view.c for the environment switches)");
    if ((e = getenv("AS_W"))) W = atoi(e);
    if ((e = getenv("AS_H"))) H = atoi(e);
    setvbuf(stdout, NULL, _IOLBF, 0);

#ifdef MISTER_PINEDRA
    if (!getenv("AS_NOMH")) {
        mh = MH_Open();
        printf("as_view: MiSTer library %s\n", mh ? "open" : "not open (no pad)");
    }
#endif
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) die(SDL_GetError());
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 16);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
#ifdef MISTER_PINEDRA
    win = SDL_CreateWindow("Alien Syndrome", 0, 0, W, H, SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN);
#else
    win = SDL_CreateWindow("Alien Syndrome", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, W, H, SDL_WINDOW_OPENGL);
#endif
    gl = win ? SDL_GL_CreateContext(win) : NULL;
    if (!gl) die(SDL_GetError());
    SDL_GL_SetSwapInterval(vsync);
    printf("as_view: GL %s, %s, %dx%d, vsync %d, mips %d\n", (const char *)glGetString(GL_VERSION),
        (const char *)glGetString(GL_RENDERER), W, H, vsync, mips);

    t0 = seconds();
    load(argv[1], mips);
    err = glGetError();
    printf("as_view: %u textures, %u meshes loaded in %.2f s, GL error %04x\n", ntex, nmesh, seconds() - t0, (unsigned)err);
    for (nchar = 0; nchar < 2 && nchar + 2 < argc; nchar++) {
        chr[nchar] = load_char(argv[nchar + 2], mips);
        printf("as_view: character %d: %u vertices, %u triangles, %u bones, %u animations, GL error %04x\n", nchar,
            chr[nchar]->nv, chr[nchar]->nt, chr[nchar]->nb, chr[nchar]->na, (unsigned)glGetError());
    }

    if (argc > 4) {
        load_coll(argv[4]);
        printf("as_view: collision: %u wall triangles, %u floor triangles\n", nwall, nfloor);
    }

    glViewport(0, 0, W, H);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDisable(GL_CULL_FACE);
    glDisable(GL_LIGHTING);
    glEnable(GL_TEXTURE_2D);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    projection();

    t0 = tprev = tlast = seconds();
    while (running) {
        SDL_Event ev;
        double now;
        float cam[3], look_at[3], fdt = (float)(seconds() - tprev);
        if (fdt > 0.1f) fdt = 0.1f;
        while (SDL_PollEvent(&ev))
            if (ev.type == SDL_QUIT || (ev.type == SDL_KEYDOWN && ev.key.keysym.sym == SDLK_ESCAPE)) running = 0;

        if (bench) {
            float ang = (float)frame * (6.2831853f / 600.0f);
            target[0] = 2800.0f * cosf(ang); target[1] = 0.0f; target[2] = 2200.0f * sinf(ang) - 1000.0f;
            yaw = -ang * 180.0f / 3.14159265f;
            moving = 1;
        } else {
            float mx = 0, mz = 0, dt = (float)((seconds() - tprev) * 60.0);
            if (dt > 4.0f) dt = 4.0f;
#ifdef MISTER_PINEDRA
            if (mh) {
                mh_input in;
                MH_ReadInput(&in);
                mx = in.analog_lx[0] / 127.0f; mz = in.analog_ly[0] / 127.0f;
                if (fabsf(mx) < 0.43f && fabsf(mz) < 0.43f) mx = mz = 0;     /* the game's dead zone, 55 of 128 */
                if (in.joystick[0] & MH_JOY_LEFT) mx = -1;
                if (in.joystick[0] & MH_JOY_RIGHT) mx = 1;
                if (in.joystick[0] & MH_JOY_UP) mz = -1;
                if (in.joystick[0] & MH_JOY_DOWN) mz = 1;
                if ((in.joystick[0] & (MH_JOY_BUTTON(6) | MH_JOY_BUTTON(7))) == (MH_JOY_BUTTON(6) | MH_JOY_BUTTON(7))) {
                    if (quit_hold == 0) quit_hold = seconds();
                    else if (seconds() - quit_hold > 2) running = 0;
                } else quit_hold = 0;
                if (!MH_CheckAlive()) running = 0;
            }
#else
            {
                const Uint8 *k = SDL_GetKeyboardState(NULL);
                mx = (float)(k[SDL_SCANCODE_RIGHT] - k[SDL_SCANCODE_LEFT]);
                mz = (float)(k[SDL_SCANCODE_DOWN] - k[SDL_SCANCODE_UP]);
            }
#endif
            if (demo) {          /* no pad: run to the right for 3 s, then toward the camera, then stand */
                double s = seconds() - t0;
                if (demo_far) { mx = s < 12 ? 1.0f : 0.0f; mz = (s >= 12 && s < 24) ? -1.0f : 0.0f; }   /* into two walls */
                else { mx = s < 4 ? 0.25f : 0.0f; mz = (s >= 4 && s < 8) ? 0.25f : 0.0f; }
                if (frame % 60 == 0) printf("as_view: demo %.1f s  at %.0f %.0f  wall pushes %d, edge stops %d\n", s,
                    target[0], target[2], wall_hits, edge_stops);
            }
            {
                float l = sqrtf(mx * mx + mz * mz);
                if (l > 1) { mx /= l; mz /= l; l = 1; }
                float good[3] = { target[0], target[1], target[2] };
                target[0] += mx * 7.0f * dt;         /* the player's run speed: 7 units per 1/60 s */
                target[2] += mz * 7.0f * dt;
                if (coll) {
                    wall_hits += push_out_of_walls(target, 135.0f);
                    /* the game lets the player fall into a pit and lose a life; until that exists the edge blocks */
                    if (!over_floor(target)) { memcpy(target, good, sizeof good); edge_stops++; }
                }
                moving = l > 0;
                /* the game's move angle: 0 = up the screen (-z), 90 = left; the body is turned 180 more */
                if (moving) yaw = atan2f(-mx, -mz) * 180.0f / 3.14159265f + 180.0f;
            }
        }
        tprev = seconds();
        if (bench) {
            cam[0] = target[0]; cam[1] = target[1] + 2400.0f; cam[2] = target[2] + 1000.0f;
            look_at[0] = target[0]; look_at[1] = target[1]; look_at[2] = target[2];
        } else {
            /* the game's camera: pitch 300 degrees, yaw 0, 1750 units from the player (a sphere of radius 135) */
            look_at[0] = target[0]; look_at[1] = target[1] + 135.0f; look_at[2] = target[2];
            cam[0] = look_at[0]; cam[1] = look_at[1] + dist * 0.8660254f; cam[2] = look_at[2] + dist * 0.5f;
        }

        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        look(cam, look_at);
        draw_scene();
        if (nchar > 0) {
            const Anim *a = find_anim(chr[0], moving ? "_20" : "_00");      /* run, idle */
            anim_t[0] = fmodf(anim_t[0] + fdt, a->dur);
            pose_char(chr[0], a, anim_t[0], yaw, target);
            draw_char(chr[0]);
        }
        if (nchar > 1) {
            const Anim *a = find_anim(chr[1], "_00");
            anim_t[1] = fmodf(anim_t[1] + fdt, a->dur);
            pose_char(chr[1], a, anim_t[1], 180.0f, p2pos);
            draw_char(chr[1]);
        }
        if (!bench && nchar == 0) draw_marker(target);
        if (shot && bench && (frame == 0 || frame == bench / 4 || frame == bench / 2)) {
            glFinish();
            write_ppm(shot, frame);
        }
#ifdef MISTER_PINEDRA
        if (mh) MH_PndOverlay(W, H);
#endif
        SDL_GL_SwapWindow(win);
        frame++;

        now = seconds();
        if (now - tprev > worst && frame > 1) worst = now - tprev;
        if (now - tlast >= 2.0) {
            printf("as_view: %.2f ms/frame (%.1f fps), worst %.1f ms\n", (now - tlast) * 1000.0 / (frame - lastn),
                (frame - lastn) / (now - tlast), worst * 1000.0);
            tlast = now; lastn = frame; worst = 0;
        }
        if (bench ? frame >= bench : now - t0 >= limit) running = 0;
    }
    glFinish();
    {
        double secs = seconds() - t0;
        printf("%dx%d  %d frames in %.2f s  = %.1f fps  (%.2f ms/frame)  avg %.0f triangles in %.0f draw calls per frame, GL error %04x\n",
            W, H, frame, secs, frame / secs, secs * 1000.0 / frame, (double)tris_drawn / frame,
            (double)batches_drawn / frame, (unsigned)glGetError());
    }
    SDL_GL_DeleteContext(gl);
    SDL_DestroyWindow(win);
    SDL_Quit();
#ifdef MISTER_PINEDRA
    if (mh) MH_Close();
#endif
    return 0;
}
