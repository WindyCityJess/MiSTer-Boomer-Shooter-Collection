/* Alien Syndrome on the Pinedra GPU core: the port's program.
 *
 *   as_view <data folder> [stage]
 *
 * Plays a stage of the game from the data files made by build-tools/make_port_data.py, drawn with OpenGL 1.x
 * through the Pinedra runtime's SDL2. The rules, numbers and tables are the game's own, as worked out in docs/
 * (logic_stage_player.md, logic_stage_player_2.md, logic_weapons.md, logic_enemies_stage0.md); angles are the
 * game's (0 = up the screen, toward -z; 90 = left), and one logic step is 1/60 s.
 *
 * Pad (MISTER_HYBRID_JN="R,B,A,L,Y,X,Select,Start"): left stick or d-pad moves (the d-pad always runs), right
 * stick fires in its direction, A fires the way the player faces, B fires and keeps the facing, R starts the
 * option attack, Start on the second pad joins player 2, Start in the game pauses; Start + Select held for 2 s
 * ends the program. In the menus A, R or Start is OK and B is back. AS_PADLOG=1 prints what the game reads from pad 1 twice a second;
 * AS_PADLOG=2 also both pads' joystick words and sticks as the library hands them over (which MiSTer player a pad came in as).
 * PC build: arrows move, W A S D fire, Space = A, left Shift = B, E = R, Enter = Start, Escape ends.
 *
 * Environment: AS_W, AS_H (640x480), AS_SECS (time limit of the run), AS_VSYNC (0/1), AS_NOMIPS=1, AS_NOMH=1,
 * AS_DIFF (difficulty 0-3, default 1), AS_GOD=1 (no damage), AS_POS=x,z (start point), AS_WEAPON=n, AS_STAGE=n,
 * AS_BOSS=1 (start in the boss room), AS_BOSSHP=n, AS_NOBOSS=1, AS_QUOTA=n, AS_OPTIONS=1,
 * AS_SCRIPT="frames:mx,mz,fx,fz[,buttons];..." (scripted pad for tests: sticks -1..1, buttons 1 A + 2 B + 4 R + 8 Start + 16 L),
 * AS_DMG=n (the players' damage times n), AS_SHOT=<prefix> and
 * AS_SHOTAT="f1,f2,..." (writes <prefix>NNNNN.ppm at those logic frames), AS_NOENEMY=1, AS_NOSOUND=1.
 * AS_NODEMO=1 (no demos; they are also off under AS_SCRIPT unless AS_DEMO=1), AS_SCENE=4..8 (starts with that scene:
 * approach, escape, ending 1, ending 2, staff roll), AS_NOMORPH=1, AS_MORPHLOG=1, AS_OLDHUD=1, AS_AUTOPILOT=1 (a test player, as_auto.h), AS_NOTIMER=1,
 * AS_CHAR=1 (player 1 as Marie), AS_SHIELD=1, AS_W6=1, AS_DECALS=n, AS_MEMLOG=1 (what is loaded and the
 * memory held, at each stage or room change), AS_LOADTEST=1 (loads every stage and boss room twice and ends),
 * AS_NOGC=1 (keeps everything loaded, as before), AS_FULLBLAST=1 (the game's count of blast layers), AS_FULLFX=1 (MiSTer
 * build: every effect as the PC build draws it; 2: the death demos at the "light blast" level), AS_LIGHTFX=1 (PC build:
 * the effects as the MiSTer build draws them), AS_FILLSTAT=1 (the effects' summed screen area a frame), AS_SELOG=1 (which
 * sound effects were played; 2: also every sound and music request with its logic frame, volume and pitch),
 * AS_SEVOL / AS_MUSVOL (of 256), AS_GRABTEST=1 (shows the screen copy the dissolves use).
 * Two-player tests: AS_2P=1 (player 2 in the game from the start), AS_SCRIPT2 (as AS_SCRIPT, for pad 2),
 * AS_P2OUT=<frame> (player 2 out of lives from that frame), AS_LIVES=n (lives at the start).
 *
 * Built for the MiSTer with -DMISTER_PINEDRA (pad through the hybrid library's Pinedra bridge); without it,
 * a PC build with plain SDL2 for checking the picture.
 */
#ifndef MISTER_PINEDRA
#define GL_GLEXT_PROTOTYPES 1                   /* the PC build's AS_DRAWSTAT counts written pixels with occlusion queries */
#endif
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

#define PI 3.14159265f
#define RAD(d) ((d) * (PI / 180.0f))
#define PRADIUS 135.0f

typedef struct { float x, y, z, u, v; uint8_t r, g, b, a; } Vert;
typedef struct { uint16_t a, b, c; int16_t tex; } Tri;
typedef struct { int tex; uint32_t first, count; float bb[6]; int boxed; uint32_t nlong; float cen[3]; uint32_t sub0, nsub; } Batch;   /* a run of indices with one texture (and, in a split scene, its box; in a room, its triangles' middle and its parts by place) */
typedef struct { uint32_t first, count; float bb[6]; } SubB;       /* a room's run, cut by place: the indices of one cell of the floor plan and their box */
typedef struct { uint32_t nv, nt; float bb[6]; Vert *v; uint16_t *idx; Batch *batch; uint32_t nbatch; SubB *sub; } Mesh;

static GLuint *texid;
static uint8_t *tex_blend;              /* per scene texture: it has transparent texels (a grating floor) and is blended */
static Mesh *meshes;
static uint32_t ntex, nmesh;
static int W = 640, H = 480, mips = 1;
static const float znear = 20.0f;
static float zfar = 30000.0f;
/* The game view's vertical half angle. The game's camera has the view window (0.5, 0.375) (read in the running
 * original: its RwCamera at 0x4FCF20, +0x68 / +0x6C; the boss fights' resting camera distances fit it to 0.1 %,
 * as-compare/camsim.py): atan 0.375 = 20.556 degrees, the same as the demos' cameras. The port had 20 degrees: a
 * picture 3 % too large (a stage picture's edges were 5 to 6 pixels out; with 20.556 they are within one).
 * AS_FOV changes it for a test. */
static float game_fov = 20.556f, fov_half_deg = 20.556f;
static unsigned long long tris_drawn, batches_drawn;
static unsigned long long begins_drawn;         /* glBegin .. glEnd groups (the effects, the HUD): draw calls too, counted apart */
#define glBegin(mode) (begins_drawn++, (glBegin)(mode))
/* AS_SPIKELOG=1 (a test, both builds): one line for every drawn frame that took over 30 ms (AS_SPIKELOG=<ms> for
 * another limit): where its time went (logic, of it the autopilot; the world's drawing; the HUD; the buffer swap) and
 * what it held: logic steps, particles, floor marks, shots, enemies, draw calls, glBegin groups, triangles, the
 * effects' quads and blended screen area, and how many files were opened, textures uploaded and models loaded in it. */
static int spike_ms, spike_files, spike_uploads, spike_models;
static double spike_t_auto, t_auto;             /* the autopilot's time: this frame's, this log period's (part of the logic time) */
static float fx_fill_last[3];                   /* the last frame's effect areas (floor marks, blended, added), in screens */
static int fx_quads_last;
static double t_pose, t_draw, t_logic, t_scene, t_swap;        /* where a frame's time goes (seconds, per log period) */
static unsigned n_pose, n_skin, n_skin_verts, n_keys;
static const char *datadir = ".";
static unsigned rng = 12345;

static void die(const char *m) { fprintf(stderr, "as_view: %s\n", m); exit(1); }

static double seconds(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

static float frand(void)                    /* 0..1 */
{
    rng = rng * 1664525u + 1013904223u;
    return (float)(rng >> 8) / 16777216.0f;
}

/* AS_DRAWSTAT=1 (a test): what a frame's picture is made of, by kind of drawing, printed once every 60 drawn frames as
 * averages per frame: triangles sent, draw calls, "sent" = the screen area of the triangles that are rasterized (after
 * the back-face test and cut to the screen; worked out on the processor, in screens: 1.00 = every pixel once) and, on
 * the PC build, "written" = the pixels that passed the depth and alpha tests (occlusion queries, in screens too).
 * sent - written = pixels the depth or alpha test threw away after they were rasterized. The effects and the HUD are
 * drawn with glBegin: only their written pixels are counted.
 * AS_DRAWSKIP=<bits> (a test, changes the picture): leaves kinds out, bit n = kind n of the list below (1 the room's
 * solid pass, 2 its blended pass, 4 the boss's solid parts, 8 its see-through parts, 16 its second passes, 32 / 64 /
 * 128 the same for all other models, 256 the effects, 512 the HUD): the time a kind costs on the MiSTer is the frame
 * time with it minus the frame time without it.
 * AS_FXSKIP=<bits> (a test, changes the picture): leaves parts of the effects pass out: 1 the blob shadows, 2 the
 * players' shots, 4 the floor marks, 8 the particles blended normally, 16 the particles added as light, 32 debris,
 * numbered buffers and thin lines, 64 the bursts of the fx list, 128 the enemies' shots, 256 boss lights, bomb and
 * shield, 512 auras and the cure effect. */
enum { DS_ROOM, DS_ROOMBL, DS_BOSS, DS_BOSSBL, DS_BOSSFX, DS_MODEL, DS_MODELBL, DS_MODELFX, DS_EFFECTS, DS_HUD, DS_N };
static const char *const ds_name[DS_N] = { "room solid", "room blended", "boss solid", "boss see-through", "boss 2nd passes",
    "models solid", "models see-through", "models 2nd passes", "effects", "hud" };
static int ds_on, ds_skip, fx_skip, ds_cat = -1, ds_boss, ds_nframes;
static double ds_tris[DS_N], ds_calls[DS_N], ds_area[DS_N], ds_pass[DS_N], ds_fx[3], ds_fxq, ds_cnt[3];
static float ds_fxtex[10];                      /* the particles' area by picture (as_vfx.h's VT_ list), summed over a block */
static unsigned long long ds_b0;
static int cnt_particles, cnt_decals, cnt_shots;        /* this frame's (main loop, for AS_DRAWSTAT and AS_SPIKELOG) */
#ifndef MISTER_PINEDRA
static GLuint ds_query;
#endif
#define DS_SKIP(cat) ((ds_skip >> (cat)) & 1)

static void ds_set(int cat)
{
    if (!ds_on || cat == ds_cat) return;
    if (ds_cat >= 0) ds_calls[ds_cat] += (double)(begins_drawn - ds_b0);
    ds_b0 = begins_drawn;
#ifndef MISTER_PINEDRA
    if (ds_cat >= 0) { GLuint n = 0; glEndQuery(GL_SAMPLES_PASSED); glGetQueryObjectuiv(ds_query, GL_QUERY_RESULT, &n); ds_pass[ds_cat] += (double)n; }
    if (cat >= 0) { if (!ds_query) glGenQueries(1, &ds_query); glBeginQuery(GL_SAMPLES_PASSED, ds_query); }
#endif
    ds_cat = cat;
}

/* one glDrawElements(GL_TRIANGLES) call's triangles, as the current matrices and culling state will draw them */
static void ds_elems(const void *xyz, int stride, const uint16_t *idx, uint32_t count)
{
    float mv[16], pr[16], m[16];
    GLint ff = GL_CCW;
    int cull, r, c, k;
    uint32_t j;
    double sum = 0, ccw = 0, cw = 0;
    if (!ds_on || ds_cat < 0) return;
    glGetFloatv(GL_MODELVIEW_MATRIX, mv); glGetFloatv(GL_PROJECTION_MATRIX, pr);
    for (c = 0; c < 4; c++) for (r = 0; r < 4; r++) { m[c * 4 + r] = 0; for (k = 0; k < 4; k++) m[c * 4 + r] += pr[k * 4 + r] * mv[c * 4 + k]; }
    cull = glIsEnabled(GL_CULL_FACE); glGetIntegerv(GL_FRONT_FACE, &ff);
    for (j = 0; j + 2 < count; j += 3) {
        float a[12][4], b[12][4];
        int n = 3, pl;
        double s = 0;
        for (k = 0; k < 3; k++) {
            const float *v = (const float *)((const char *)xyz + (size_t)idx[j + k] * (size_t)stride);
            for (r = 0; r < 4; r++) a[k][r] = m[r] * v[0] + m[4 + r] * v[1] + m[8 + r] * v[2] + m[12 + r];
        }
        for (pl = 0; pl < 5 && n >= 3; pl++) {       /* cut by the near plane and the screen's four edges */
            int nn = 0;
            for (k = 0; k < n; k++) {
                const float *p = a[k], *q = a[(k + 1) % n];
                float dp = pl == 0 ? p[3] + p[2] : pl == 1 ? p[3] - p[0] : pl == 2 ? p[3] + p[0] : pl == 3 ? p[3] - p[1] : p[3] + p[1];
                float dq = pl == 0 ? q[3] + q[2] : pl == 1 ? q[3] - q[0] : pl == 2 ? q[3] + q[0] : pl == 3 ? q[3] - q[1] : q[3] + q[1];
                if (dp >= 0) { memcpy(b[nn++], p, 16); }
                if ((dp >= 0) != (dq >= 0)) { float t = dp / (dp - dq); for (r = 0; r < 4; r++) b[nn][r] = p[r] + (q[r] - p[r]) * t; nn++; }
            }
            n = nn;
            memcpy(a, b, sizeof(float) * 4 * (size_t)n);
        }
        if (n < 3) continue;
        for (k = 0; k < n; k++) {
            const float *p = a[k], *q = a[(k + 1) % n];
            float pw = p[3] > 1e-6f ? p[3] : 1e-6f, qw = q[3] > 1e-6f ? q[3] : 1e-6f;
            s += (double)(p[0] / pw) * (q[1] / qw) - (double)(q[0] / qw) * (p[1] / pw);
        }
        if (s > 0) ccw += s; else cw -= s;
        if (cull && (s > 0) != (ff == GL_CCW)) continue;
        sum += fabs(s);
    }
    if (ds_on > 1 && ds_nframes == 59)              /* AS_DRAWSTAT=2: also every draw call of the 60th frame, with its area by winding */
        printf("as_view: drawcall %-18s %5u triangles, culling %s, counter-clockwise %.3f clockwise %.3f screens\n", ds_name[ds_cat], count / 3,
            cull ? (ff == GL_CCW ? "ccw kept" : "cw kept") : "off", ccw / 8.0, cw / 8.0);
    ds_tris[ds_cat] += count / 3; ds_calls[ds_cat] += 1; ds_area[ds_cat] += sum / 8.0;      /* (the picture is 2 x 2 in these units) */
}

static void ds_frame(int frame_no)
{
    int k;
    if (!ds_on) return;
    ds_set(-1);
    for (k = 0; k < 3; k++) ds_fx[k] += fx_fill_last[k];
    ds_fxq += fx_quads_last; ds_cnt[0] += cnt_particles; ds_cnt[1] += cnt_decals; ds_cnt[2] += cnt_shots;
    if (++ds_nframes < 60) return;
    for (k = 0; k < DS_N; k++) {
        if (ds_tris[k] > 0 || ds_pass[k] > 0 || ds_calls[k] > 0)
            printf("as_view: drawstat to frame %d: %-18s %6.0f triangles %5.1f calls, sent %.3f written %.3f screens\n", frame_no, ds_name[k],
                ds_tris[k] / ds_nframes, ds_calls[k] / ds_nframes, ds_area[k] / ds_nframes, ds_pass[k] / ds_nframes / ((double)W * H));
        ds_tris[k] = ds_calls[k] = ds_area[k] = ds_pass[k] = 0;
    }
    /* the particle effects apart (vfx_draw; part of "effects" above): quads sent and their area, before the depth test */
    printf("as_view: drawstat to frame %d: particles: %.0f quads a frame, floor marks %.3f blended %.3f added %.3f screens sent; alive: %.0f particles, %.0f floor marks, %.0f shots\n",
        frame_no, ds_fxq / ds_nframes, ds_fx[0] / ds_nframes, ds_fx[1] / ds_nframes, ds_fx[2] / ds_nframes, ds_cnt[0] / ds_nframes, ds_cnt[1] / ds_nframes, ds_cnt[2] / ds_nframes);
    printf("as_view: drawstat to frame %d: particle area by picture: blood0 %.3f blood1 %.3f mince0 %.3f mince1 %.3f glow %.3f smoke %.3f shot %.3f muzzle %.3f explosion %.3f ball %.3f\n", frame_no,
        ds_fxtex[0] / ds_nframes, ds_fxtex[1] / ds_nframes, ds_fxtex[2] / ds_nframes, ds_fxtex[3] / ds_nframes, ds_fxtex[4] / ds_nframes, ds_fxtex[5] / ds_nframes,
        ds_fxtex[6] / ds_nframes, ds_fxtex[7] / ds_nframes, ds_fxtex[8] / ds_nframes, ds_fxtex[9] / ds_nframes);
    for (k = 0; k < 10; k++) ds_fxtex[k] = 0;
    ds_fx[0] = ds_fx[1] = ds_fx[2] = ds_fxq = ds_cnt[0] = ds_cnt[1] = ds_cnt[2] = 0;
    ds_nframes = 0;
}

static float wrap360(float a)
{
    a = fmodf(a, 360.0f);
    return a < 0 ? a + 360.0f : a;
}

static FILE *data_open(const char *name, int must)
{
    char path[1024];
    FILE *f;
    snprintf(path, sizeof path, "%s/%s", datadir, name);
    f = fopen(path, "rb");
    spike_files++;
    if (!f && must) { fprintf(stderr, "as_view: cannot open %s\n", path); exit(1); }
    return f;
}

/* In a split scene the triangles of one texture are also grouped by place (cells of 1000 in x and z). */
static int scene_split, scene_cull;
static int scene_ps2cull;               /* load_scene: 1 = a room of the game (its large triangles are tested as the PS2 does, see draw_scene) */
static int scene_is_room;               /* the scene loaded last is a room of the game (not a demo's) */
#define ROOM_CELL 400.0f
typedef struct { uint32_t key, n; uint16_t i[3]; } RoomTri;
static int roomtri_cmp(const void *a, const void *b)
{
    const RoomTri *x = a, *y = b;
    return x->key != y->key ? (x->key < y->key ? -1 : 1) : (x->n < y->n ? -1 : x->n > y->n);     /* within a cell: the order they had */
}
static int room_cull_off(void)
{
    static int off = -1;
    if (off < 0) off = getenv("AS_NOROOMCULL") != NULL;
    return off;
}
static const Vert *split_v;
static int tri_cell(const Tri *t)
{
    float cx, cz;
    if (!split_v) return 0;
    cx = (split_v[t->a].x + split_v[t->b].x + split_v[t->c].x) / 3.0f; cz = (split_v[t->a].z + split_v[t->b].z + split_v[t->c].z) / 3.0f;
    return (int)floorf(cx / 1000.0f) * 4096 + (int)floorf(cz / 1000.0f);
}

static int tri_cmp(const void *a, const void *b)
{
    int d = ((const Tri *)a)->tex - ((const Tri *)b)->tex;
    if (d || !split_v) return d;
    return tri_cell((const Tri *)a) - tri_cell((const Tri *)b);
}

/* Uploads an RGBA picture to the bound texture, with mip levels made by 2x2 averaging (the disc's textures
 * have none). The picture is overwritten. */
static void upload(uint8_t *px, uint32_t w, uint32_t h, int mip)
{
    uint32_t level = 0;
    spike_uploads++;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mip ? GL_LINEAR_MIPMAP_NEAREST : GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, (GLsizei)w, (GLsizei)h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    while (mip && (w > 1 || h > 1)) {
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

/* ================================================================ models (build-tools/rwchar.py pack) */
typedef struct { float x, y, z, u, v; uint8_t c[4]; uint8_t bone[4]; float w[4]; } CVert;
typedef struct { int32_t id; uint32_t flags; float inv[16]; } Bone;
typedef struct { float t, q[4], p[3]; } Key;
typedef struct { char name[32]; float dur; uint32_t first, n; uint32_t *nkeys; Key **keys; } Anim;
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
    float (*world)[12];         /* per bone: rows right, up, at, pos, of the last pose, in the world */
    float (*local)[12];         /* the same before the root matrix */
    float (*skin)[12];
    int rigid;                  /* every vertex on one bone with identity bind: no blending needed */
    /* the posed vertices are kept in the model's own space and the root matrix is given to GL, so that several
     * instances in the same pose (the boss's ring slimes) are skinned once */
    float root[12];
    const void *pa0, *pa1;
    float pt0, pt1;
    int posed;
    /* the delta-morph target (RenderWare's RpDMorph): vertex numbers, their moves at weight 1, their places at
     * weight 0, and the weight's animation: frames of (start weight, end weight, seconds, next frame) */
    uint32_t nmd;               /* targets */
    struct MTarget { uint32_t nd, nf; struct { uint32_t v; float d[3]; } *d; struct { float a, b, dur; uint32_t next; } *f; float w; } *mt;
    float *mbase;               /* every vertex's place at weight 0 */
    struct MatFx *fx;           /* its material effects (as_matfx.h), or NULL */
    long bytes;                 /* the size of its file: what it holds in memory, roughly */
} Model;

static int models_live, mem_log;
static long model_bytes_live;

/* AS_MEMLOG: what is loaded and how much memory the program holds, at each stage or room change */
static void mem_report(const char *when)
{
    long pages = 0, rss = 0;
    FILE *f;
    if (!mem_log) return;
    if ((f = fopen("/proc/self/statm", "r"))) { if (fscanf(f, "%ld %ld", &pages, &rss) != 2) rss = 0; fclose(f); }
    printf("as_view: memory at %s: %d models loaded (%.1f MB of files), the program holds %.1f MB\n", when, models_live,
        (double)model_bytes_live / 1048576.0, (double)rss * 4096.0 / 1048576.0);
}

static int no_morph;                            /* AS_NOMORPH: the shape changes off */
static int n_morph, morph_log;                  /* shape changes applied (AS_MORPHLOG prints them at the end) */
static struct { const void *m; uint32_t nv; int n; float lo, hi; } mlog[32];
#define RD(p, n, f) do { if (fread(p, 1, n, f) != (size_t)(n)) die("short model file"); } while (0)
#include "as_matfx.h"

static Model *load_model(const char *name, int must)
{
    FILE *f = data_open(name, must);
    Model *c;
    char magic[4];
    uint32_t i, k;
    Tri *t;
    if (!f) return NULL;
    spike_models++;
    c = calloc(1, sizeof(Model));
    RD(magic, 4, f);
    if (memcmp(magic, "ASC2", 4)) die("not a model file (remake the data with make_port_data.py)");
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
        if (hd[2] && hd[0] > 0 && hd[1] > 0) {     /* one alpha under 255 in every texel: a see-through skin (2), drawn blended */
            uint32_t q, n = hd[0] * hd[1];
            for (q = 1; q < n && px[q * 4 + 3] == px[3]; q++) ;
            if (q == n && px[3] < 255 && !getenv("AS_NOSHELL")) c->alpha[i] = 2;
        }
        glBindTexture(GL_TEXTURE_2D, c->tex[i]);
        upload(px, hd[0], hd[1], mips);
        free(px);
    }
    c->v = malloc(c->nv * sizeof(CVert));
    c->out = malloc(c->nv * sizeof(Vert));
    RD(c->v, c->nv * sizeof(CVert), f);
    c->rigid = 1;
    for (i = 0; i < c->nv; i++) {
        c->out[i].u = c->v[i].u; c->out[i].v = c->v[i].v;
        memcpy(&c->out[i].r, c->v[i].c, 4);
        c->out[i].a = 255;
        if (c->v[i].w[0] < 0.999f) c->rigid = 0;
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
    /* The see-through parts keep the file's vertex alpha (everything else is drawn solid whatever its vertices say).
       The stage 5 boss's head has a dome over its brain: 204 triangles with vertex alpha 127 and a 32 x 32 texture of
       one color with alpha 190 of 255, about 0.37 in all, and the highlight of its environment map on top. Drawn
       solid it hid the ridged brain under it, which the original's demos show (pictures s5b_d120, s5k_60). */
    for (k = 0; k < c->nbatch; k++)
        if (c->batch[k].tex >= 0 && c->alpha[c->batch[k].tex] == 2)
            for (i = c->batch[k].first; i < c->batch[k].first + c->batch[k].count; i++)
                c->out[c->idx[i]].a = c->v[c->idx[i]].c[3];
    c->bone = malloc(c->nb * sizeof(Bone));
    c->world = malloc(c->nb * sizeof(*c->world));
    c->local = malloc(c->nb * sizeof(*c->local));
    c->skin = malloc(c->nb * sizeof(*c->skin));
    RD(c->bone, c->nb * sizeof(Bone), f);
    c->anim = calloc(c->na ? c->na : 1, sizeof(Anim));
    for (i = 0; i < c->na; i++) {
        Anim *a = &c->anim[i];
        RD(a->name, 32, f);
        RD(&a->dur, 12, f);
        a->nkeys = malloc(a->n * 4);
        a->keys = malloc(a->n * sizeof(Key *));
        RD(a->nkeys, a->n * 4, f);
        for (k = 0; k < a->n; k++) {
            a->keys[k] = malloc(a->nkeys[k] * sizeof(Key));
            RD(a->keys[k], a->nkeys[k] * sizeof(Key), f);
        }
    }
    if (fread(magic, 1, 4, f) == 4 && !memcmp(magic, "MRP2", 4)) {
        RD(&c->nmd, 4, f);
        c->mt = calloc(c->nmd ? c->nmd : 1, sizeof *c->mt);
        c->mbase = malloc(c->nv * 12);
        for (i = 0; i < c->nv; i++) memcpy(&c->mbase[i * 3], &c->v[i].x, 12);
        for (k = 0; k < c->nmd; k++) {
            struct MTarget *t = &c->mt[k];
            RD(&t->nd, 8, f);
            t->d = malloc((t->nd ? t->nd : 1) * sizeof *t->d); t->f = malloc((t->nf ? t->nf : 1) * sizeof *t->f);
            RD(t->d, t->nd * sizeof *t->d, f); RD(t->f, t->nf * sizeof *t->f, f);
            for (i = 0; i < t->nd; i++) if (t->d[i].v >= c->nv) die("bad morph vertex");
        }
    }
    c->fx = matfx_load(f, magic, c->nv, c->nt, c->idx, mips);
    c->bytes = ftell(f);
    models_live++; model_bytes_live += c->bytes;
    fclose(f);
    printf("as_view: %s: %u vertices, %u triangles, %u bones, %u animations\n", name, c->nv, c->nt, c->nb, c->na);
    return c;
}

/* The weight of target k at time t (seconds of morph animation). Once: stays at the end of the last frame. */
static float morph_at_k(const Model *c, uint32_t k, float t, int loop)
{
    const struct MTarget *m;
    uint32_t f = 0, guard = 0;
    if (!c || k >= c->nmd || !c->mt[k].nf) return 0;
    m = &c->mt[k];
    if (t < 0) t = 0;
    while (t >= m->f[f].dur && guard++ < 4096) {
        uint32_t nx = m->f[f].next < m->nf ? m->f[f].next : 0;
        if (!loop && nx <= f) return m->f[f].b;
        t -= m->f[f].dur; f = nx;
    }
    return m->f[f].a + (m->f[f].b - m->f[f].a) * (m->f[f].dur > 0 ? t / m->f[f].dur : 1.0f);
}
static float morph_at(const Model *c, float t, int loop) { return morph_at_k(c, 0, t, loop); }

/* the length of one pass through the first target's morph animation, in seconds */
static float morph_len(const Model *c)
{
    float s = 0;
    uint32_t f = 0, n = 0;
    const struct MTarget *m;
    if (!c || !c->nmd || !c->mt[0].nf) return 0;
    m = &c->mt[0];
    do { s += m->f[f].dur; f = m->f[f].next < m->nf ? m->f[f].next : 0; } while (f != 0 && ++n < m->nf);
    return s;
}

/* the shape from the targets' weights; the next pose_model() skins it again */
static void morph_apply(Model *c)
{
    uint32_t i, k;
    for (i = 0; i < c->nv; i++) memcpy(&c->v[i].x, &c->mbase[i * 3], 12);
    for (k = 0; k < c->nmd; k++) {
        const struct MTarget *t = &c->mt[k];
        if (t->w == 0) continue;
        for (i = 0; i < t->nd; i++) {
            CVert *v = &c->v[t->d[i].v];
            v->x += t->w * t->d[i].d[0]; v->y += t->w * t->d[i].d[1]; v->z += t->w * t->d[i].d[2];
        }
    }
    c->posed = 0;
    n_morph++;
    if (morph_log) {                            /* AS_MORPHLOG: which models changed shape, and how far */
        int j;
        for (j = 0; j < 32 && mlog[j].m && mlog[j].m != c; j++) ;
        if (j < 32) {
            if (!mlog[j].m) { mlog[j].m = c; mlog[j].nv = c->nv; mlog[j].lo = 1e9f; mlog[j].hi = -1e9f; }
            mlog[j].n++;
            for (k = 0; k < c->nmd; k++) { if (c->mt[k].w < mlog[j].lo) mlog[j].lo = c->mt[k].w; if (c->mt[k].w > mlog[j].hi) mlog[j].hi = c->mt[k].w; }
        }
    }
}

static void morph_report(void)
{
    int j;
    for (j = 0; j < 32 && mlog[j].m; j++)
        printf("as_view: morph: the model of %u vertices changed shape %d times, weights %.2f to %.2f\n", mlog[j].nv, mlog[j].n, mlog[j].lo, mlog[j].hi);
}

/* Sets the model's shape to its first morph target times w. */
static void model_morph(Model *c, float w)
{
    if (!c || !c->nmd || w == c->mt[0].w || no_morph) return;
    c->mt[0].w = w;
    morph_apply(c);
}

/* Sets every target's weight from its own animation at time t. */
static void model_morph_time(Model *c, float t, int loop)
{
    uint32_t k;
    int changed = 0;
    if (!c || !c->nmd || no_morph) return;
    for (k = 0; k < c->nmd; k++) {
        float w = morph_at_k(c, k, t, loop);
        if (w != c->mt[k].w) { c->mt[k].w = w; changed = 1; }
    }
    if (changed) morph_apply(c);
}

static void free_model(Model *c)
{
    uint32_t i, k;
    if (!c) return;
    models_live--; model_bytes_live -= c->bytes;
    glDeleteTextures((GLsizei)c->ntex, c->tex);
    for (i = 0; i < c->na; i++) {
        for (k = 0; k < c->anim[i].n; k++) free(c->anim[i].keys[k]);
        free(c->anim[i].keys); free(c->anim[i].nkeys);
    }
    for (i = 0; i < c->nmd; i++) { free(c->mt[i].d); free(c->mt[i].f); }
    free(c->mt); free(c->mbase);
    matfx_free(c->fx);
    free(c->tex); free(c->alpha); free(c->v); free(c->out); free(c->idx); free(c->batch); free(c->bone);
    free(c->anim); free(c->world); free(c->local); free(c->skin); free(c);
}

static const Anim *find_anim(const Model *c, const char *suffix)
{
    uint32_t i;
    size_t n = strlen(suffix);
    for (i = 0; i < c->na; i++) {
        size_t l = strlen(c->anim[i].name);
        if (l >= n && !strcmp(c->anim[i].name + l - n, suffix)) return &c->anim[i];
    }
    return NULL;
}

static int bone_by_id(const Model *c, int id)
{
    uint32_t i;
    for (i = 0; i < c->nb; i++) if (c->bone[i].id == id) return (int)i;
    return -1;
}

/* c = a * b for matrices of rows right, up, at, pos (RenderWare's row-vector convention) */
static void mat_mul(float *c, const float *a, const float *b)
{
    int i, j;
    for (i = 0; i < 4; i++)
        for (j = 0; j < 3; j++)
            c[i * 3 + j] = a[i * 3] * b[j] + a[i * 3 + 1] * b[3 + j] + a[i * 3 + 2] * b[6 + j] + (i == 3 ? b[9 + j] : 0.0f);
}

/* a root matrix: turned by yaw degrees about Y (+z goes to (sin, 0, cos)), scaled, moved to pos */
static void root_at(float *m, float yaw, const float *pos, float scale)
{
    float cs = cosf(RAD(yaw)) * scale, sn = sinf(RAD(yaw)) * scale;
    m[0] = cs; m[1] = 0; m[2] = -sn;
    m[3] = 0; m[4] = scale; m[5] = 0;
    m[6] = sn; m[7] = 0; m[8] = cs;
    m[9] = pos[0]; m[10] = pos[1]; m[11] = pos[2];
}

static void sample_key(const Anim *a, uint32_t node, float t, float *local)
{
    const Key *ks = a->keys[node], *k0 = ks, *k1 = ks;
    float q[4], p[3], fr = 0, l, dot;
    uint32_t n = a->nkeys[node], k;
    n_keys += n;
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
}

/* a second pose to blend the next pose_model() call with: weight bl_w of animations bl_a0 / bl_a1 at their times */
static const Anim *bl_a0, *bl_a1;
static float bl_t0, bl_t1, bl_w;

/* Poses the model under the root matrix: animation a0 at time t0; where the second animation a1 has nodes
 * (the players' upper body) it replaces a0. Fills world[] and the drawn vertices (in the model's space). */
static void pose_model(Model *c, const float *root, const Anim *a0, float t0, const Anim *a1, float t1)
{
    static const float ident[12] = { 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0 };
    float stack[16][12], parent[12];
    uint32_t i, k;
    int sp = 0;
    double t_in = seconds();
    n_pose++;
    memcpy(c->root, root, sizeof c->root);
    if (bl_w > 0 || !(c->posed && c->pa0 == a0 && c->pa1 == a1 && c->pt0 == t0 && c->pt1 == t1)) {
        n_skin++; n_skin_verts += c->nv;
        c->posed = bl_w <= 0; c->pa0 = a0; c->pa1 = a1; c->pt0 = t0; c->pt1 = t1;
        memcpy(parent, ident, sizeof parent);
        for (i = 0; i < c->nb; i++) {
            float local[12];
            if (a1 && i >= a1->first && i < a1->first + a1->n) sample_key(a1, i - a1->first, t1, local);
            else if (a0 && i >= a0->first && i < a0->first + a0->n) sample_key(a0, i - a0->first, t0, local);
            else memcpy(local, ident, sizeof local);
            if (bl_w > 0) {                     /* part of the way back to the pose before the animation changed */
                float old[12];
                int have = 1;
                if (bl_a1 && i >= bl_a1->first && i < bl_a1->first + bl_a1->n) sample_key(bl_a1, i - bl_a1->first, bl_t1, old);
                else if (bl_a0 && i >= bl_a0->first && i < bl_a0->first + bl_a0->n) sample_key(bl_a0, i - bl_a0->first, bl_t0, old);
                else have = 0;
                if (have) for (k = 0; k < 12; k++) local[k] += (old[k] - local[k]) * bl_w;
            }
            if ((c->bone[i].flags & 2) && sp < 16) memcpy(stack[sp++], parent, sizeof parent);
            mat_mul(c->local[i], local, parent);
            if (c->bone[i].flags & 1) {
                if (sp > 0) memcpy(parent, stack[--sp], sizeof parent);
                else memcpy(parent, ident, sizeof parent);
            } else memcpy(parent, c->local[i], sizeof parent);
        }
        for (i = 0; i < c->nb; i++) {
            const float *v = c->bone[i].inv;
            float inv[12] = { v[0], v[1], v[2], v[4], v[5], v[6], v[8], v[9], v[10], v[12], v[13], v[14] };
            mat_mul(c->skin[i], inv, c->local[i]);
        }
        for (i = 0; i < c->nv; i++) {
            const CVert *v = &c->v[i];
            const float *m = c->skin[v->bone[0]];
            float w = v->w[0];
            float x = v->x * m[0] + v->y * m[3] + v->z * m[6] + m[9];
            float y = v->x * m[1] + v->y * m[4] + v->z * m[7] + m[10];
            float z = v->x * m[2] + v->y * m[5] + v->z * m[8] + m[11];
            if (w < 0.999f) {
                x *= w; y *= w; z *= w;
                for (k = 1; k < 4; k++) {
                    w = v->w[k];
                    if (w == 0.0f) break;
                    m = c->skin[v->bone[k]];
                    x += w * (v->x * m[0] + v->y * m[3] + v->z * m[6] + m[9]);
                    y += w * (v->x * m[1] + v->y * m[4] + v->z * m[7] + m[10]);
                    z += w * (v->x * m[2] + v->y * m[5] + v->z * m[8] + m[11]);
                }
            }
            c->out[i].x = x; c->out[i].y = y; c->out[i].z = z;
        }
    }
    for (i = 0; i < c->nb; i++) mat_mul(c->world[i], c->local[i], root);
    bl_w = 0;
    t_pose += seconds() - t_in;
}

static int cull_models = 1;             /* the models' back faces are not drawn (AS_CULL=0: drawn; 2: the other winding) */

/* A model none of whose vertices is on the screen is not sent: every caller tests the model's place with a margin
 * (a quarter to six tenths of the picture), so models that stand just off the picture's edge were drawn in full
 * (stage 2's start: six models, 2,400 triangles, not one pixel). The test is exact on the safe side: the box of the
 * posed vertices, under the model's matrix, wholly beyond one edge of the view. Only in the game's own view
 * (model_cull_ok, set by draw_world). AS_NOMODELCULL=1: drawn as before. */
static int model_cull_ok;
static float eye[3], fwd[3];
static int model_offscreen(const Model *c)
{
    static int off = -1;
    const float *r = c->root;
    float ky = tanf(RAD(fov_half_deg)), kx = ky * (float)W / (float)H, mn[3], mx[3];
    int out[5] = { 0, 0, 0, 0, 0 }, i;
    uint32_t k;
    if (off < 0) off = getenv("AS_NOMODELCULL") != NULL;
    if (off || !model_cull_ok || !c->nv) return 0;
    {   /* its origin is in the picture: drawn, no need to look further */
        float x = r[9] - eye[0], y = r[10] - eye[1], z = r[11] - eye[2];
        float cz = x * fwd[0] + y * fwd[1] + z * fwd[2];
        if (cz >= znear && fabsf(x * rgt[0] + y * rgt[1] + z * rgt[2]) <= cz * kx && fabsf(x * up[0] + y * up[1] + z * up[2]) <= cz * ky) return 0;
    }
    mn[0] = mx[0] = c->out[0].x; mn[1] = mx[1] = c->out[0].y; mn[2] = mx[2] = c->out[0].z;
    for (k = 1; k < c->nv; k++) {
        const Vert *v = &c->out[k];
        if (v->x < mn[0]) mn[0] = v->x;
        if (v->x > mx[0]) mx[0] = v->x;
        if (v->y < mn[1]) mn[1] = v->y;
        if (v->y > mx[1]) mx[1] = v->y;
        if (v->z < mn[2]) mn[2] = v->z;
        if (v->z > mx[2]) mx[2] = v->z;
    }
    for (i = 0; i < 8; i++) {
        float lx = (i & 1) ? mx[0] : mn[0], ly = (i & 2) ? mx[1] : mn[1], lz = (i & 4) ? mx[2] : mn[2];
        float x = lx * r[0] + ly * r[3] + lz * r[6] + r[9] - eye[0], y = lx * r[1] + ly * r[4] + lz * r[7] + r[10] - eye[1], z = lx * r[2] + ly * r[5] + lz * r[8] + r[11] - eye[2];
        float cx = x * rgt[0] + y * rgt[1] + z * rgt[2], cy = x * up[0] + y * up[1] + z * up[2], cz = x * fwd[0] + y * fwd[1] + z * fwd[2];
        out[0] += cz < znear; out[1] += cx < -cz * kx; out[2] += cx > cz * kx; out[3] += cy < -cz * ky; out[4] += cy > cz * ky;
    }
    return out[0] == 8 || out[1] == 8 || out[2] == 8 || out[3] == 8 || out[4] == 8;
}

static void draw_model(const Model *c)
{
    uint32_t k;
    double t_in = seconds();
    const float *r = c->root;
    float m[16] = { r[0], r[1], r[2], 0, r[3], r[4], r[5], 0, r[6], r[7], r[8], 0, r[9], r[10], r[11], 1 };
    if (model_offscreen(c)) return;
    if (cull_models) { glEnable(GL_CULL_FACE); glFrontFace(cull_models == 1 ? GL_CCW : GL_CW); }
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glMultMatrixf(m);
    glEnable(GL_TEXTURE_2D);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glVertexPointer(3, GL_FLOAT, sizeof(Vert), &c->out[0].x);
    glTexCoordPointer(2, GL_FLOAT, sizeof(Vert), &c->out[0].u);
    glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Vert), &c->out[0].r);
    if (c->fx) matfx_begin(c);
    {
    int pass, shells = 0;
    for (pass = 0; pass < 2; pass++) {              /* the solid parts, then the see-through ones (load_model) */
    if (pass && !shells) break;
    for (k = 0; k < c->nbatch; k++) {
        const Batch *b = &c->batch[k];
        int shell = b->tex >= 0 && c->alpha[b->tex] == 2;
        if (shell != pass) { shells |= shell; continue; }
        if (ds_on || ds_skip) { int cat = (ds_boss ? DS_BOSS : DS_MODEL) + pass; if (DS_SKIP(cat)) continue; ds_set(cat); }
        if (b->tex < 0) glDisable(GL_TEXTURE_2D);
        else {
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, c->tex[b->tex]);
            if (shell) { glDisable(GL_ALPHA_TEST); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); }
            else if (c->alpha[b->tex]) { glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0.5f); }
            else glDisable(GL_ALPHA_TEST);
        }
        glDrawElements(GL_TRIANGLES, (GLsizei)b->count, GL_UNSIGNED_SHORT, c->idx + b->first);
        if (ds_on) ds_elems(&c->out[0].x, sizeof(Vert), c->idx + b->first, b->count);
        tris_drawn += b->count / 3;
        batches_drawn++;
    }
    }
    if (shells) glDisable(GL_BLEND);
    }
    if (c->fx) matfx_draw(c);
    glDisable(GL_ALPHA_TEST);
    glEnable(GL_TEXTURE_2D);
    glDisableClientState(GL_VERTEX_ARRAY);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_COLOR_ARRAY);
    glDisable(GL_CULL_FACE);
    glPopMatrix();
    t_draw += seconds() - t_in;
}

/* ================================================================ the stage picture (build-tools/rw2bench.py) */
/* The rooms' UV animations (RenderWare's rpUVAnim on world materials; build-tools/rw2bench.py writes them after the
 * meshes as "UVA1"): the running lamps under the floor of stage 2 and along its boss room, the pools of the stage 5
 * boss room, the walls of stages 4, 6 and 7. A material with an animation has a texture number of its own; while
 * its triangles are drawn the texture matrix holds the keys' transform at the time (frames / 48, repeating: the
 * original's lamps under stage 2's floor, a 2 s animation, repeat every 96 frames: pictures o15_* every 8 frames, the
 * difference between pictures L frames apart is lowest at L = 96; the game steps a world's animation by half a
 * 24th of a second a frame):
 * the key's matrix as the game builds it (key apply 0x1CFDF8: rows (su, skew), (0, sv), move (mu, mv); then moved
 * by (-0.5, -0.5), turned by the angle about z, moved back by (0.5, 0.5)): with p = (su u + mu - 0.5, sv v + mv - 0.5)
 *   u' = p.u cos a - p.v sin a + 0.5,   v' = p.u sin a + p.v cos a + 0.5,
 * so a turn is about the texture's middle, after scale and move (no key in the game's files has a skew). Between two
 * keys the angle goes the short way round (interpolation 0x1CFFB8: a difference under -pi gets 2 pi added, one over
 * pi 2 pi taken off): stage 4's dome, keyed 0, -pi, 0.042, 0, turns once in 50 s in one sense (plain interpolation
 * swung it back). Without an angle this is u' = su u + mu, v' = sv v + mv, as the models' animations (as_matfx.h).
 * The step: hdAsStageProc 0x15E140 calls 0x14C080(0.5, map) each frame = 0.5 * 0.04167 s.
 * The port drew all of them standing still. Costs nothing to speak of: a matrix load per animated run of triangles. */
typedef struct { float t, angle, su, sv, mu, mv; } SceneKey;
typedef struct { uint32_t slot, nk; float dur; SceneKey *key; } SceneAnim;
#define MAXSCENEANIM 8
static SceneAnim scene_anim[MAXSCENEANIM];
static int scene_nanim;
static uint8_t *tex_anim;               /* per texture: 0, or the number of its animation + 1 */
static int frame_no;                    /* (the game's frame counter, defined with the game's state further down) */

static void scene_anim_matrix(const SceneAnim *a, float t, float *m)
{
    uint32_t i;
    const SceneKey *k0, *k1;
    float f = 0, ang, su, sv, mu, mv, c, s;
    if (a->dur > 0) t = fmodf(t, a->dur);
    for (i = 1; i < a->nk; i++) if (a->key[i].t >= t) break;
    if (i >= a->nk) k0 = k1 = &a->key[a->nk - 1];
    else { k0 = &a->key[i - 1]; k1 = &a->key[i]; if (k1->t > k0->t) f = (t - k0->t) / (k1->t - k0->t); }
    ang = k1->angle - k0->angle;
    if (ang < -3.14159265f) ang += 6.2831853f; else if (ang > 3.14159265f) ang -= 6.2831853f;
    ang = k0->angle + ang * f;
    su = k0->su + (k1->su - k0->su) * f; sv = k0->sv + (k1->sv - k0->sv) * f;
    mu = k0->mu + (k1->mu - k0->mu) * f; mv = k0->mv + (k1->mv - k0->mv) * f;
    memset(m, 0, 16 * sizeof(float));
    m[10] = 1; m[15] = 1;
    if (ang == 0.0f) {
        mu -= floorf(mu); mv -= floorf(mv);     /* the textures repeat: keeps the numbers small */
        m[0] = su; m[5] = sv; m[12] = mu; m[13] = mv;
    } else {
        c = cosf(ang); s = sinf(ang);
        m[0] = c * su; m[4] = -s * sv; m[12] = c * (mu - 0.5f) - s * (mv - 0.5f) + 0.5f;
        m[1] = s * su; m[5] = c * sv; m[13] = s * (mu - 0.5f) + c * (mv - 0.5f) + 0.5f;
    }
}

static void load_scene(const char *name)
{
    FILE *f = data_open(name, 1);
    char magic[4];
    uint32_t i, k;
    if (fread(magic, 1, 4, f) != 4 || memcmp(magic, "ASB1", 4)) die("not a scene file");
    if (fread(&ntex, 4, 1, f) != 1 || fread(&nmesh, 4, 1, f) != 1) die("short file");
    texid = calloc(ntex ? ntex : 1, sizeof(GLuint));
    tex_blend = calloc(ntex ? ntex : 1, 1);
    meshes = calloc(nmesh, sizeof(Mesh));
    glGenTextures((GLsizei)ntex, texid);
    for (i = 0; i < ntex; i++) {
        uint32_t w, h, n;
        uint16_t *src;
        uint8_t *px;
        if (fread(&w, 4, 1, f) != 1 || fread(&h, 4, 1, f) != 1) die("short file");
        if (w == 0) {                           /* width 0: the picture of texture h again (a material with a UV animation of its own) */
            if (h >= i) die("bad scene file");
            glDeleteTextures(1, &texid[i]);
            texid[i] = texid[h]; tex_blend[i] = tex_blend[h];
            continue;
        }
        tex_blend[i] = (uint8_t)(w >> 31);      /* bit 31 of the width: alpha bytes follow the colors */
        w &= 0x7FFFFFFF;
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
        if (tex_blend[i]) {
            uint8_t *al = malloc(n);
            if (fread(al, 1, n, f) != n) die("short file");
            for (k = 0; k < n; k++) px[k * 4 + 3] = al[k];
            free(al);
            if (getenv("AS_NOFLOORALPHA")) tex_blend[i] = 0;
        }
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
        /* The files' vertex colors are used as they are (255 = the texture's own color). Measured against the
           original running in PCSX2: doubling them (the PS2's "128 is full") made every room 1.7 times too bright. */
        for (k = 0; k < m->nv; k++) {
            Vert *v = &m->v[k];
            if (getenv("AS_BRIGHT")) {
                v->r = (uint8_t)(v->r >= 128 ? 255 : v->r * 2);
                v->g = (uint8_t)(v->g >= 128 ? 255 : v->g * 2);
                v->b = (uint8_t)(v->b >= 128 ? 255 : v->b * 2);
            }
            v->a = 255;
        }
        split_v = scene_split ? m->v : NULL;            /* a demo's room: also by place, so that parts can be left out */
        qsort(t, m->nt, sizeof(Tri), tri_cmp);          /* one draw call per texture */
        m->idx = malloc(m->nt * 3 * sizeof(uint16_t));
        m->batch = malloc((m->nt ? m->nt : 1) * sizeof(Batch));
        for (k = 0; k < m->nt; k++) {
            int tex = (t[k].tex >= 0 && (uint32_t)t[k].tex < ntex) ? t[k].tex : -1;
            m->idx[k * 3] = t[k].a; m->idx[k * 3 + 1] = t[k].b; m->idx[k * 3 + 2] = t[k].c;
            if (m->nbatch == 0 || m->batch[m->nbatch - 1].tex != tex || (scene_split && tri_cell(&t[k]) != tri_cell(&t[k - 1]))) {
                Batch *b = &m->batch[m->nbatch];
                b->tex = tex;
                b->first = k * 3;
                b->count = 0;
                b->boxed = scene_split; b->nlong = 0; b->sub0 = b->nsub = 0;
                b->bb[0] = b->bb[1] = b->bb[2] = 1e30f; b->bb[3] = b->bb[4] = b->bb[5] = -1e30f;
                m->nbatch++;
            }
            m->batch[m->nbatch - 1].count += 3;
            if (scene_split) {
                Batch *b = &m->batch[m->nbatch - 1];
                const uint16_t vi[3] = { t[k].a, t[k].b, t[k].c };
                int j, c;
                for (j = 0; j < 3; j++)
                    for (c = 0; c < 3; c++) {
                        float val = (&m->v[vi[j]].x)[c];
                        if (val < b->bb[c]) b->bb[c] = val;
                        if (val > b->bb[3 + c]) b->bb[3 + c] = val;
                    }
            }
        }
        free(t);
        /* A room of the game: in every run the large triangles (an edge over 200) go to the run's end, so that
           draw_scene can test them one by one (see there). */
        if (scene_ps2cull)
            for (k = 0; k < m->nbatch; k++) {
                Batch *b = &m->batch[k];
                uint32_t nt3 = b->count, j, ns = 0, nl = 0;
                uint16_t *src = m->idx + b->first, *tmp = malloc((size_t)nt3 * 2 * sizeof(uint16_t)), *lg = tmp + nt3;
                for (j = 0; j < nt3; j += 3) {
                    const Vert *a = &m->v[src[j]], *c = &m->v[src[j + 1]], *d = &m->v[src[j + 2]];
                    float e0 = (a->x - c->x) * (a->x - c->x) + (a->y - c->y) * (a->y - c->y) + (a->z - c->z) * (a->z - c->z);
                    float e1 = (c->x - d->x) * (c->x - d->x) + (c->y - d->y) * (c->y - d->y) + (c->z - d->z) * (c->z - d->z);
                    float e2 = (d->x - a->x) * (d->x - a->x) + (d->y - a->y) * (d->y - a->y) + (d->z - a->z) * (d->z - a->z);
                    uint16_t *to = (e0 > 40000.0f || e1 > 40000.0f || e2 > 40000.0f) ? lg + 3 * nl++ : tmp + 3 * ns++;
                    to[0] = src[j]; to[1] = src[j + 1]; to[2] = src[j + 2];
                }
                memcpy(src, tmp, (size_t)ns * 3 * sizeof(uint16_t));
                memcpy(src + ns * 3, lg, (size_t)nl * 3 * sizeof(uint16_t));
                b->nlong = nl;
                free(tmp);
            }
        /* A room of the game: the short triangles of every solid run are put in the order of the floor plan's cells
           (ROOM_CELL a side) and each cell's part gets a box: draw_scene leaves out the parts whose box is off the
           screen (in a stage most of a run's triangles are: one run is all the triangles of one texture in a whole
           section of the stage). The blended runs keep their order (blending depends on it) and are drawn whole.
           AS_NOROOMCULL=1: nothing is reordered or left out, as before. */
        if (scene_ps2cull && !room_cull_off()) {
            uint32_t ns = 0, cap = 0;
            for (k = 0; k < m->nbatch; k++) {
                Batch *b = &m->batch[k];
                uint32_t nshort = b->count / 3 - b->nlong, j;
                uint16_t *ix = m->idx + b->first;
                RoomTri *rt;
                b->sub0 = ns;
                if ((b->tex >= 0 && tex_blend[b->tex]) || nshort < 48) continue;
                rt = malloc(nshort * sizeof *rt);
                for (j = 0; j < nshort; j++) {
                    const Vert *a = &m->v[ix[j * 3]], *c = &m->v[ix[j * 3 + 1]], *d = &m->v[ix[j * 3 + 2]];
                    int cx = (int)floorf((a->x + c->x + d->x) / (3.0f * ROOM_CELL)) + 512, cz = (int)floorf((a->z + c->z + d->z) / (3.0f * ROOM_CELL)) + 512;
                    rt[j].key = (uint32_t)((cz < 0 ? 0 : cz > 1023 ? 1023 : cz) * 1024 + (cx < 0 ? 0 : cx > 1023 ? 1023 : cx));
                    rt[j].n = j;
                    rt[j].i[0] = ix[j * 3]; rt[j].i[1] = ix[j * 3 + 1]; rt[j].i[2] = ix[j * 3 + 2];
                }
                qsort(rt, nshort, sizeof *rt, roomtri_cmp);
                for (j = 0; j < nshort; j++) {
                    SubB *s;
                    int c, q;
                    ix[j * 3] = rt[j].i[0]; ix[j * 3 + 1] = rt[j].i[1]; ix[j * 3 + 2] = rt[j].i[2];
                    if (j == 0 || rt[j].key != rt[j - 1].key) {
                        if (ns == cap) { cap = cap * 2 + 64; m->sub = realloc(m->sub, cap * sizeof(SubB)); }
                        s = &m->sub[ns++];
                        s->first = b->first + j * 3; s->count = 0;
                        s->bb[0] = s->bb[1] = s->bb[2] = 1e30f; s->bb[3] = s->bb[4] = s->bb[5] = -1e30f;
                        b->nsub++;
                    }
                    s = &m->sub[ns - 1];
                    s->count += 3;
                    for (q = 0; q < 3; q++)
                        for (c = 0; c < 3; c++) {
                            float val = (&m->v[rt[j].i[q]].x)[c];
                            if (val < s->bb[c]) s->bb[c] = val;
                            if (val > s->bb[3 + c]) s->bb[3 + c] = val;
                        }
                }
                free(rt);
            }
        }
        scene_is_room = scene_ps2cull;
        /* every run's middle, weighted by its triangles' areas (draw_scene's front-to-back order) */
        for (k = 0; k < m->nbatch; k++) {
            Batch *b = &m->batch[k];
            const uint16_t *ix = m->idx + b->first;
            double sum[3] = { 0, 0, 0 }, all = 0;
            uint32_t j;
            for (j = 0; j + 2 < b->count; j += 3) {
                const Vert *a = &m->v[ix[j]], *c = &m->v[ix[j + 1]], *d = &m->v[ix[j + 2]];
                float e0[3] = { c->x - a->x, c->y - a->y, c->z - a->z }, e1[3] = { d->x - a->x, d->y - a->y, d->z - a->z };
                float nx = e0[1] * e1[2] - e0[2] * e1[1], ny = e0[2] * e1[0] - e0[0] * e1[2], nz = e0[0] * e1[1] - e0[1] * e1[0];
                double ar = sqrt((double)nx * nx + (double)ny * ny + (double)nz * nz);
                sum[0] += ar * (a->x + c->x + d->x); sum[1] += ar * (a->y + c->y + d->y); sum[2] += ar * (a->z + c->z + d->z);
                all += ar * 3.0;
            }
            b->cen[0] = all > 0 ? (float)(sum[0] / all) : 0; b->cen[1] = all > 0 ? (float)(sum[1] / all) : 0; b->cen[2] = all > 0 ? (float)(sum[2] / all) : 0;
        }
    }
    {   /* the UV animations, if the file has them */
        char mg[4];
        uint32_t n, j;
        tex_anim = calloc(ntex ? ntex : 1, 1);
        scene_nanim = 0;
        if (!getenv("AS_NOSCENEUV") && fread(mg, 1, 4, f) == 4 && !memcmp(mg, "UVA1", 4) && fread(&n, 4, 1, f) == 1)
            for (j = 0; j < n; j++) {
                uint32_t slot, nk;
                float dur;
                SceneAnim *a = &scene_anim[scene_nanim];
                if (fread(&slot, 4, 1, f) != 1 || fread(&dur, 4, 1, f) != 1 || fread(&nk, 4, 1, f) != 1 || nk < 1 || nk > 256) break;
                if (scene_nanim >= MAXSCENEANIM || slot >= ntex) { fseek(f, (long)nk * 24, SEEK_CUR); continue; }
                a->key = malloc(nk * sizeof(SceneKey));
                if (fread(a->key, sizeof(SceneKey), nk, f) != nk) { free(a->key); a->key = NULL; break; }
                a->slot = slot; a->dur = dur; a->nk = nk;
                tex_anim[slot] = (uint8_t)(++scene_nanim);
            }
    }
    fclose(f);
}

static void free_scene(void)
{
    uint32_t i;
    for (i = 0; i < nmesh; i++) { free(meshes[i].v); free(meshes[i].idx); free(meshes[i].batch); free(meshes[i].sub); }
    if (texid) glDeleteTextures((GLsizei)ntex, texid);
    for (i = 0; i < (uint32_t)scene_nanim; i++) { free(scene_anim[i].key); scene_anim[i].key = NULL; }
    scene_nanim = 0;
    free(meshes); free(texid); free(tex_blend); free(tex_anim);
    meshes = NULL; texid = NULL; tex_blend = NULL; tex_anim = NULL; nmesh = ntex = 0;
}

/* ================================================================ camera */
static float eye[3], rgt[3], up[3], fwd[3];

static void norm(float *v)
{
    float l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (l > 1e-9f) { v[0] /= l; v[1] /= l; v[2] /= l; }
}

static void cross(float *o, const float *a, const float *b)
{
    o[0] = a[1] * b[2] - a[2] * b[1];
    o[1] = a[2] * b[0] - a[0] * b[2];
    o[2] = a[0] * b[1] - a[1] * b[0];
}

static float dot3(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

static float view_up[3];
static void look(const float *e, const float *target)
{
    float wup[3] = { view_up[0], view_up[1], view_up[2] };
    float m[16];
    eye[0] = e[0]; eye[1] = e[1]; eye[2] = e[2];
    fwd[0] = target[0] - e[0]; fwd[1] = target[1] - e[1]; fwd[2] = target[2] - e[2];
    norm(fwd);
    /* right-handed, as the game shows it: looking toward -z, +x is on the right of the screen */
    cross(rgt, fwd, wup);
    norm(rgt);
    cross(up, rgt, fwd);
    m[0] = rgt[0]; m[4] = rgt[1]; m[8] = rgt[2];   m[12] = -(rgt[0] * e[0] + rgt[1] * e[1] + rgt[2] * e[2]);
    m[1] = up[0];  m[5] = up[1];  m[9] = up[2];    m[13] = -(up[0] * e[0] + up[1] * e[1] + up[2] * e[2]);
    m[2] = -fwd[0]; m[6] = -fwd[1]; m[10] = -fwd[2]; m[14] = fwd[0] * e[0] + fwd[1] * e[1] + fwd[2] * e[2];
    m[3] = 0; m[7] = 0; m[11] = 0; m[15] = 1;
    glMatrixMode(GL_MODELVIEW);
    glLoadMatrixf(m);
}

static void projection(void)
{
    float ky = tanf(RAD(fov_half_deg)), kx = ky * (float)W / (float)H;
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glFrustum(-kx * znear, kx * znear, -ky * znear, ky * znear, znear, zfar);
}

/* screen position of a world point with the last camera: x, y in -1..1 (y up); returns 0 behind the camera */
static int to_screen(const float *p, float *sx, float *sy)
{
    float d[3] = { p[0] - eye[0], p[1] - eye[1], p[2] - eye[2] };
    float ky = tanf(RAD(fov_half_deg)), kx = ky * (float)W / (float)H, cz = dot3(d, fwd);
    if (cz < znear) return 0;
    *sx = dot3(d, rgt) / (cz * kx);
    *sy = dot3(d, up) / (cz * ky);
    return 1;
}

static int on_screen(const float *p, float margin)
{
    float sx, sy;
    return to_screen(p, &sx, &sy) && fabsf(sx) < 1.0f + margin && fabsf(sy) < 1.0f + margin;
}

/* 1 if the box is entirely outside one frustum plane */
static int box_outside(const float *bb)
{
    int i, out_n = 0, out_l = 0, out_r = 0, out_t = 0, out_b = 0;
    float ky = tanf(RAD(fov_half_deg)), kx = ky * (float)W / (float)H;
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

/* The PS2 does not cut a triangle at the screen's edge: the game's renderer leaves a room's triangle out whole when
 * one of its corners is behind the camera or outside the graphics chip's guard band (2048 pixels from the screen's
 * middle: 6.4 half screens sideways, 9.1 up and down). Measured in the original (stage 3, the crane's hanging rod, two
 * 1000-long triangles a side: with the game camera's distance written to 1750 and 1500 the rod shows, the far corner
 * 4.3 half screens up; at 1100, 24.6 half screens up, and at 900 and less, behind the camera, it is gone; the same rod
 * is why the original's fly-by of that stage shows no pole before the camera where OpenGL, which cuts, drew one).
 * Returns how many of the n triangles stay; their indices go to out. AS_NOPS2CULL=1 turns the test off. */
static uint16_t *ps2cull_idx;
static uint32_t ps2cull_cap;
static uint32_t ps2cull(const Mesh *m, const uint16_t *idx, uint32_t n)
{
    static int off = -1;
    uint32_t j, kept = 0;
    float ky = tanf(RAD(fov_half_deg)), kx = ky * (float)W / (float)H;
    if (off < 0) off = getenv("AS_NOPS2CULL") != NULL;
    if (off) return n;
    if (n * 3 > ps2cull_cap) { ps2cull_cap = n * 3 + 3000; ps2cull_idx = realloc(ps2cull_idx, ps2cull_cap * sizeof(uint16_t)); }
    for (j = 0; j < n; j++) {
        int c, out = 0;
        for (c = 0; c < 3 && !out; c++) {
            const Vert *v = &m->v[idx[j * 3 + c]];
            float x = v->x - eye[0], y = v->y - eye[1], z = v->z - eye[2];
            float cz = x * fwd[0] + y * fwd[1] + z * fwd[2];
            if (cz < 6.0f) out = 1;
            else {
                float cx = x * rgt[0] + y * rgt[1] + z * rgt[2], cy = x * up[0] + y * up[1] + z * up[2];
                if (fabsf(cx) > cz * kx * 6.4f || fabsf(cy) > cz * ky * 9.14f) out = 1;
            }
        }
        if (out) continue;
        ps2cull_idx[kept * 3] = idx[j * 3]; ps2cull_idx[kept * 3 + 1] = idx[j * 3 + 1]; ps2cull_idx[kept * 3 + 2] = idx[j * 3 + 2];
        kept++;
    }
    return kept;
}

/* Rooms whose solid pass is drawn nearest run first (by the distance from the camera to the middle of each run's
 * triangles): what lies behind something already drawn fails the depth test and is not textured or written. The
 * picture is the same in any order (the pass is solid and depth tested); checked on the PC build, picture for picture.
 * Stage 7's boss room: its backdrop and lower parts were drawn first and then covered (AS_DRAWSTAT: 1.25 screens
 * written for the room's solid pass, 1.00 in this order). AS_NOROOMSORT=1: the file's order, as before. */
static int scene_front_first(void)
{
    static int off = -1;
    if (off < 0) off = getenv("AS_NOROOMSORT") != NULL;
    return !off && scene_is_room && room == 1 && stage == 6;
}

static int scene_pass = -1;             /* draw_scene: -1 both passes, 0 the opaque one only, 1 the blended one only */
static void draw_scene(void)
{
    static struct { float key; uint32_t mesh, batch; } *ord;
    static uint32_t ord_cap;
    uint32_t i, k, q, nord;
    int bound = -2, pass, blended = 0, cur_an = 0, sort;
    /* a room that is seen from inside only (the ending's): its triangles that face away are left out */
    if (scene_cull) { glEnable(GL_CULL_FACE); glFrontFace(scene_cull == 1 ? GL_CCW : GL_CW); }
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    /* Two passes: everything opaque, then the textures with transparent texels (the grating floors of stages 1
       to 5), blended over what lies below them as the original does (seen in PCSX2: the machinery and the blue
       lamps under the floor of stage 2 show through the grating). The second pass costs a blended layer the
       size of the floor on screen and brings the parts below it into view (they were hidden by depth before). */
    /* In the game's rooms the second pass is drawn after the models (scene_pass 0, then 1; draw_world): the glass
       over the walkways of stage 5 lies above the players, and drawn before them it hid them. */
    for (i = 0; i < ntex; i++) blended |= tex_blend[i];
    for (pass = 0; pass < 2; pass++) {
    if (scene_pass >= 0 && pass != scene_pass) continue;
    if (DS_SKIP(DS_ROOM + pass)) continue;
    if (pass == 1 && !blended) break;
    ds_set(DS_ROOM + pass);
    if (pass == 1) {
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0.0f);
    }
    /* the runs to draw, in the file's order; the solid pass of a room in scene_front_first()'s list nearest first */
    nord = 0;
    sort = pass == 0 && scene_front_first();
    for (i = 0; i < nmesh; i++) {
        const Mesh *m = &meshes[i];
        if (box_outside(m->bb)) continue;
        for (k = 0; k < m->nbatch; k++) {
            const Batch *b = &m->batch[k];
            int bl = b->tex >= 0 && tex_blend[b->tex];
            float key = 0;
            uint32_t at;
            if (bl != pass) continue;
            if (b->boxed && box_outside(b->bb)) continue;
            if (nord == ord_cap) { ord_cap = ord_cap * 2 + 256; ord = realloc(ord, ord_cap * sizeof *ord); }
            if (sort) {
                float dx = b->cen[0] - eye[0], dy = b->cen[1] - eye[1], dz = b->cen[2] - eye[2];
                key = dx * dx + dy * dy + dz * dz;
            }
            for (at = nord; sort && at > 0 && ord[at - 1].key > key; at--) ord[at] = ord[at - 1];
            ord[at].key = key; ord[at].mesh = i; ord[at].batch = k;
            nord++;
        }
    }
    {
        const Mesh *cur = NULL;
        for (q = 0; q < nord; q++) {
            const Mesh *m = &meshes[ord[q].mesh];
            const Batch *b = &m->batch[ord[q].batch];
            if (m != cur) {
                glVertexPointer(3, GL_FLOAT, sizeof(Vert), &m->v[0].x);
                glTexCoordPointer(2, GL_FLOAT, sizeof(Vert), &m->v[0].u);
                glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Vert), &m->v[0].r);
                cur = m;
            }
            if (b->tex != bound) {
                if (b->tex < 0) glDisable(GL_TEXTURE_2D);
                else {
                    if (bound < 0) glEnable(GL_TEXTURE_2D);
                    glBindTexture(GL_TEXTURE_2D, texid[b->tex]);
                }
                bound = b->tex;
            }
            if (scene_nanim) {                      /* a texture that moves (UV animation): its transform as the texture matrix */
                int an = b->tex >= 0 ? tex_anim[b->tex] : 0;
                if (an != cur_an) {
                    glMatrixMode(GL_TEXTURE);
                    if (an) { float tm[16]; scene_anim_matrix(&scene_anim[an - 1], (float)frame_no / 48.0f, tm); glLoadMatrixf(tm); }
                    else glLoadIdentity();
                    glMatrixMode(GL_MODELVIEW);
                    cur_an = an;
                }
            }
            if (b->nsub) {                          /* a solid run cut by place (load_scene): only its parts on the screen, in one call */
                static uint16_t *part_idx;
                static uint32_t part_cap;
                const SubB *sb = m->sub + b->sub0;
                const uint16_t *lg = m->idx + b->first + b->count - b->nlong * 3;
                uint32_t n3 = 0, s, kl = b->nlong;
                if (part_cap < b->count) { part_cap = b->count + 3000; part_idx = realloc(part_idx, part_cap * sizeof(uint16_t)); }
                for (s = 0; s < b->nsub; s++) {
                    if (box_outside(sb[s].bb)) continue;
                    memcpy(part_idx + n3, m->idx + sb[s].first, sb[s].count * sizeof(uint16_t));
                    n3 += sb[s].count;
                }
                if (b->nlong) {                     /* the large triangles: whole or not at all (ps2cull) */
                    kl = ps2cull(m, lg, b->nlong);
                    memcpy(part_idx + n3, kl != b->nlong ? ps2cull_idx : lg, kl * 3 * sizeof(uint16_t));
                    n3 += kl * 3;
                }
                if (n3) {
                    glDrawElements(GL_TRIANGLES, (GLsizei)n3, GL_UNSIGNED_SHORT, n3 == b->count ? m->idx + b->first : part_idx);
                    if (ds_on) ds_elems(&m->v[0].x, sizeof(Vert), n3 == b->count ? m->idx + b->first : part_idx, n3);
                    tris_drawn += n3 / 3;
                    batches_drawn++;
                }
                continue;
            }
            if (b->nlong) {                         /* the large triangles: whole or not at all (ps2cull) */
                const uint16_t *lg = m->idx + b->first + b->count - b->nlong * 3;
                uint32_t kept = ps2cull(m, lg, b->nlong);
                if (kept != b->nlong) {
                    if (b->count > b->nlong * 3) {
                        glDrawElements(GL_TRIANGLES, (GLsizei)(b->count - b->nlong * 3), GL_UNSIGNED_SHORT, m->idx + b->first);
                        if (ds_on) ds_elems(&m->v[0].x, sizeof(Vert), m->idx + b->first, b->count - b->nlong * 3);
                        batches_drawn++;
                    }
                    if (kept) { glDrawElements(GL_TRIANGLES, (GLsizei)(kept * 3), GL_UNSIGNED_SHORT, ps2cull_idx); batches_drawn++; if (ds_on) ds_elems(&m->v[0].x, sizeof(Vert), ps2cull_idx, kept * 3); }
                    tris_drawn += b->count / 3 - b->nlong + kept;
                    continue;
                }
            }
            glDrawElements(GL_TRIANGLES, (GLsizei)b->count, GL_UNSIGNED_SHORT, m->idx + b->first);
            if (ds_on) ds_elems(&m->v[0].x, sizeof(Vert), m->idx + b->first, b->count);
            tris_drawn += b->count / 3;
            batches_drawn++;
        }
    }
    }
    if (blended) { glDisable(GL_BLEND); glDisable(GL_ALPHA_TEST); }
    if (cur_an) { glMatrixMode(GL_TEXTURE); glLoadIdentity(); glMatrixMode(GL_MODELVIEW); }
    glEnable(GL_TEXTURE_2D);
    glDisableClientState(GL_VERTEX_ARRAY);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_COLOR_ARRAY);
    glDisable(GL_CULL_FACE);
}

static void write_ppm(const char *prefix, int frame)
{
    char name[512];
    unsigned char *buf = malloc((size_t)W * H * 4);
    FILE *f;
    int y, x;
    snprintf(name, sizeof name, "%s%05d.ppm", prefix, frame);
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

/* ================================================================ collision (build-tools/rwcoll.py) */
#define MAXDYN 256
static float *coll;                 /* 9 floats per triangle: the walls, then room for the doors' leaves */
static float *cbox;                 /* per triangle: min x, max x, min z, max z */
static float *floors;

static void coll_bounds(uint32_t first, uint32_t n)
{
    uint32_t i;
    for (i = first; i < first + n; i++) {
        const float *t = coll + i * 9;
        float *b = cbox + i * 4;
        b[0] = t[0] < t[3] ? (t[0] < t[6] ? t[0] : t[6]) : (t[3] < t[6] ? t[3] : t[6]);
        b[1] = t[0] > t[3] ? (t[0] > t[6] ? t[0] : t[6]) : (t[3] > t[6] ? t[3] : t[6]);
        b[2] = t[2] < t[5] ? (t[2] < t[8] ? t[2] : t[8]) : (t[5] < t[8] ? t[5] : t[8]);
        b[3] = t[2] > t[5] ? (t[2] > t[8] ? t[2] : t[8]) : (t[5] > t[8] ? t[5] : t[8]);
    }
}
static uint32_t nwall, nfloor, ndyn;

static void load_coll(const char *name)
{
    FILE *f = data_open(name, 1);
    char magic[4];
    uint32_t n[2];
    free(coll); free(floors); free(cbox);
    ndyn = 0;
    if (fread(magic, 1, 4, f) != 4 || memcmp(magic, "ASW1", 4) || fread(n, 4, 2, f) != 2) die("not a collision file");
    coll = malloc((size_t)(n[0] + MAXDYN) * 36);
    cbox = malloc((size_t)(n[0] + MAXDYN) * 16);
    floors = malloc((size_t)(n[1] ? n[1] : 1) * 36);
    if (fread(coll, 36, n[0], f) != n[0] || fread(floors, 36, n[1], f) != n[1]) die("short collision file");
    nwall = n[0]; nfloor = n[1];
    coll_bounds(0, nwall);
    fclose(f);
}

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

/* The game's wall rule: a sphere, centered one radius above the feet, is pushed out of the wall model and the
 * doors' leaves with y ignored. Returns the number of pushes. */
static int push_out_of_walls(float *pos, float radius)
{
    int pass, hits = 0;
    uint32_t i;
    for (pass = 0; pass < 3; pass++) {
        int any = 0;
        for (i = 0; i < nwall + ndyn; i++) {
            float c[3] = { pos[0], pos[1] + radius, pos[2] }, q[3], dx, dz, d2, d;
            const float *bx = cbox + i * 4;
            if (c[0] + radius < bx[0] || c[0] - radius > bx[1] || c[2] + radius < bx[2] || c[2] - radius > bx[3]) continue;
            closest_on_tri(q, c, coll + i * 9);
            dx = c[0] - q[0]; dz = c[2] - q[2];
            d2 = dx * dx + (c[1] - q[1]) * (c[1] - q[1]) + dz * dz;
            if (d2 >= radius * radius) continue;
            d = sqrtf(dx * dx + dz * dz);
            if (d < 0.001f) continue;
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
    for (i = 0; i < nfloor; i++) {
        const float *t = floors + i * 9;
        float s1 = (t[3] - t[0]) * (pos[2] - t[2]) - (t[5] - t[2]) * (pos[0] - t[0]);
        float s2 = (t[6] - t[3]) * (pos[2] - t[5]) - (t[8] - t[5]) * (pos[0] - t[3]);
        float s3 = (t[0] - t[6]) * (pos[2] - t[8]) - (t[2] - t[8]) * (pos[0] - t[6]);
        if ((s1 >= 0 && s2 >= 0 && s3 >= 0) || (s1 <= 0 && s2 <= 0 && s3 <= 0)) return 1;
    }
    return nfloor == 0;
}

/* first hit of the segment a-b with the walls and door leaves: the fraction 0..1 along it, or -1; n = the normal */
static float seg_hits_walls(const float *a, const float *b, float *n)
{
    float best = -1.0f, d[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] };
    float x0 = a[0] < b[0] ? a[0] : b[0], x1 = a[0] > b[0] ? a[0] : b[0], z0 = a[2] < b[2] ? a[2] : b[2], z1 = a[2] > b[2] ? a[2] : b[2];
    uint32_t i;
    for (i = 0; i < nwall + ndyn; i++) {
        const float *t = coll + i * 9, *bx = cbox + i * 4;
        if (x1 < bx[0] || x0 > bx[1] || z1 < bx[2] || z0 > bx[3]) continue;
        float e1[3] = { t[3] - t[0], t[4] - t[1], t[5] - t[2] }, e2[3] = { t[6] - t[0], t[7] - t[1], t[8] - t[2] };
        float p[3], q[3], s[3], det, u, v, f;
        cross(p, d, e2);
        det = dot3(e1, p);
        if (fabsf(det) < 1e-6f) continue;
        s[0] = a[0] - t[0]; s[1] = a[1] - t[1]; s[2] = a[2] - t[2];
        u = dot3(s, p) / det;
        if (u < 0 || u > 1) continue;
        cross(q, s, e1);
        v = dot3(d, q) / det;
        if (v < 0 || u + v > 1) continue;
        f = dot3(e2, q) / det;
        if (f < 0 || f > 1 || (best >= 0 && f >= best)) continue;
        best = f;
        if (n) { cross(n, e1, e2); norm(n); if (dot3(n, d) > 0) { n[0] = -n[0]; n[1] = -n[1]; n[2] = -n[2]; } }
    }
    return best;
}

/* distance of point c from the segment a-b (the game's segment against sphere test) */
static float seg_point_dist(const float *a, const float *b, const float *c)
{
    float ab[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, ac[3] = { c[0] - a[0], c[1] - a[1], c[2] - a[2] };
    float l2 = dot3(ab, ab), t = l2 > 0 ? dot3(ac, ab) / l2 : 0, d[3];
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    d[0] = ac[0] - ab[0] * t; d[1] = ac[1] - ab[1] * t; d[2] = ac[2] - ab[2] * t;
    return sqrtf(dot3(d, d));
}

/* ================================================================ sound */
#define NSOUND 160
#define NVOICE 16
/* 48 kHz mono; a looping sample (the game's VAG loop flags, se_loops.txt) starts over at `loop` until it is stopped */
typedef struct { int16_t *pcm; uint32_t n, loop; int looped; } Sample;
typedef struct { const Sample *s; uint32_t pos, frac, step; int vol, loop, serial; } Voice;     /* step: 16.16 samples per output sample */
static Sample sample[2][NSOUND];
static int sound_bank;                                     /* 0 = the stages' bank, 1 = the boss rooms' */
static Voice voice[NVOICE];
/* music: a 48 kHz stereo WAV, read from its file a little ahead of what is played */
#define MUSRING 32768                                      /* frames, a power of two */
static int16_t mus_ring[MUSRING * 2];
static volatile uint32_t mus_r, mus_w;
static FILE *mus_f;
static long mus_start;
static uint32_t mus_frames, mus_at;
static int mus_ch = 2;                          /* the music file's channels (the jingles are mono) */
static int p1_char, opt_mono, opt_vib = 1;      /* the menus' choices: who player 1 is; sound in mono; vibration */
/* The mix's two gains, of 256, as the game's sound chip has them (read from the chip's registers in save states of
 * the running original, never played): the music is a PCM stream through the chip's core input at volume 0x3FFF of
 * 0x8000 = half; an effect's voice plays its sample times its volume word / 0x4000 (0xAFF, the plain request: 0.172);
 * the master volume is 0x3FFF (full). So music 128, effects 44 * word / 0xAFF. The port had 110 and 90: its effects
 * were 2.4 times (7.6 dB) too loud against the music. AS_SEVOL, AS_MUSVOL change them. */
static int sound_on, music_vol = 128, se_vol = 44;
static volatile int mus_gain = 256;             /* the music's fade, of 256 (music_fade) */
static int mus_gain_now = 256;                  /* the fade's value the stream plays at (audio_cb: taken once a half buffer) */
static uint32_t mus_latch_n;                    /* sample frames until it is taken again */
static SDL_AudioDeviceID audio_dev;

static int16_t *read_wav(FILE *f, uint32_t *frames, int *channels)
{
    uint8_t h[12], c[8];
    int16_t *out = NULL;
    int ch = 1;
    if (fread(h, 1, 12, f) != 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4)) return NULL;
    while (fread(c, 1, 8, f) == 8) {
        uint32_t n = c[4] | c[5] << 8 | c[6] << 16 | (uint32_t)c[7] << 24;
        if (!memcmp(c, "fmt ", 4)) {
            uint8_t fm[16];
            if (n < 16 || fread(fm, 1, 16, f) != 16) return NULL;
            ch = fm[2];
            fseek(f, (long)(n - 16 + (n & 1)), SEEK_CUR);
        } else if (!memcmp(c, "data", 4)) {
            out = malloc(n ? n : 2);
            n = (uint32_t)fread(out, 1, n, f);
            *frames = n / 2 / (uint32_t)(ch ? ch : 1);
            *channels = ch;
            return out;
        } else fseek(f, (long)(n + (n & 1)), SEEK_CUR);
    }
    return NULL;
}

static void audio_cb(void *user, Uint8 *stream, int len)
{
    int16_t *o = (int16_t *)stream;
    int n = len / 4, i, k;
    (void)user;
    for (i = 0; i < n; i++) {
        int l = 0, r = 0;
        if (mus_r != mus_w) {
            uint32_t at = mus_r & (MUSRING - 1);
            int mv;
            /* The game's stream player (BGM.IRX, read in the eighth and ninth passes) only stores a volume command; its
               thread writes it to the chip when it wakes on a transfer interrupt, once every half buffer: 19,200
               sample frames of a stereo file (24 game frames), 21,760 of a mono one (27.2), counted from the stream's
               start, which takes the stored volume at once. So a fade is heard in steps: the same here. */
            if (mus_latch_n == 0) { mus_gain_now = mus_gain; mus_latch_n = mus_ch == 1 ? 21760u : 19200u; }
            mus_latch_n--;
            mv = music_vol * mus_gain_now >> 8;
            l = mus_ring[at * 2] * mv >> 8; r = mus_ring[at * 2 + 1] * mv >> 8;
            mus_r++;
        }
        for (k = 0; k < NVOICE; k++) {
            Voice *v = &voice[k];
            int smp;
            if (!v->s) continue;
            smp = v->s->pcm[v->pos] * v->vol >> 8;
            l += smp; r += smp;
            v->frac += v->step; v->pos += v->frac >> 16; v->frac &= 0xFFFF;
            if (v->pos >= v->s->n) {
                if (v->loop && v->s->n > v->s->loop) v->pos = v->s->loop + (v->pos - v->s->n) % (v->s->n - v->s->loop);
                else v->s = NULL;
            }
        }
        if (opt_mono) l = r = (l + r) / 2;
        o[i * 2] = (int16_t)(l > 32767 ? 32767 : l < -32768 ? -32768 : l);
        o[i * 2 + 1] = (int16_t)(r > 32767 ? 32767 : r < -32768 ? -32768 : r);
    }
}

/* sound effect by the game's id (se_NNN.wav, 48 kHz mono, in the data folder) */
static int se_log, se_count[2][NSOUND], se_miss[2][NSOUND];

static void se_report(void)
{
    int b, i;
    if (!se_log) return;
    for (b = 0; b < 2; b++) {
        printf("as_view: sound bank %d played:", b + 2);
        for (i = 0; i < NSOUND; i++) if (se_count[b][i]) printf(" %02X x%d%s", i, se_count[b][i], se_miss[b][i] == 2 ? " (SILENT)" : se_miss[b][i] == 1 ? " (other bank)" : "");
        printf("\n");
    }
}

/* The game's two calls: hdAsSePlay(id) is SePlayEx(id, 0xAFF, 0x1000). Volume is the sound chip's (0x3FFF full),
 * pitch its rate word (0x1000 = the sample's own 48 kHz, 0x800 an octave down). Returns a handle for se_stop /
 * se_volume (0 = nothing started). A sample with the game's loop flags goes round until it is stopped, as on the
 * console (the boss death rumble 0x3F, the stage 1 boss's hum 0x33, the flame 0x25).
 * AS_SELOG=2 prints every request with the logic frame (to set against the original's log, as-compare). */
static int snd_frame, se_serial;

/* loop: go round (only for a sample with loop flags, and only when the caller keeps the handle to stop it: the
 * game's SeLoopStart; a plain request plays such a sample once through) */
static int se_start(int id, int vol, int pitch, int loop)
{
    int k, best = -1;
    uint32_t most = 0;
    const Sample *sm;
    if (id < 0 || id >= NSOUND) return 0;
    if (se_log) {                                   /* AS_SELOG: which effects were asked for, and which have no sound */
        se_count[sound_bank][id]++;
        if (!sample[sound_bank][id].pcm) se_miss[sound_bank][id] = sample[!sound_bank][id].pcm ? 1 : 2;
        if (se_log > 1) printf("as_view: se frame %d id %02X vol %04X pitch %04X%s\n", snd_frame, id, vol, pitch, loop ? " loop" : "");
    }
    if (!sound_on) return 0;
    /* an effect the room's bank does not have is taken from the other bank (the stages' shell landing 0x3D and
     * crow bite 0x3C are only in the boss rooms' bank) */
    sm = sample[sound_bank][id].pcm ? &sample[sound_bank][id] : &sample[!sound_bank][id];
    if (!sm->pcm) return 0;
    SDL_LockAudioDevice(audio_dev);
    for (k = 0; k < NVOICE; k++) {
        if (!voice[k].s) { best = k; break; }
        if (voice[k].pos >= most && !voice[k].loop) { most = voice[k].pos; best = k; }
    }
    if (best >= 0) {
        Voice *v = &voice[best];
        v->s = sm; v->pos = 0; v->frac = 0; v->step = (uint32_t)pitch << 4;
        v->vol = se_vol * vol / 0xAFF; v->loop = loop && sm->looped;
        v->serial = ++se_serial;
    }
    SDL_UnlockAudioDevice(audio_dev);
    return best >= 0 ? (se_serial << 5) | best : 0;
}

static int se_play_ex(int id, int vol, int pitch) { return se_start(id, vol, pitch, 0); }
static int se_loop_ex(int id, int vol, int pitch) { return se_start(id, vol, pitch, 1); }
static void se_play(int id) { se_start(id, 0xAFF, 0x1000, 0); }

/* stops the voice a handle names, if it still plays that request */
static void se_stop(int *handle)
{
    int h = *handle;
    *handle = 0;
    if (se_log > 1 && h) printf("as_view: se frame %d stop\n", snd_frame);
    if (!h || !sound_on) return;
    SDL_LockAudioDevice(audio_dev);
    if (voice[h & 31].serial == h >> 5) voice[h & 31].s = NULL;
    SDL_UnlockAudioDevice(audio_dev);
}

static void se_volume(int handle, int vol)
{
    if (!handle || !sound_on) return;
    SDL_LockAudioDevice(audio_dev);
    if (voice[handle & 31].serial == handle >> 5) voice[handle & 31].vol = se_vol * (vol < 0 ? 0 : vol) / 0xAFF;
    SDL_UnlockAudioDevice(audio_dev);
}

/* A looping sample that something keeps going: the game's SeLoopStart 0x18CFD0 / SeLoopRestart 0x18CF40 (start it
 * if its handle is free) and SeLoopStop 0x18CEF0. `on` is the game's "handle is not -1", kept apart from the
 * voice so that it also works with the sound off; se_stop_loops clears every one of them. */
typedef struct { int on, h, id; } Loop;
#define MAXLOOP 16
static Loop *loop_reg[MAXLOOP];
static int nloop_reg;

static void loop_on(Loop *l, int id, int vol, int pitch)
{
    int k;
    if (l->on) return;
    for (k = 0; k < nloop_reg; k++) if (loop_reg[k] == l) break;
    if (k == nloop_reg && nloop_reg < MAXLOOP) loop_reg[nloop_reg++] = l;
    l->h = se_loop_ex(id, vol, pitch); l->on = 1; l->id = id;
}

static void loop_off(Loop *l)
{
    if (!l->on) return;
    if (se_log > 1) printf("as_view: se frame %d id %02X loop stopped\n", snd_frame, l->id);
    se_stop(&l->h);
    l->on = 0;
}

/* every looping voice off (a room change, a demo, the title) */
static int flame_snd[2];                        /* the flame thrower's loop, per player (flame_sound) */
static void se_stop_loops(void)
{
    int k;
    flame_snd[0] = flame_snd[1] = 0;
    for (k = 0; k < nloop_reg; k++) { loop_reg[k]->on = 0; loop_reg[k]->h = 0; }
    if (!sound_on) return;
    SDL_LockAudioDevice(audio_dev);
    for (k = 0; k < NVOICE; k++) if (voice[k].s && voice[k].loop) voice[k].s = NULL;
    SDL_UnlockAudioDevice(audio_dev);
}

/* the music's level: to `to` (0..1) over `frames` logic frames (the game's hdAsSoundFade); stepped in music_pump */
static float mus_g = 256, mus_g_to = 256, mus_g_step;
static int mus_now = -1, mus_loop_mode;
static uint32_t mus_loop_start, mus_loop_end;

static int mus_wait, mus_wait_track;            /* a track that starts after a wait (music_track_after) */
static float mus_wait_fade;
static void music_fade(float frames, float to)
{
    if (to <= 0) mus_wait = 0;
    if (se_log > 1) printf("as_view: music frame %d fade to %.2f over %.0f\n", snd_frame, to, frames);
    mus_g_to = to * 256.0f;
    if (frames <= 0) { mus_g = mus_g_to; mus_gain = (int)mus_g; mus_g_step = 0; }
    else mus_g_step = fabsf(mus_g_to - mus_g) / frames;
}

/* a track from its start: at once (fade_in 0) or coming up over fade_in frames. The same track again is left
 * playing, but its level is put back (a fade-out may have run). */
static void music_track_in(int track, float fade_in)
{
    char name[32];
    void music_play(const char *name);
    /* the game's table (0x3A0820): how each track goes on at its end: 2 = from `end` back to `start` (sample
       frames), 1 = the whole file again, 0 = once (the jingles, BGM12 of the first ending scene, BGM13 of the
       staff roll) */
    static const struct { int track, mode; uint32_t start, end; } loops[] = {
        { 2, 2, 0, 4933985 }, { 3, 2, 61965, 4157476 }, { 4, 2, 0, 4352256 }, { 5, 2, 279308, 4106512 }, { 6, 2, 0, 3612325 },
        { 7, 2, 0, 5087944 }, { 8, 2, 1219794, 3656905 }, { 9, 2, 547920, 3824975 }, { 10, 2, 1178713, 5187328 },
        { 11, 2, 243360, 2171411 }, { 14, 2, 82934, 2187421 }, { 15, 1, 0, 0 } };
    int i;
    mus_wait = 0;
    if (track == mus_now && mus_g_to >= 256.0f) return;     /* already playing (a track that was faded out starts again) */
    mus_now = track;
    if (se_log > 1) printf("as_view: music frame %d track %d fade-in %.0f\n", snd_frame, track, fade_in);
    snprintf(name, sizeof name, track >= 100 ? "jgl%02d.wav" : "bgm%02d.wav", track % 100);
    mus_g = fade_in > 0 ? 0 : 256.0f; mus_gain = (int)mus_g; mus_g_to = 256.0f; mus_g_step = fade_in > 0 ? 256.0f / fade_in : 0;
    mus_loop_mode = 0; mus_loop_start = mus_loop_end = 0;
    for (i = 0; i < (int)(sizeof loops / sizeof loops[0]); i++)
        if (loops[i].track == track) { mus_loop_mode = loops[i].mode; mus_loop_start = loops[i].start; mus_loop_end = loops[i].end; }
    music_play(name);
}

static void music_track(int track) { music_track_in(track, 0); }

/* A stream that starts `wait` frames after it is asked for, silent until then. The game has no wait of its own
 * (its stream player, BGM.IRX, read whole in the eighth pass: open, seek, a preload of two reads, start, each step
 * waited for and no timer anywhere), so what passes between the request and the first sample is the disc drive's
 * time. By the player's rules on a console's DVD drive (the disc is a DVD; 2.2 to 5.5 MB a second, seeks of 0.1 to
 * 0.3 s): the stage's music, whose file is opened before the start demo, needs its commands (3 frames), a seek back
 * and a preload of 307,200 bytes: 12 to 24 frames, the port takes the middle, 18 (the emulator measured 14 to 22);
 * the boss room's music, asked for while the slot still holds the entry jingle (stop, close, open, a first preload,
 * seek, a second preload): 32 to 100 frames, the port takes 66 (the emulator's 180 lies above that range).
 * AS_NOMUSWAIT=1: no wait (tests). */
static void music_track_after(int track, float fade_in, int wait)
{
    if (wait <= 0 || getenv("AS_NOMUSWAIT") || (track == mus_now && mus_g_to >= 256.0f)) { music_track_in(track, fade_in); return; }
    music_fade(0, 0);
    mus_wait = wait; mus_wait_track = track; mus_wait_fade = fade_in;
    if (se_log > 1) printf("as_view: music frame %d track %d asked, starts in %d\n", snd_frame, track, wait);
}
#define MUS_WAIT_STAGE 18
#define MUS_WAIT_BOSS 66

void music_play(const char *name)
{
    FILE *f, *old;
    uint8_t h[12], c[8];
    long start = 0;
    uint32_t frames = 0;
    int ch = 0;
    if (!sound_on) return;
    f = data_open(name, 0);
    if (f && fread(h, 1, 12, f) == 12 && !memcmp(h, "RIFF", 4) && !memcmp(h + 8, "WAVE", 4))
        while (fread(c, 1, 8, f) == 8) {
            uint32_t n = c[4] | c[5] << 8 | c[6] << 16 | (uint32_t)c[7] << 24;
            if (!memcmp(c, "fmt ", 4)) { uint8_t fm[16]; if (n < 16 || fread(fm, 1, 16, f) != 16) break; ch = fm[2]; fseek(f, (long)(n - 16 + (n & 1)), SEEK_CUR); }
            else if (!memcmp(c, "data", 4)) { start = ftell(f); frames = ch == 1 ? n / 2 : n / 4; break; }
            else fseek(f, (long)(n + (n & 1)), SEEK_CUR);
        }
    /* (The jingles, jgl02 / jgl03 / jgl07, are mono files. Only stereo files were taken here until the port's mix was
       set against a recording of the original's sound: the stage start's and the result's jingles had never played.) */
    if (f && ((ch != 2 && ch != 1) || !frames)) { fclose(f); f = NULL; }
    SDL_LockAudioDevice(audio_dev);
    mus_ch = ch == 1 ? 1 : 2;
    old = mus_f; mus_f = f; mus_start = start; mus_frames = frames; mus_at = 0; mus_r = mus_w = 0; mus_latch_n = 0;
    SDL_UnlockAudioDevice(audio_dev);
    if (old) fclose(old);
}

/* keeps the music's buffer filled; called once a frame */
/* once a logic frame: the music's fade */
static void music_step(int frame)
{
    snd_frame = frame;
    if (mus_wait > 0 && --mus_wait == 0) music_track_in(mus_wait_track, mus_wait_fade);
    if (mus_g != mus_g_to) {
        if (mus_g < mus_g_to) { if ((mus_g += mus_g_step) > mus_g_to || mus_g_step <= 0) mus_g = mus_g_to; }
        else if ((mus_g -= mus_g_step) < mus_g_to || mus_g_step <= 0) mus_g = mus_g_to;
        mus_gain = (int)mus_g;
    }
}

static void music_pump(void)
{
    while (mus_f && MUSRING - (mus_w - mus_r) > 4096) {
        uint32_t at = mus_w & (MUSRING - 1), n = 2048;
        uint32_t end = mus_loop_mode == 2 && mus_loop_end > mus_loop_start && mus_loop_end <= mus_frames ? mus_loop_end : mus_frames;
        uint32_t back = mus_loop_mode == 2 && mus_loop_start < end ? mus_loop_start : 0;
        if (n > MUSRING - at) n = MUSRING - at;
        if (mus_at >= end) n = 0; else if (n > end - mus_at) n = end - mus_at;
        if (n == 0 || fread(mus_ring + at * 2, (size_t)(2 * mus_ch), n, mus_f) != n) {
            if (mus_loop_mode == 0) break;          /* a track that plays once: silence after it */
            fseek(mus_f, mus_start + (long)back * 2 * mus_ch, SEEK_SET); mus_at = back;     /* the track goes on from its loop point */
            continue;
        }
        if (mus_ch == 1) {                          /* a mono file: each sample to both sides (from the block's end, in place) */
            int16_t *q = mus_ring + at * 2;
            uint32_t k;
            for (k = n; k-- > 0; ) q[k * 2] = q[k * 2 + 1] = q[k];
        }
        mus_at += n; mus_w += n;
    }
}

static int stage_track(int boss)
{
    static const int boss_tracks[7] = { 9, 8, 9, 8, 9, 8, 10 };
    extern int stage_no(void);
    return boss ? boss_tracks[stage_no() % 7] : stage_no() + 2;
}

static void sound_init(void)
{
    SDL_AudioSpec want, have;
    int id, loaded = 0, nloop = 0;
    if (getenv("AS_NOSOUND")) return;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) { printf("as_view: no sound: %s\n", SDL_GetError()); return; }
    memset(&want, 0, sizeof want);
    want.freq = 48000; want.format = AUDIO_S16SYS; want.channels = 2; want.samples = 1024; want.callback = audio_cb;
    audio_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (!audio_dev) { printf("as_view: no sound: %s\n", SDL_GetError()); return; }
    for (id = 0; id < NSOUND * 2; id++) {
        char name[32];
        FILE *f;
        int ch = 1;
        Sample *sm = &sample[id / NSOUND][id % NSOUND];
        snprintf(name, sizeof name, id < NSOUND ? "se_%03d.wav" : "sb_%03d.wav", id % NSOUND);
        f = data_open(name, 0);
        if (!f) continue;
        sm->pcm = read_wav(f, &sm->n, &ch);
        if (ch != 1 || sm->n == 0) { free(sm->pcm); sm->pcm = NULL; }
        else loaded++;
        fclose(f);
    }
    {   /* se_loops.txt (make_port_data.py): "<se|sb> <slot> <first sample of the loop>" for the samples that loop */
        FILE *f = data_open("se_loops.txt", 0);
        char pre[8];
        int slot;
        unsigned at;
        while (f && fscanf(f, "%7s %d %u", pre, &slot, &at) == 3) {
            Sample *sm;
            if (slot < 0 || slot >= NSOUND) continue;
            sm = &sample[pre[1] == 'b'][slot];
            if (sm->pcm && at < sm->n) { sm->loop = at; sm->looped = 1; nloop++; }
        }
        if (f) fclose(f);
    }
    sound_on = 1;
    SDL_PauseAudioDevice(audio_dev, 0);
    printf("as_view: sound %d Hz, %d effects, %d of them looping\n", have.freq, loaded, nloop);
}

/* ================================================================ text and flat shapes */
static GLuint font_tex, glow_tex, gfont_tex, logo_tex, ui_tex, map_tex, uib_tex, uic_tex;
static int logo_w, logo_h, ui_w, ui_h;
static float map_t;                             /* frames the stage map stays up (a player stands at a map terminal) */
/* fx.bin (make_port_data.py), 512 x 256: the 16 explosion frames in two rows of 64 x 64, then at y 128 the soft
 * glow, the ball, the smoke (64 x 64 each) and the shot (64 x 128) of the game's TEXALL.FBC */
static GLuint fx_tex;
static int hiscore;

/* a piece of a picture: px, py, pw, ph in the texture's pixels, drawn at x, y in the size w, h */
static void blit(GLuint tex, int tw, int th, float px, float py, float pw, float ph, float x, float y, float w, float h, uint32_t rgba)
{
    glBindTexture(GL_TEXTURE_2D, tex);
    glColor4ub((uint8_t)(rgba >> 24), (uint8_t)(rgba >> 16), (uint8_t)(rgba >> 8), (uint8_t)rgba);
    glBegin(GL_QUADS);
    glTexCoord2f(px / (float)tw, py / (float)th); glVertex2f(x, y);
    glTexCoord2f((px + pw) / (float)tw, py / (float)th); glVertex2f(x + w, y);
    glTexCoord2f((px + pw) / (float)tw, (py + ph) / (float)th); glVertex2f(x + w, y + h);
    glTexCoord2f(px / (float)tw, (py + ph) / (float)th); glVertex2f(x, y + h);
    glEnd();
}

/* a picture file of build-tools/make_port_data.py: "ASI1", width, height, RGBA */
static GLuint load_image(const char *name, int *w, int *h)
{
    FILE *f = data_open(name, 0);
    char magic[4];
    uint32_t hd[2];
    uint8_t *px;
    GLuint t = 0;
    if (!f) return 0;
    if (fread(magic, 1, 4, f) == 4 && !memcmp(magic, "ASI1", 4) && fread(hd, 4, 2, f) == 2 && (px = malloc(hd[0] * hd[1] * 4))) {
        if (fread(px, 4, hd[0] * hd[1], f) == hd[0] * hd[1]) {
            glGenTextures(1, &t);
            glBindTexture(GL_TEXTURE_2D, t);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, (GLsizei)hd[0], (GLsizei)hd[1], 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
            if (w) *w = (int)hd[0];
            if (h) *h = (int)hd[1];
        }
        free(px);
    }
    fclose(f);
    return t;
}
static const char font_chars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789:-/.!* ";
static const uint8_t font_rows[][7] = {
    {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}, {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}, {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E},
    {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E}, {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}, {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10},
    {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}, {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}, {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E},
    {0x07,0x02,0x02,0x02,0x02,0x12,0x0C}, {0x11,0x12,0x14,0x18,0x14,0x12,0x11}, {0x10,0x10,0x10,0x10,0x10,0x10,0x1F},
    {0x11,0x1B,0x15,0x15,0x11,0x11,0x11}, {0x11,0x19,0x15,0x13,0x11,0x11,0x11}, {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E},
    {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}, {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}, {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11},
    {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}, {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}, {0x11,0x11,0x11,0x11,0x11,0x11,0x0E},
    {0x11,0x11,0x11,0x11,0x11,0x0A,0x04}, {0x11,0x11,0x11,0x15,0x15,0x1B,0x11}, {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11},
    {0x11,0x11,0x0A,0x04,0x04,0x04,0x04}, {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F},
    {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}, {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}, {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F},
    {0x1F,0x02,0x04,0x02,0x01,0x11,0x0E}, {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}, {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E},
    {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}, {0x1F,0x01,0x02,0x04,0x08,0x08,0x08}, {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E},
    {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C},
    {0x00,0x04,0x04,0x00,0x04,0x04,0x00}, {0x00,0x00,0x00,0x1F,0x00,0x00,0x00}, {0x01,0x01,0x02,0x04,0x08,0x10,0x10},
    {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C}, {0x04,0x04,0x04,0x04,0x04,0x00,0x04}, {0x00,0x11,0x0A,0x04,0x0A,0x11,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00},
};

static void font_init(void)
{
    static uint8_t px[128 * 32 * 4];
    int g, x, y, n = (int)strlen(font_chars);
    for (g = 0; g < n; g++)
        for (y = 0; y < 7; y++)
            for (x = 0; x < 5; x++)
                if (font_rows[g][y] & (0x10 >> x)) {
                    uint8_t *p = px + (((g / 16) * 8 + y) * 128 + (g % 16) * 8 + x) * 4;
                    p[0] = p[1] = p[2] = p[3] = 255;
                }
    {   /* the lights' texture: a round glow, bright in the middle */
        static uint8_t g[32 * 32 * 4];
        for (y = 0; y < 32; y++)
            for (x = 0; x < 32; x++) {
                float dx = ((float)x - 15.5f) / 15.5f, dy = ((float)y - 15.5f) / 15.5f, d = 1.0f - sqrtf(dx * dx + dy * dy);
                uint8_t *q = g + (y * 32 + x) * 4;
                if (d < 0) d = 0;
                q[0] = q[1] = q[2] = 255; q[3] = (uint8_t)(255.0f * (d > 0.5f ? 1.0f : d * 2.0f) * (d > 0.5f ? 1.0f : d * 2.0f));
            }
        glGenTextures(1, &glow_tex);
        glBindTexture(GL_TEXTURE_2D, glow_tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 32, 32, 0, GL_RGBA, GL_UNSIGNED_BYTE, g);
    }
    glGenTextures(1, &font_tex);
    glBindTexture(GL_TEXTURE_2D, font_tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 128, 32, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
}

static int text_alpha = 255;        /* the alpha of the game font's text (the popups fade) */

/* text at x, y (pixels of a 640x480 screen, y down), s = pixel size of one font dot; align 0 left, 1 center, 2 right */
static void text(float x, float y, float s, int align, uint32_t rgb, const char *str)
{
    int n = (int)strlen(str), i, pass;
    if (gfont_tex) {
        /* the game's font (FONT.TXD font_01): 16 columns by 6 rows from the space on, 16 x 21.33 pixels a cell */
        float h = 9.5f * s, cw = h * 0.75f, adv = 4.9f * s;
        if (align) x -= (float)n * adv * (align == 1 ? 0.5f : 1.0f);
        glBindTexture(GL_TEXTURE_2D, gfont_tex);
        glColor4ub((uint8_t)(rgb >> 16), (uint8_t)(rgb >> 8), (uint8_t)rgb, (uint8_t)text_alpha);
        glBegin(GL_QUADS);
        for (i = 0; i < n; i++) {
            int g = (unsigned char)str[i] == '*' ? 'x' - 32 : (unsigned char)str[i] - 32;
            if (g == 13 || g == 14) g = 27 - g;     /* the game's fonts hold '.' in cell 13 and '-' in cell 14 (its character list 0x2D9680) */
            float u, v, px = x + (float)i * adv - (cw - adv) * 0.5f, py = y - 1.2f * s;
            if (g <= 0 || g >= 96) continue;
            u = (float)(g % 16) / 16.0f; v = (float)(g / 16) / 6.0f;
            glTexCoord2f(u, v); glVertex2f(px, py);
            glTexCoord2f(u + 1 / 16.0f, v); glVertex2f(px + cw, py);
            glTexCoord2f(u + 1 / 16.0f, v + 1 / 6.0f); glVertex2f(px + cw, py + h);
            glTexCoord2f(u, v + 1 / 6.0f); glVertex2f(px, py + h);
        }
        glEnd();
        return;
    }
    if (align) x -= (float)n * 6 * s * (align == 1 ? 0.5f : 1.0f);
    glBindTexture(GL_TEXTURE_2D, font_tex);
    glBegin(GL_QUADS);
    for (pass = 0; pass < 2; pass++) {                 /* a dark copy below and right, then the letters */
        float ox = pass ? 0 : s, oy = pass ? 0 : s;
        if (pass) glColor4ub((uint8_t)(rgb >> 16), (uint8_t)(rgb >> 8), (uint8_t)rgb, 255);
        else glColor4ub(0, 0, 0, 200);
        for (i = 0; i < n; i++) {
            const char *q = strchr(font_chars, str[i] >= 'a' && str[i] <= 'z' ? str[i] - 32 : str[i]);
            int g = q ? (int)(q - font_chars) : (int)strlen(font_chars) - 1;
            float u = (float)(g % 16) * 8 / 128.0f, v = (float)(g / 16) * 8 / 32.0f, du = 5 / 128.0f, dv = 7 / 32.0f;
            float px = x + (float)i * 6 * s + ox, py = y + oy;
            glTexCoord2f(u, v); glVertex2f(px, py);
            glTexCoord2f(u + du, v); glVertex2f(px + 5 * s, py);
            glTexCoord2f(u + du, v + dv); glVertex2f(px + 5 * s, py + 7 * s);
            glTexCoord2f(u, v + dv); glVertex2f(px, py + 7 * s);
        }
    }
    glEnd();
}

static void rect(float x, float y, float w, float h, uint32_t rgba)
{
    glDisable(GL_TEXTURE_2D);
    glColor4ub((uint8_t)(rgba >> 24), (uint8_t)(rgba >> 16), (uint8_t)(rgba >> 8), (uint8_t)rgba);
    glBegin(GL_QUADS);
    glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x + w, y + h); glVertex2f(x, y + h);
    glEnd();
    glEnable(GL_TEXTURE_2D);
}

/* a flat disc on the floor (blob shadows, blast rings) */
static void disc(const float *p, float y, float r, uint32_t rgba)
{
    int i;
    glColor4ub((uint8_t)(rgba >> 24), (uint8_t)(rgba >> 16), (uint8_t)(rgba >> 8), (uint8_t)rgba);
    glBegin(GL_TRIANGLE_FAN);
    glTexCoord2f(0.5f, 0.5f);
    glVertex3f(p[0], y, p[2]);
    for (i = 0; i <= 12; i++) {
        float cs = cosf((float)i * (PI / 6)), sn = sinf((float)i * (PI / 6));
        glTexCoord2f(0.5f + cs * 0.36f, 0.5f + sn * 0.36f);
        glVertex3f(p[0] + r * cs, y, p[2] + r * sn);
    }
    glEnd();
}

/* a strip of light from a to b, w wide, lying flat (the camera looks down on it) */
static void beam(const float *a, const float *b, float w, uint32_t rgba)
{
    float d[3] = { b[0] - a[0], 0, b[2] - a[2] }, sx, sz;
    norm(d);
    sx = -d[2] * w * 0.5f; sz = d[0] * w * 0.5f;
    glColor4ub((uint8_t)(rgba >> 24), (uint8_t)(rgba >> 16), (uint8_t)(rgba >> 8), (uint8_t)rgba);
    glBegin(GL_QUADS);
    glTexCoord2f(0, 0.5f); glVertex3f(a[0] - sx, a[1], a[2] - sz); glTexCoord2f(1, 0.5f); glVertex3f(a[0] + sx, a[1], a[2] + sz);
    glTexCoord2f(1, 0.5f); glVertex3f(b[0] + sx, b[1], b[2] + sz); glTexCoord2f(0, 0.5f); glVertex3f(b[0] - sx, b[1], b[2] - sz);
    glEnd();
}

/* a square of light facing the camera */
static void spark(const float *p, float r, uint32_t rgba)
{
    glColor4ub((uint8_t)(rgba >> 24), (uint8_t)(rgba >> 16), (uint8_t)(rgba >> 8), (uint8_t)rgba);
    glBegin(GL_QUADS);
    glTexCoord2f(0, 0); glVertex3f(p[0] - (rgt[0] + up[0]) * r, p[1] - (rgt[1] + up[1]) * r, p[2] - (rgt[2] + up[2]) * r);
    glTexCoord2f(1, 0); glVertex3f(p[0] + (rgt[0] - up[0]) * r, p[1] + (rgt[1] - up[1]) * r, p[2] + (rgt[2] - up[2]) * r);
    glTexCoord2f(1, 1); glVertex3f(p[0] + (rgt[0] + up[0]) * r, p[1] + (rgt[1] + up[1]) * r, p[2] + (rgt[2] + up[2]) * r);
    glTexCoord2f(0, 1); glVertex3f(p[0] - (rgt[0] - up[0]) * r, p[1] - (rgt[1] - up[1]) * r, p[2] - (rgt[2] - up[2]) * r);
    glEnd();
}

/* ================================================================ game state */
enum { PF_HIDDEN = 1, PF_DEAD = 2, PF_FALL = 4, PF_EXITED = 8, PF_OUT = 16 };

typedef struct {
    int active, flags, lives, weapon, prev_weapon, legs, strafe, firing, cross, option_stock;
    int opt_uses, deaths, no_damage, no_death;      /* this stage, for the clear rank */
    float pos[3], good[3], yaw, move_ang, fire_ang, fire_mag, speed, vy;
    float hp, inv, lock_input, w6_time, shield, anim_t, body_t, fire_delay, pend_dmg;
    int pend, hurt_flash;
    float muzzle[3];
    int score, kills, combo, best_combo, prisoners, chain;
    float combo_t;
    int legs_shown, weapon_shown;
    const Anim *la, *lb, *ba, *bb;          /* the animations shown last, and the ones before a change, for the blend */
    float lta, ltb, bta, btb, blend;
    float opt_pos[2][3], opt_yaw[2], opt_delay[2];
} Player;

typedef struct { int type, state; float pos[3], yaw, t; float tri[32 * 9]; int ntri; } Door;
typedef struct { int type, flags; float pos[3], yaw, t; } Item;
typedef struct { int id, mode; float mx[3], mn[3], extra[4]; } Trig;
typedef struct { int n; float *p; } Path;
typedef struct { int id; float pos[3]; } Place;        /* an enemy placement record of the stage (the nests) */
#define MAXPLACE 96
static Place place[MAXPLACE];
static int nplace;

/* a shot of a player's weapon: the fields each weapon uses are in docs/logic_weapons.md */
typedef struct {
    int kind, state, owner, target, age;       /* state 0 = free */
    float head[3], tail[3], dir[3], vel[3], aim[3], speed, life, radius, timer;
} Shot;

typedef struct { int kind; float pos[3], vel[3], life, life0, size; uint32_t rgb; } Fx;     /* a short-lived light */
typedef struct { float pos[3], t; int value; const char *word; uint32_t rgb; const float *src; } Popup;

enum { EN_FREE = 0, EN_ALIVE, EN_DYING };
typedef struct {
    int state, type, mode, path, flags, onscreen, active, target, bit_done, anim;
    float pos[3], yaw, radius, hp, speed, score, resist, lock[2], anim_t, flash, path_t, gen, shot_t, alpha;
    float scale[3], wob[3], aim[3], vel[3];
} Enemy;

#define MAXDOOR 8
#define MAXITEM 64
#define MAXTRIG 16
#define MAXPATH 80
#define MAXSHOT 128
#define MAXFX 192
#define MAXPOP 16
#define MAXENEMY 176

static Player pl[2];
/* After the stage start fly-by (docs/logic_demos.md 3.5, and seen in the original): frames since its end, 0 = not
 * running. Measured in the original at exact frames (stage 2; frames from the start of the intro flag): the last
 * shot ends at 532 and the game's view returns with the player still kneeling; the flag ends at 592 (intro_hud_t
 * = 60 frames after the fly-by) and the player stands up; the HUD comes in between 600 and 660 (the port: at
 * once, INTRO_HUD frames after the flag); the text shows from 650 (INTRO_TEXT) to 770, where the clock starts. */
static float intro_t, intro_hud_t;
#define INTRO_HUD 38.0f
#define INTRO_TEXT 58.0f
static Door door[MAXDOOR];
static Item item[MAXITEM];
static Trig trig[MAXTRIG];
static Path path[MAXPATH];
static Shot shot[MAXSHOT];
static Fx fx[MAXFX];
static Popup popup[MAXPOP];
static Enemy enemy[MAXENEMY];
static int ndoor, nitem, ntrig, npath, stage, difficulty = 1, god, no_enemy;
static int room, have_boss_room, ndoor_s, nitem_s, ntrig_s;        /* room 1 = the stage's boss room */
static int boss_only;                           /* the last stage: nothing but its boss room */

static int data_exists(const char *fmt, int n)
{
    char name[64];
    FILE *f;
    snprintf(name, sizeof name, fmt, n);
    if (!(f = data_open(name, 0))) return 0;
    fclose(f);
    return 1;
}
static float start_pos[2] = { 0, 225 }, boss_start[2] = { -150, 1000 };
static Model *m_player[2], *m_weapon[7], *m_door[2], *m_item[9], *m_pris[6], *m_trap, *m_option;

/* the stage's rules */
enum { GS_PLAY = 0, GS_CLEAR, GS_TIMEOVER, GS_GAMEOVER, GS_TOBOSS, GS_TITLE, GS_ENDING };

static void rank_note(int score);
static void hiscore_note(int score) { rank_note(score); }
static int menu_stage, menu_nstage = 1;
static float fade;                              /* 0 = clear picture, 1 = black */
static float white_a, white_step;               /* a white flash over the picture, fading by white_step a frame */
static void flash_white(float a, float frames) { white_a = a; white_step = a / frames; }
static void trail(float alpha, float frames);   /* (with the demos' dissolve, further down) */
static int gstate, quota_met, quota, frame_no, exits_open;
static float time_left, gstate_t, enemy_scale = 1.0f, bomb_t, bomb_pos[3];
static int bomb_owner = -1;
static float cam_dist = 1750, cam_pitch = 300, cam_target[3], cam_timer, shake;

/* the pad's motors: strength 0..255 for so many frames (the main loop passes it to the library) */
static float rumble_t;
static int rumble_s;
static void rumble(int s, float frames)
{
    if (s > 255) s = 255;
    if (!opt_vib) return;
    if (rumble_t <= 0 || s >= rumble_s) { rumble_s = s; rumble_t = frames; }
}

static const float time_limit[4] = { 240, 180, 150, 180 }, max_hp[4] = { 100, 85, 70, 1 }, dmg_mult[4] = { 1.2f, 1.0f, 0.8f, 1.0f };
static const int quota_tab[4] = { 10, 10, 12, 16 };
static const int bonus_tab[16] = { 10000, 5000, 5000, 3000, 3000, 3000, 3000, 1000, 1000, 500, 500, 500, 500, 100, 100, 100 };
/* weapons: maximum shots, speed, damage, frames between shots, life (docs/logic_stage_player.md) */
static const struct { int max; float speed, dmg, delay, life; int snd; } wtab[8] = {
    { 16, 48, 0.6f, 6, 20, 0x1F }, { 2, 64, 4.0f, 12, 60, 0x23 }, { 3, 1, 1.0f, 20, 90, 0x27 }, { 4, 24, 1.7f, 10, 90, 0x2A },
    { 32, 0, 1.0f, 5, 32, 0x24 }, { 5, 16, 0.75f, 16, 180, 0x2B }, { 8, 64, 2.0f, 0, 16, 0x1F },
    { 1, 48, 2.0f, 30, 30, 0x2D },          /* 7: an option's shot: weapon 0's, one alive at a time, 2.0 damage */
};

static const char *const wname[7] = { "SHOT", "LASER", "GRENADE", "FIRE", "FLAME", "MISSILE", "FAN" };

int stage_no(void) { return stage; }

static void fwd_of(float ang, float *d) { d[0] = -sinf(RAD(ang)); d[1] = 0; d[2] = -cosf(RAD(ang)); }

static void add_fx(int kind, const float *p, const float *v, float life, float size, uint32_t rgb)
{
    int i;
    for (i = 0; i < MAXFX; i++)
        if (fx[i].life <= 0) {
            fx[i].kind = kind; memcpy(fx[i].pos, p, 12);
            if (v) memcpy(fx[i].vel, v, 12); else memset(fx[i].vel, 0, 12);
            fx[i].life = fx[i].life0 = life; fx[i].size = size; fx[i].rgb = rgb;
            return;
        }
}

static void burst(const float *p, int n, float speed, float size, uint32_t rgb)
{
    int i;
    if (n >= 12) add_fx(2, p, NULL, 32, size * 5.0f, 0xFFFFFF);          /* the game's explosion picture, 16 frames */
    for (i = 0; i < n; i++) {
        float a = frand() * 2 * PI, v[3] = { cosf(a) * speed * (0.4f + frand()), speed * frand(), sinf(a) * speed * (0.4f + frand()) };
        add_fx(0, p, v, 14 + frand() * 12, size, rgb);
    }
}

static int add_popup(const float *p, int value)
{
    int i, best = 0;
    for (i = 0; i < MAXPOP; i++) { if (popup[i].t <= 0) { best = i; break; } if (popup[i].t < popup[best].t) best = i; }
    memcpy(popup[best].pos, p, 12); popup[best].t = 50; popup[best].value = value; popup[best].word = NULL; popup[best].src = NULL;
    return best;
}

/* The game's popup kinds 1 to 5 (hdAsUiPopup 0x1B7070, table 0x2E4BA0): a word in its own color: 1UP (255, 192,
 * 128), LIFE UP (255, 100, 255), TIME+30 (64, 255, 64), NO DAMAGE (255, 64, 64), SHOT! (100, 255, 255). The game's
 * popup widget (class 0x28, per frame 0x1AD660) keeps a pointer to a place and draws its text centered on that
 * place raised by an offset in world units: 150 at first, then +45, +27, +16.2 ... (a step of 45 times 0.6 a
 * frame) to 257 when its fade-in ends; alpha up by 42.5 a frame for 6 frames, full to frame 44 (seen in the original; the code read as 37), down by 42.5: 50
 * frames in all. The points hang on the item's place, the word on the PLAYER (p is his position, read every
 * frame): the word stands over the player, the points over the prisoner (original: pictures o6pop_*). */
static void add_popup_word(const float *p, int kind)
{
    static const char *const word[6] = { "", "1UP", "LIFE UP", "TIME+30", "NO DAMAGE", "SHOT!" };
    static const uint32_t rgb[6] = { 0xFFFFFF, 0xFFC080, 0xFF64FF, 0x40FF40, 0xFF4040, 0x64FFFF };
    int i = add_popup(p, 0);
    popup[i].word = word[kind]; popup[i].rgb = rgb[kind]; popup[i].src = p;
}

static int sa_gain[2];          /* the score earned in this stage (the game's player +0x484): as_menu.h's stage records */

static void add_score(Player *p, int points)
{
    p->score += points;
    sa_gain[p == &pl[1]] += points;
    if (p->score > 99999999) p->score = 99999999;
}

/* the hit combo and its score (0x18D730) */
static void combo_add(Player *p)
{
    int c = ++p->combo, points = 0;
    if (c > p->best_combo) p->best_combo = c;
    if (c < 100) {
        if (c % 5 == 0) {
            int q = c / 5, tens = q / 10, k, m = 100;
            for (k = 0; k < tens; k++) m *= 10;
            points = m * (tens + q % 10);
        }
    } else {
        if (c % 10 == 0) points += 20000;
        if (c % 100 == 0) points += 100000;
        if (c % 1000 == 0) points += 1000000;
    }
    if (points) add_score(p, points);
}

static Player *nearest_player(const float *pos, int for_enemy)
{
    Player *best = NULL;
    float bd = 1e30f;
    int i;
    for (i = 0; i < 2; i++) {
        Player *p = &pl[i];
        float dx = p->pos[0] - pos[0], dz = p->pos[2] - pos[2], d = dx * dx + dz * dz;
        if (!p->active || (p->flags & (PF_EXITED | PF_OUT))) continue;
        if (for_enemy && (p->hp <= 0 || (p->flags & (PF_DEAD | PF_FALL)))) continue;
        if (d < bd) { bd = d; best = p; }
    }
    return best;
}

#include "as_vfx.h"

/* ---------------------------------------------------------------- enemies: taking hits */
static void enemy_killed(Enemy *e, Player *p);
static int enemy_is_ball(const Enemy *e);
static int enemy_is_part(const Enemy *e);

/* a player's shot touches enemy e: the game adds a hit record; the enemy applies it unless that player's
 * lockout still runs (0x18DEC0) */
static void enemy_hit(Enemy *e, int owner, float dmg, float lockout)
{
    Player *p = &pl[owner];
    if (enemy_is_ball(e)) {                                 /* a ball or an eye: any shot ends it, no combo */
        if ((e->hp -= dmg) <= 0) { add_score(p, 200); burst(e->pos, 8, 8, 12, 0xFF0000); e->state = EN_FREE; }
        return;
    }
    if (e->lock[owner] > 0) return;
    e->lock[owner] = lockout;
    e->hp -= dmg - dmg / 100.0f * e->resist;
    combo_add(p);
    p->combo_t += 5; if (p->combo_t > 180) p->combo_t = 180;
    e->flash = 10;
    se_play(0x49);
    if (fx_tex && e->onscreen) { float at[3] = { e->pos[0], e->pos[1] > 60 ? e->pos[1] : 100, e->pos[2] }; vfx_enemy_hit(at, e->radius > 200 ? 1.5f : 1.0f); }
    if (e->hp <= 0) {
        p->kills++;
        p->combo_t += 30; if (p->combo_t > 180) p->combo_t = 180;
        add_score(p, (int)e->score);
        enemy_killed(e, p);
    }
}

/* shot against enemies: a segment against each enemy's sphere. mode 0 = only the nearest, 1 = all (0x190CF0) */
static int enemies_hit_line(int mode, const float *a, const float *b, int owner, float dmg, float lockout)
{
    int i, n = 0, best = -1;
    float bd = 1e30f;
    for (i = 0; i < MAXENEMY; i++) {
        Enemy *e = &enemy[i];
        float d;
        if (e->state != EN_ALIVE || e->hp <= 0 || (e->flags & 4) || !e->onscreen || !e->active) continue;
        if (seg_point_dist(a, b, e->pos) > e->radius) continue;
        if (mode) { enemy_hit(e, owner, dmg, lockout); n++; continue; }
        d = (e->pos[0] - b[0]) * (e->pos[0] - b[0]) + (e->pos[2] - b[2]) * (e->pos[2] - b[2]);
        if (d < bd) { bd = d; best = i; }
    }
    if (best >= 0) { enemy_hit(&enemy[best], owner, dmg, lockout); n = 1; }
    return n;
}

/* area hit: every enemy whose center is within radius + its own radius (0x190F20) */
static int enemies_hit_sphere(float radius, const float *p, int owner, float dmg, float lockout, int add_radius)
{
    int i, n = 0;
    for (i = 0; i < MAXENEMY; i++) {
        Enemy *e = &enemy[i];
        float d[3] = { e->pos[0] - p[0], e->pos[1] - p[1], e->pos[2] - p[2] };
        if (e->state != EN_ALIVE || e->hp <= 0 || (e->flags & 4) || !e->onscreen || !e->active) continue;
        if (sqrtf(dot3(d, d)) >= radius + (add_radius ? e->radius : 0)) continue;
        enemy_hit(e, owner, dmg, lockout);
        n++;
    }
    return n;
}

/* an enemy's attack reaches player p: only the first hit of a frame counts (0x1968F0) */
static void player_hit(Player *p, float dmg)
{
    if (!p->pend) { p->pend = 1; p->pend_dmg = dmg; }
}

#include "as_enemy.h"
#include "as_boss.h"

/* ---------------------------------------------------------------- stage tables */
static void load_stage_table(const char *name)
{
    FILE *f = data_open(name, 1);
    char line[2048], key[16];
    while (fgets(line, sizeof line, f)) {
        float v[12];
        int a, b, n = 0;
        if (sscanf(line, "%15s%n", key, &n) != 1) continue;
        if (!strcmp(key, "start")) sscanf(line + n, "%f %f", &start_pos[0], &start_pos[1]);
        else if (!strcmp(key, "bossstart")) sscanf(line + n, "%f %f", &boss_start[0], &boss_start[1]);
        else if (!strcmp(key, "item") && nitem < MAXITEM) {
            if (sscanf(line + n, "%d %f %f %f %f %f %f", &a, &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]) == 7) {
                Item *it = &item[nitem++];
                it->type = a; it->flags = 0; memcpy(it->pos, v, 12); it->yaw = v[4]; it->t = frand() * 2;
                if (difficulty == 3 && a == 5) it->type = 8;
            }
        } else if (!strcmp(key, "door") && ndoor < MAXDOOR) {
            if (sscanf(line + n, "%d %f %f %f %f %f %f", &a, &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]) == 7) {
                Door *d = &door[ndoor++];
                d->type = a; d->state = 0; memcpy(d->pos, v, 12); d->yaw = v[4]; d->t = 0; d->ntri = 0;
            }
        } else if (!strcmp(key, "trig") && ntrig < MAXTRIG) {
            if (sscanf(line + n, "%d %d %f %f %f %f %f %f %f %f %f %f", &a, &b, &v[0], &v[1], &v[2], &v[3], &v[4], &v[5],
                    &v[6], &v[7], &v[8], &v[9]) == 12) {
                Trig *t = &trig[ntrig++];
                t->id = a; t->mode = b; memcpy(t->mx, v, 12); memcpy(t->mn, v + 3, 12); memcpy(t->extra, v + 6, 16);
            }
        } else if (!strcmp(key, "enemy") && nplace < MAXPLACE) {
            if (sscanf(line + n, "%d %f %f %f", &a, &v[0], &v[1], &v[2]) == 4) { place[nplace].id = a; memcpy(place[nplace].pos, v, 12); nplace++; }
        } else if (!strcmp(key, "path") && npath < MAXPATH) {
            char *s = line + n;
            int cnt = (int)strtol(s, &s, 10), i;
            Path *p = &path[npath++];
            p->n = cnt; p->p = malloc((size_t)cnt * 2 * sizeof(float));
            for (i = 0; i < cnt * 2; i++) p->p[i] = strtof(s, &s);
        }
    }
    fclose(f);
    ndoor_s = ndoor; nitem_s = nitem; ntrig_s = ntrig;
    printf("as_view: stage table: %d items, %d doors, %d triggers, %d paths\n", nitem, ndoor, ntrig, npath);
}

/* a trigger box against the players, by the box's mode (0x15D9B0) */
static int trig_test(int id)
{
    int t, i;
    for (t = 0; t < ntrig; t++) {
        const Trig *g = &trig[t];
        int in[2] = { 0, 0 }, nact = 0, nin = 0;
        if (g->id != id) continue;
        for (i = 0; i < 2; i++) {
            const Player *p = &pl[i];
            float y = p->pos[1] + PRADIUS;
            if (!p->active || (p->flags & (PF_EXITED | PF_OUT))) continue;
            nact++;
            in[i] = p->pos[0] <= g->mx[0] && p->pos[0] >= g->mn[0] && y <= g->mx[1] && y >= g->mn[1]
                && p->pos[2] <= g->mx[2] && p->pos[2] >= g->mn[2];
            nin += in[i];
        }
        if ((g->mode == 1 && nin > 0) || (g->mode == 2 && nin == 1) || (g->mode == 3 && nact > 0 && nin == nact)
            || (g->mode == 6 && in[0]) || (g->mode == 7 && in[1])) return t + 1;
    }
    return 0;
}

/* ---------------------------------------------------------------- input */
typedef struct { float mx, mz, fx, fz; int a, b, r, start, select, l; } Pad;      /* l: the left shoulder (the ranking screen's L1) */
static Pad pad[2], pad_prev[2];
static const char *script, *script2;
static int script_left;
static float script_v[5], dmg_scale = 1.0f;

static int auto_on, pad_log, tele_on;
static int pad2_seen;                          /* something has come in on the second joystick word (pad2_present, below) */
static void autopilot(void);

static void read_pads(int mh)
{
    int i;
    memcpy(pad_prev, pad, sizeof pad);
    memset(pad, 0, sizeof pad);
#ifdef MISTER_PINEDRA
    if (mh) {
        mh_input in;
        MH_ReadInput(&in);
        for (i = 0; i < 2; i++) {
            Pad *p = &pad[i];
            uint32_t j = in.joystick[i];
            p->mx = in.analog_lx[i] / 127.0f; p->mz = in.analog_ly[i] / 127.0f;
            p->fx = in.analog_rx[i] / 127.0f; p->fz = in.analog_ry[i] / 127.0f;
            /* the game's dead zone, 55 of 128 */
            if (fabsf(p->mx) < 0.43f && fabsf(p->mz) < 0.43f) p->mx = p->mz = 0;
            if (fabsf(p->fx) < 0.43f && fabsf(p->fz) < 0.43f) p->fx = p->fz = 0;
            if (j & (MH_JOY_LEFT | MH_JOY_RIGHT | MH_JOY_UP | MH_JOY_DOWN)) {          /* the d-pad always runs */
                p->mx = (float)(((j & MH_JOY_RIGHT) != 0) - ((j & MH_JOY_LEFT) != 0)) * 3.0f;
                p->mz = (float)(((j & MH_JOY_DOWN) != 0) - ((j & MH_JOY_UP) != 0)) * 3.0f;
            }
            p->r = (j & MH_JOY_BUTTON(0)) != 0; p->b = (j & MH_JOY_BUTTON(1)) != 0; p->a = (j & MH_JOY_BUTTON(2)) != 0;
            p->select = (j & MH_JOY_BUTTON(6)) != 0; p->start = (j & MH_JOY_BUTTON(7)) != 0;
            p->l = (j & MH_JOY_BUTTON(3)) != 0;
            if (i == 1 && (j || p->mx != 0 || p->mz != 0 || p->fx != 0 || p->fz != 0)) pad2_seen = 1;      /* (pad2_present) */
        }
        /* AS_PADLOG=2: both pads as the library hands them over, twice a second: each joystick word now and every bit
           seen since the last line (a short tap shows), the sticks now and their farthest since the last line. Word 1
           is MiSTer's player 1 (the core's input events 3 and 4), word 2 its player 2 (events 5 and 6; with
           MISTER_HYBRID_PND_ANYPAD=1 also the buttons and sticks of players 3 to 6). MiSTer's main program gives a pad
           its player number at its first button press. MISTER_HYBRID_PND_LOG=1 adds the library's line for every
           event with its type. */
        if (pad_log >= 2) {
            static uint32_t seen[2];
            static int far[2][4], calls, first = 1;
            int k;
            if (first) {
                char version[32] = "";
                int level = MH_PndCoreVersion(version, sizeof version);
                first = 0;
                printf("as_view: padlog2: Pinedra core %s, identity level %d (players 2 to 6 reach a program from level 20, core 1.6.0); "
                    "ANYPAD %s; word bits: 1 right 2 left 4 down 8 up, 10 R 20 B 40 A 80 L 100 Y 200 X 400 Select 800 Start\n",
                    version[0] ? version : "?", level, getenv("MISTER_HYBRID_PND_ANYPAD") ? getenv("MISTER_HYBRID_PND_ANYPAD") : "not set");
            }
            for (i = 0; i < 2; i++) {
                int v[4] = { in.analog_lx[i], in.analog_ly[i], in.analog_rx[i], in.analog_ry[i] };
                seen[i] |= in.joystick[i];
                for (k = 0; k < 4; k++) if (abs(v[k]) > abs(far[i][k])) far[i][k] = v[k];
            }
            if (++calls % 30 == 0) {
                printf("as_view: padlog2: frame %d", frame_no);
                for (i = 0; i < 2; i++)
                    printf(" | word %d now %08x seen %08x, sticks L %d %d R %d %d, farthest L %d %d R %d %d", i + 1, (unsigned)in.joystick[i], (unsigned)seen[i],
                        in.analog_lx[i], in.analog_ly[i], in.analog_rx[i], in.analog_ry[i], far[i][0], far[i][1], far[i][2], far[i][3]);
                printf(" | pad2_seen %d, player 1 %s at %.0f %.0f, player 2 %s at %.0f %.0f\n", pad2_seen, pl[0].active ? "in" : "out", pl[0].pos[0], pl[0].pos[2],
                    pl[1].active ? "in" : "out", pl[1].pos[0], pl[1].pos[2]);
                fflush(stdout);
                memset(seen, 0, sizeof seen); memset(far, 0, sizeof far);
            }
        }
    }
#else
    {
        const Uint8 *k = SDL_GetKeyboardState(NULL);
        (void)mh;
        pad[0].mx = (float)(k[SDL_SCANCODE_RIGHT] - k[SDL_SCANCODE_LEFT]) * 3.0f;
        pad[0].mz = (float)(k[SDL_SCANCODE_DOWN] - k[SDL_SCANCODE_UP]) * 3.0f;
        pad[0].fx = (float)(k[SDL_SCANCODE_D] - k[SDL_SCANCODE_A]);
        pad[0].fz = (float)(k[SDL_SCANCODE_S] - k[SDL_SCANCODE_W]);
        pad[0].a = k[SDL_SCANCODE_SPACE]; pad[0].b = k[SDL_SCANCODE_LSHIFT]; pad[0].r = k[SDL_SCANCODE_E];
        pad[0].start = k[SDL_SCANCODE_RETURN]; pad[0].l = k[SDL_SCANCODE_Q];
    }
#endif
    if (script) {                   /* "frames:mx,mz,fx,fz;..." drives player 1's sticks */
        while (script_left <= 0 && *script) {
            char *end;
            int k;
            script_left = (int)strtol(script, &end, 10);
            for (k = 0; k < 5; k++) script_v[k] = (*end == ':' || *end == ',') ? strtof(end + 1, &end) : 0;
            script = *end == ';' ? end + 1 : end;
        }
        if (script_left > 0) {
            script_left--;
            pad[0].mx = script_v[0]; pad[0].mz = script_v[1]; pad[0].fx = script_v[2]; pad[0].fz = script_v[3];
            if (room == 1 && getenv("AS_AIM")) {   /* test aid: the fire stick points at the boss (as as-compare/bosskill2.py does in the original) */
                float bp[3], d;
                if (boss_camera(bp)) {
                    bp[0] -= pl[0].pos[0]; bp[2] -= pl[0].pos[2];
                    d = sqrtf(bp[0] * bp[0] + bp[2] * bp[2]);
                    if (d > 1) { pad[0].fx = bp[0] / d; pad[0].fz = bp[2] / d; }
                }
            }
            {
                int bt = (int)script_v[4];              /* buttons: 1 A, 2 B, 4 R, 8 Start, 16 L */
                pad[0].a = bt & 1; pad[0].b = (bt >> 1) & 1; pad[0].r = (bt >> 2) & 1; pad[0].start = (bt >> 3) & 1; pad[0].l = (bt >> 4) & 1;
            }
        } else script = NULL;
    }
    if (script2) {                  /* AS_SCRIPT2: the same for player 2's pad (two-player tests) */
        static int left2;
        static float v2[5];
        while (left2 <= 0 && *script2) {
            char *end;
            int k;
            left2 = (int)strtol(script2, &end, 10);
            for (k = 0; k < 5; k++) v2[k] = (*end == ':' || *end == ',') ? strtof(end + 1, &end) : 0;
            script2 = *end == ';' ? end + 1 : end;
        }
        if (left2 > 0) {
            int bt = (int)v2[4];
            left2--;
            pad[1].mx = v2[0]; pad[1].mz = v2[1]; pad[1].fx = v2[2]; pad[1].fz = v2[3];
            pad[1].a = bt & 1; pad[1].b = (bt >> 1) & 1; pad[1].r = (bt >> 2) & 1; pad[1].start = (bt >> 3) & 1;
        } else script2 = NULL;
    }
    if (auto_on) { double t_in = seconds(); autopilot(); t_in = seconds() - t_in; spike_t_auto += t_in; t_auto += t_in; }     /* AS_AUTOPILOT: the test player (as_auto.h) */
    (void)i;
}

/* Is there a second pad? The original shows 2PLAYERS gray and steps over it while its second port is empty (seen:
 * pictures open3_*, as-compare). The MiSTer's cores get two joystick words whatever is connected, and the library
 * has no call for it, so the gamepads are counted where the library finds its own (mister_triggers.c): every
 * /dev/input/event* with sticks or a hat and a joystick or gamepad button. Two or more, or anything ever seen on
 * the second joystick word, and 2PLAYERS can be chosen. Looked at once a second, and only by the main menu.
 * The PC build has the keyboard as its one pad. Tests: AS_2P and AS_SCRIPT2 count as a second pad, AS_PAD2=0 / 1
 * says it outright. */
static int pad2_seen;
#ifdef MISTER_PINEDRA
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/input.h>
static int padlog_now;                         /* AS_PADLOG=1: count_gamepads prints what it counts (once, at the program's start) */
static int count_gamepads(void)
{
    DIR *d = opendir("/dev/input");
    struct dirent *de;
    int n = 0;
    if (!d) { if (padlog_now) fprintf(stderr, "as_view: padlog: /dev/input cannot be read, count_gamepads() = -1\n"); return -1; }
    while ((de = readdir(d))) {
        char path[300];
        unsigned long ev[1] = { 0 }, keys[(KEY_MAX + 1 + 8 * sizeof(unsigned long) - 1) / (8 * sizeof(unsigned long))];
        int fd, k, pad_key = 0;
        if (strncmp(de->d_name, "event", 5)) continue;
        snprintf(path, sizeof path, "/dev/input/%s", de->d_name);
        if ((fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC)) < 0) continue;
        memset(keys, 0, sizeof keys);
        if (ioctl(fd, EVIOCGBIT(0, sizeof ev), ev) >= 0 && (ev[0] >> EV_ABS & 1) && (ev[0] >> EV_KEY & 1) && ioctl(fd, EVIOCGBIT(EV_KEY, sizeof keys), keys) >= 0)
            for (k = BTN_JOYSTICK; k < BTN_DIGI && !pad_key; k++) pad_key = (int)(keys[k / (8 * sizeof(unsigned long))] >> (k % (8 * sizeof(unsigned long))) & 1);
        if (padlog_now) {
            char name[128] = "?";
            if (fd >= 0) ioctl(fd, EVIOCGNAME(sizeof name - 1), name);
            fprintf(stderr, "as_view: padlog: %s \"%s\" %s\n", path, name, pad_key ? "COUNTED as a gamepad" : "not counted");
        }
        close(fd);
        n += pad_key;
    }
    closedir(d);
    if (padlog_now) fprintf(stderr, "as_view: padlog: count_gamepads() = %d (2PLAYERS is offered with 2 or more, or once pad 2 sends anything)\n", n);
    return n;
}
#endif

static int pad2_present(void)
{
    static int forced = -2, last = -1, last_frame = -100000;
    if (forced == -2) {
        const char *e = getenv("AS_PAD2");
        forced = e ? atoi(e) != 0 : (getenv("AS_2P") || getenv("AS_SCRIPT2")) ? 1 : -1;
    }
    if (forced >= 0) return forced;
    if (pad2_seen) return 1;
#ifdef MISTER_PINEDRA
    if (last < 0 || frame_no - last_frame >= 60 || frame_no < last_frame) {
        int n = count_gamepads();
        last = n < 0 ? 1 : n >= 2;                  /* the folder cannot be read: do not lock the choice away */
        last_frame = frame_no;
    }
    return last;
#else
    (void)last; (void)last_frame;
    return 0;
#endif
}

/* ---------------------------------------------------------------- players */
static void set_weapon(Player *p, int w)
{
    if (w == 6) { if (p->weapon != 6) p->prev_weapon = p->weapon; }
    p->weapon = w;
    p->fire_delay = 0;
}

static void player_spawn(Player *p, const float *pos)
{
    memset(p, 0, sizeof *p);
    p->active = 1; p->lives = 3; p->no_damage = p->no_death = 1;
    p->pos[0] = pos[0]; p->pos[2] = pos[2];
    memcpy(p->good, p->pos, 12);
    p->hp = max_hp[difficulty];
    p->inv = 120;
    p->muzzle[0] = pos[0]; p->muzzle[1] = 150; p->muzzle[2] = pos[2];
}

static int count_shots(int owner, int kind)
{
    int i, n = 0;
    for (i = 0; i < MAXSHOT; i++) n += shot[i].state && shot[i].owner == owner && shot[i].kind == kind;
    return n;
}

static Shot *new_shot(int owner, int kind)
{
    int i;
    for (i = 0; i < MAXSHOT; i++)
        if (!shot[i].state) {
            memset(&shot[i], 0, sizeof shot[i]);
            shot[i].state = 1; shot[i].owner = owner; shot[i].kind = kind; shot[i].target = -1;
            return &shot[i];
        }
    return NULL;
}

/* the trigger is held: start a shot of the player's weapon when its delay has run out and a record is free */
static void player_fire(Player *p, int owner)
{
    int w = p->weapon, i;
    float d[3];
    Shot *s;
    if (p->fire_delay > 0) return;
    fwd_of(p->fire_ang, d);
    if (w == 6) {                                   /* all eight at once, and only when all are free */
        if (count_shots(owner, 6)) return;
        for (i = 0; i < 8; i++) {
            if (!(s = new_shot(owner, 6))) break;
            fwd_of(p->fire_ang - 45.0f + (float)i * 90.0f / 7.0f, s->dir);
            s->head[0] = p->muzzle[0] + s->dir[0] * 64; s->head[1] = p->muzzle[1]; s->head[2] = p->muzzle[2] + s->dir[2] * 64;
            memcpy(s->tail, p->muzzle, 12);
            s->speed = wtab[6].speed; s->life = wtab[6].life; s->radius = 64;
        }
        p->fire_delay = wtab[6].life;
        se_play(0x1F);
        if (fx_tex) vfx_muzzle(p->muzzle, d, 3, 128, 32);
        return;
    }
    if (count_shots(owner, w) >= wtab[w].max || !(s = new_shot(owner, w))) return;
    p->fire_delay = wtab[w].delay;
    memcpy(s->dir, d, 12);
    memcpy(s->head, p->muzzle, 12);
    memcpy(s->tail, p->muzzle, 12);
    s->speed = wtab[w].speed; s->life = wtab[w].life;
    switch (w) {
    case 0: {
        float a = (frand() - 0.5f) * 0.1f, cs = cosf(a), sn = sinf(a);
        s->dir[0] = d[0] * cs + d[2] * sn; s->dir[2] = d[2] * cs - d[0] * sn;
        s->head[0] += s->dir[0] * 128; s->head[2] += s->dir[2] * 128;
        s->radius = 128;
        se_play(0x1F);                              /* every shot the same sound (the original's log); 0x20..0x22 are its hits on a wall */
        if (fx_tex) vfx_muzzle(p->muzzle, d, 5, 255, 85);
        break;
    }
    case 1:
        s->head[1] = s->tail[1] = 100;
        se_play(0x23);
        if (fx_tex) vfx_laser_muzzle(p->muzzle);
        break;
    case 2: {
        float v[3] = { d[0], 0.75f, d[2] }, k = (p->fire_mag > 0 ? p->fire_mag : 1.0f) * 16.0f;
        norm(v);
        s->vel[0] = v[0] * k; s->vel[1] = v[1] * k; s->vel[2] = v[2] * k;
        s->timer = wtab[2].life;
        se_play(0x27);
        if (fx_tex) vfx_grenade_thrown(p->muzzle);
        break;
    }
    case 3:
        s->radius = 64;
        se_play(0x2A);
        break;
    case 4:
        p->fire_delay = 1;                          /* one puff per frame while the trigger is held */
        s->radius = 64;
        s->head[0] += d[0] * 56; s->head[2] += d[2] * 56;
        break;
    case 5:
        s->dir[0] = 0; s->dir[1] = 1; s->dir[2] = 0;
        s->speed *= 0.9f + frand() * 0.1f;
        if (fx_tex && count_shots(owner, 5) <= 1) vfx_missile_launch(p->muzzle);
        s->aim[0] = p->muzzle[0] + (frand() * 2 - 1) * 128; s->aim[1] = p->muzzle[1] + 1024 + frand() * 128;
        s->aim[2] = p->muzzle[2] + (frand() * 2 - 1) * 128;
        se_play(0x2B);
        break;
    }
}

static void player_lose_life(Player *p)
{
    p->lives--; p->deaths++; p->no_death = 0;
    p->chain = 0;
    if (p->combo > p->best_combo) p->best_combo = p->combo;
    p->combo = 0; p->combo_t = 0;
}

static void player_update(int n)
{
    Player *p = &pl[n];
    const Pad *in = &pad[n];
    float mag, d[3];
    int moving = 0, firing = 0;

    if (!p->active || (p->flags & (PF_EXITED | PF_OUT))) return;
    if (p->inv > 0) p->inv -= 1;
    if (p->fire_delay > 0) p->fire_delay -= 1;
    if (p->w6_time > 0 && (p->w6_time -= 1) <= 0 && p->weapon == 6) set_weapon(p, p->prev_weapon);
    if (p->shield > 0) p->shield -= 1;
    if (p->combo_t > 0 && (p->combo_t -= 1) <= 0) { p->combo = 0; p->combo_t = 0; }
    if (p->blend > 0) p->blend -= 1;
    p->anim_t += 1.0f / 60.0f;
    p->body_t += 1.0f / 60.0f;

    if (p->flags & PF_FALL) {                       /* falling into a pit: then back at the last good place */
        p->pos[1] -= p->vy; p->vy += 5.0f;
        if (p->anim_t > 0.658f) {                   /* 40 frames, measured in the original's stage 3 (the port had 50) */
            p->flags &= ~PF_FALL;
            if (p->lives > 0) {
                memcpy(p->pos, p->good, 12); p->pos[1] = 0;
                p->hp = max_hp[difficulty]; p->inv = 120; p->lock_input = 60; p->legs = 0; p->anim_t = 0;
            } else p->flags |= PF_OUT | PF_HIDDEN;
        }
        return;
    }
    if (p->flags & PF_DEAD) {                       /* the death animation, then respawn or out of the game */
        if (p->anim_t > 94.0f / 60.0f) {            /* 94 frames from the death to the new life, measured in the original */
            p->flags &= ~PF_DEAD;
            if (p->lives > 0) { p->hp = max_hp[difficulty]; p->inv = 120; p->legs = 0; p->anim_t = 0; }
            else p->flags |= PF_OUT | PF_HIDDEN;
        }
        return;
    }
    if (gstate != GS_PLAY) { p->legs = 0; p->firing = 0; return; }

    /* move: stick magnitude below 0.5 walks at 3 per frame, otherwise runs at 7 */
    mag = sqrtf(in->mx * in->mx + in->mz * in->mz);
    if (p->lock_input > 0) { p->lock_input -= 1; mag = 0; }
    if (bomb_owner >= 0) mag = 0;
    if (mag > 0) {
        p->move_ang = wrap360(atan2f(-in->mx, -in->mz) * 180.0f / PI);
        p->speed = mag < 0.5f ? 3.0f : 7.0f;
        moving = mag < 0.5f ? 1 : 2;
    }
    /* fire: the right stick fires where it points; A fires along the facing, B the same without turning */
    p->cross = 0;
    if (p->lock_input <= 0 && bomb_owner < 0) {
        float fm = sqrtf(in->fx * in->fx + in->fz * in->fz);
        if (fm > 0) { firing = 1; p->fire_ang = wrap360(atan2f(-in->fx, -in->fz) * 180.0f / PI); p->fire_mag = fm > 1 ? 1 : fm; }
        else if (in->a || in->b) { firing = 1; p->fire_ang = p->yaw; p->fire_mag = 1; p->cross = in->b && !in->a; }
    }
    p->firing = firing;

    if (moving) {
        fwd_of(p->move_ang, d);
        p->pos[0] += d[0] * p->speed; p->pos[2] += d[2] * p->speed;
        p->yaw = p->move_ang;
    }
    p->legs = moving == 1 ? 10 : moving == 2 ? 20 : 0;
    p->strafe = 0;
    if (firing && !p->cross) {
        if (moving) p->strafe = (int)(wrap360(wrap360(p->move_ang - p->fire_ang) + 45.0f) / 90.0f) & 3;
        p->yaw = p->fire_ang;
    }

    /* the group's leash: no more than 750 from the players' average place */
    if (pl[0].active && pl[1].active && !((pl[0].flags | pl[1].flags) & (PF_EXITED | PF_OUT))) {
        float ax = (pl[0].pos[0] + pl[1].pos[0]) * 0.5f, az = (pl[0].pos[2] + pl[1].pos[2]) * 0.5f;
        float dx = p->pos[0] - ax, dz = p->pos[2] - az, l = sqrtf(dx * dx + dz * dz);
        if (l > 750.0f) { p->pos[0] = ax + dx / l * 750.0f; p->pos[2] = az + dz / l * 750.0f; }
    }
    {
        float pre[3] = { p->pos[0], p->pos[1], p->pos[2] };
        push_out_of_walls(p->pos, PRADIUS);
        if (pad_log && !over_floor(p->pos) && !(p->flags & PF_FALL))   /* AS_PADLOG: how a fall came about */
            printf("as_view: fall: frame %d at %.1f %.1f; before the walls pushed %.1f %.1f (floor there: %d); last good %.1f %.1f; stick %.2f %.2f, speed %.1f, moving %d\n",
                frame_no, p->pos[0], p->pos[2], pre[0], pre[2], over_floor(pre), p->good[0], p->good[2], in->mx, in->mz, p->speed, moving);
    }
    if (!over_floor(p->pos)) {                      /* no floor: a fall and a life lost */
        if (!god) {
            p->flags |= PF_FALL; p->hp = 0; p->vy = 0.8f; p->legs = 31; p->anim_t = 0; p->body_t = 0; p->firing = 0;
            player_lose_life(p);
            se_play(n * 2 + 1);
            return;
        }
        memcpy(p->pos, p->good, 12);
    } else memcpy(p->good, p->pos, 12);

    /* damage: the first pending hit of the frame, unless blinking or shielded */
    if (p->pend && p->inv <= 0 && p->shield <= 0 && bomb_owner < 0 && !god) {
        p->hp -= p->pend_dmg; p->no_damage = 0;
        rumble(120 + (int)(p->pend_dmg * 3), 14);
        if (fx_tex) vfx_player_hit(p->muzzle); else burst(p->muzzle, 8, 9, 14, 0xFF6040);
        if (p->hp <= 0) {
            p->hp = 0; p->flags |= PF_DEAD; p->legs = 30; p->anim_t = 0; p->body_t = 0; p->firing = 0;
            player_lose_life(p);
            se_play(n * 2 + 1);
        } else {
            p->inv = 120; p->chain = 0;
            if (p->combo > p->best_combo) p->best_combo = p->combo;
            p->combo = 0; p->combo_t = 0;
            se_play(n * 2);
        }
    }
    p->pend = 0;
    if (p->flags & PF_DEAD) return;

    if (firing) player_fire(p, n);
    /* R: the option attack, when an option is in stock */
    if (in->r && !pad_prev[n].r && p->option_stock > 0 && bomb_owner < 0 && difficulty != 3) {
        p->option_stock--; p->opt_uses++;
        bomb_owner = n; bomb_t = 0; memcpy(bomb_pos, p->pos, 12);
        enemy_scale = 0;
        se_play(0x2E);
    }
}

/* The flame thrower's sound (the original's log): 0x24 when the stream starts, with it the looping 0x25 (the game's
 * SeLoopStart keeps its handle), and when the stream ends the loop is stopped and 0x26 played. The port had no
 * sound at all for this weapon. */
static void flame_sound(int n)
{
    const Player *p = &pl[n];
    int on = p->active && p->firing && p->weapon == 4 && gstate == GS_PLAY && !(p->flags & (PF_DEAD | PF_FALL | PF_OUT | PF_EXITED));
    if (on && !flame_snd[n]) {
        se_play(0x24);
        flame_snd[n] = se_loop_ex(0x25, 0xAFF, 0x1000);
        if (!flame_snd[n]) flame_snd[n] = -1;   /* no sound device: still one request a stream */
    } else if (!on && flame_snd[n]) {
        if (flame_snd[n] > 0) se_stop(&flame_snd[n]);
        flame_snd[n] = 0;
        se_play(0x26);
    }
}

/* the options: at the player's sides, easing to their places; while he fires, each sends a weapon 0 shot every 30
 * frames in the direction its formation gives (HdAsOption_Proc, 0x198860) */
static void options_update(int n)
{
    static const float form[7][2] = { { 0, 0 }, { 0, 0 }, { 135, -135 }, { 45, -45 }, { 90, -90 }, { 180, 180 }, { 0, 0 } };
    Player *p = &pl[n];
    int k;
    if (!p->active || (p->flags & (PF_EXITED | PF_OUT))) return;
    for (k = 0; k < 2; k++) {
        float side = k ? -96.0f : 96.0f, a = RAD(p->yaw), goal[3], d[3];
        Shot *s;
        /* the offset (side, 0, 0) turned with the player (his own +x is at his right when he faces up the screen) */
        goal[0] = p->pos[0] + side * cosf(a); goal[1] = 100; goal[2] = p->pos[2] - side * sinf(a);
        if (k >= p->option_stock) { memcpy(p->opt_pos[k], p->pos, 12); p->opt_pos[k][1] = 100; continue; }
        p->opt_pos[k][0] += (goal[0] - p->opt_pos[k][0]) * 0.2f; p->opt_pos[k][2] += (goal[2] - p->opt_pos[k][2]) * 0.2f;
        p->opt_pos[k][1] = 100;
        p->opt_yaw[k] = p->yaw + 180.0f + form[difficulty == 3 ? 0 : p->weapon][k];
        if (p->opt_delay[k] > 0) p->opt_delay[k] -= 1;
        if (!p->firing || gstate != GS_PLAY || p->opt_delay[k] > 0 || (p->flags & (PF_DEAD | PF_FALL))) continue;
        if (!(s = new_shot(n, 7))) continue;
        p->opt_delay[k] = 30;
        fwd_of(p->opt_yaw[k], d);
        memcpy(s->dir, d, 12);
        memcpy(s->tail, p->opt_pos[k], 12);
        s->head[0] = p->opt_pos[k][0] + d[0] * 128; s->head[1] = 100; s->head[2] = p->opt_pos[k][2] + d[2] * 128;
        s->speed = 48; s->life = 30; s->radius = 128;
        se_play(0x2D);
    }
}

/* ---------------------------------------------------------------- shots */
static void shot_end(Shot *s, uint32_t rgb)
{
    if (fx_tex && (s->kind == 0 || s->kind == 6 || s->kind == 7)) {     /* the game's streaks, thrown back along the shot */
        float n[3] = { s->tail[0] - s->head[0], 0.3f, s->tail[2] - s->head[2] };
        norm(n);
        vfx_wall_hit(s->head, n);
    } else burst(s->head, 5, 7, 10, rgb);
    s->state = 0;
}

static void shots_update(void)
{
    int i;
    for (i = 0; i < MAXSHOT; i++) {
        Shot *s = &shot[i];
        float prev[3], dmg;
        if (!s->state) continue;
        dmg = wtab[s->kind].dmg * dmg_mult[difficulty] * dmg_scale;
        memcpy(prev, s->head, 12);
        s->age++;
        switch (s->kind) {
        case 0: case 6: case 7: {
            float len = s->radius, old_tail[3];
            memcpy(old_tail, s->tail, 12);
            s->head[0] += s->dir[0] * s->speed; s->head[2] += s->dir[2] * s->speed;
            s->tail[0] = s->head[0] - s->dir[0] * len; s->tail[1] = s->head[1]; s->tail[2] = s->head[2] - s->dir[2] * len;
            if (enemies_hit_line(0, s->head, s->tail, s->owner, dmg, 0)) { shot_end(s, 0xFFE080); break; }
            if (seg_hits_walls(old_tail, s->head, NULL) >= 0) {
                /* a shot that ends on a wall: one of three quiet ricochets (the original: SePlayEx(0x20..0x22,
                   0x400, 0x1000) from the shot's end effect; none when it hits an enemy) */
                se_play_ex(0x20 + (int)(frand() * 2.99f), 0x400, 0x1000);
                shot_end(s, 0xFFE080);
                break;
            }
            if ((s->life -= 1) <= 0) s->state = 0;
            break;
        }
        case 1:
            if (s->state == 1) {
                float d[3];
                s->head[0] += s->dir[0] * s->speed; s->head[2] += s->dir[2] * s->speed;
                d[0] = s->head[0] - s->tail[0]; d[1] = 0; d[2] = s->head[2] - s->tail[2];
                if (sqrtf(dot3(d, d)) > 512) { s->tail[0] = s->head[0] - s->dir[0] * 512; s->tail[2] = s->head[2] - s->dir[2] * 512; }
                enemies_hit_line(1, s->head, s->tail, s->owner, dmg, 12);
                if (seg_hits_walls(prev, s->head, NULL) >= 0) { burst(s->head, 8, 8, 12, 0x40A0FF); s->state = 2; }
            }
            if ((s->life -= 1) <= 0) s->state = 0;
            break;
        case 2:
            if (s->state == 1) {
                float n[3], f;
                s->head[0] += s->vel[0]; s->head[1] += s->vel[1]; s->head[2] += s->vel[2];
                s->vel[1] -= 0.5f;
                if (s->head[1] <= 0 && s->vel[1] < 0 && over_floor(s->head)) {
                    s->head[1] = 1;
                    f = 0.4f + frand() * 0.1f; s->vel[0] *= f; s->vel[2] *= f;
                    s->vel[1] *= -(0.25f + frand() * 0.1f);
                    se_play(0x28);
                }
                if ((f = seg_hits_walls(prev, s->head, n)) >= 0) {
                    float k = 2 * dot3(s->vel, n);
                    s->head[0] = prev[0] + (s->head[0] - prev[0]) * f; s->head[2] = prev[2] + (s->head[2] - prev[2]) * f;
                    s->vel[0] = (s->vel[0] - k * n[0]) * 1.1f; s->vel[2] = (s->vel[2] - k * n[2]) * 1.1f;
                    se_play(0x28);
                }
                if ((s->timer -= 1) <= 0) {
                    s->state = 2; s->timer = 20; shake = 10;
                    if (fx_tex) vfx_grenade_blast(s->head); else burst(s->head, 30, 22, 40, 0xFFA040);
                    se_play(0x29);
                }
            } else {
                enemies_hit_sphere(384, s->head, s->owner, dmg, 5, 1);
                if ((s->timer -= 1) <= 0) s->state = 0;
            }
            break;
        case 3: {
            float mid[3];
            s->head[0] += s->dir[0] * s->speed; s->head[2] += s->dir[2] * s->speed;
            s->tail[0] = s->head[0] - s->dir[0] * 128; s->tail[1] = s->head[1]; s->tail[2] = s->head[2] - s->dir[2] * 128;
            s->radius += 1;
            if (fx_tex) vfx_fire_trail(s->head);
            mid[0] = (s->head[0] + s->tail[0]) * 0.5f; mid[1] = s->head[1]; mid[2] = (s->head[2] + s->tail[2]) * 0.5f;
            if (enemies_hit_sphere(s->radius, mid, s->owner, dmg, 0, 1)) { shot_end(s, 0xFFA020); break; }
            if (seg_hits_walls(prev, s->head, NULL) >= 0) { shot_end(s, 0xFFA020); break; }
            if ((s->life -= 1) <= 0) s->state = 0;
            break;
        }
        case 4: {                                   /* a flame puff: rides the stream, then drifts; hurts in its first half */
            const Player *o = &pl[s->owner];
            if (s->age <= 12 && o->firing && o->weapon == 4) {
                float d[3];
                fwd_of(o->fire_ang, d);
                memcpy(s->dir, d, 12);
                s->head[0] = o->muzzle[0] + d[0] * (56.0f + 14.0f * (float)s->age);
                s->head[2] = o->muzzle[2] + d[2] * (56.0f + 14.0f * (float)s->age);
                s->speed = 2;
            } else {
                s->head[0] += s->dir[0] * s->speed; s->head[2] += s->dir[2] * s->speed;
                if ((s->speed -= 0.5f) < 0) s->speed = 0;
            }
            s->radius += 16;
            if (s->age <= 16) enemies_hit_sphere(s->radius * 0.2f, s->head, s->owner, dmg, 5, 1);
            if ((s->life -= 1) <= 0) s->state = 0;
            break;
        }
        case 5: {
            float goal[3], d[3];
            Enemy *t = s->target >= 0 ? &enemy[s->target] : NULL;
            if (!t || t->state != EN_ALIVE || t->hp <= 0) {     /* choose the nearest live enemy within 10000 */
                int k;
                float bd = 10000.0f * 10000.0f;
                if (t) { s->aim[0] = s->head[0] + (frand() * 2 - 1) * 1024; s->aim[1] = s->head[1] + frand() * 1024; s->aim[2] = s->head[2] + (frand() * 2 - 1) * 1024; }
                s->target = -1; t = NULL;
                for (k = 0; k < MAXENEMY; k++) {
                    float e[3] = { enemy[k].pos[0] - s->head[0], enemy[k].pos[1] - s->head[1], enemy[k].pos[2] - s->head[2] };
                    if (enemy[k].state != EN_ALIVE || enemy[k].hp <= 0 || (enemy[k].flags & 2)) continue;
                    if (dot3(e, e) < bd) { bd = dot3(e, e); s->target = k; t = &enemy[k]; }
                }
            }
            memcpy(goal, t ? t->pos : s->aim, 12);
            memcpy(s->tail, s->head, 12);
            s->head[0] += s->dir[0] * s->speed; s->head[1] += s->dir[1] * s->speed; s->head[2] += s->dir[2] * s->speed;
            d[0] = goal[0] - s->head[0]; d[1] = goal[1] - s->head[1]; d[2] = goal[2] - s->head[2];
            norm(d);
            s->dir[0] += d[0] * 0.15f; s->dir[1] += d[1] * 0.15f; s->dir[2] += d[2] * 0.15f;
            norm(s->dir);
            if (enemies_hit_line(0, s->head, s->tail, s->owner, dmg, 0) || seg_hits_walls(s->tail, s->head, NULL) >= 0
                || s->head[1] < 0 || (s->life -= 1) <= 0) {
                if (fx_tex) vfx_missile_end(s->head); else burst(s->head, 14, 12, 22, 0xFFC060);
                se_play(0x2C);
                s->state = 0;
            } else if (s->age % 2 == 0) add_fx(1, s->head, NULL, 14, 14, 0xC0C0C0);
            break;
        }
        }
    }
}

/* ---------------------------------------------------------------- items, prisoners, doors */
static int item_pickup(int type, Player *p, int n, const float *at)
{
    int score = 200;
    /* the sounds are the game's (hdAsItemPickup 0x15FE10, and the original's log): a weapon's name and the pickup
       jingle 0x52; the option 0x1C and 0x52; a bonus the jingle 0x53, or 0x1D and 0x54 with the extra life */
    if (type <= 6) { set_weapon(p, type); if (type < 6) se_play(0x16 + type); se_play(0x52); if (fx_tex) vfx_weapon_change(p->pos); }
    else if (type == 7) { if (p->option_stock < 2) p->option_stock++; se_play(0x1C); se_play(0x52); }
    else if (type == 8) {
        int s = p->score / 10;
        if (s >= 10000 && s % 10000 == 0) { if (p->lives < 9) p->lives++; score = 500; add_popup_word(p->pos, 1); se_play(0x1D); se_play(0x54); }
        else {
            int steps = ((int)(time_left / 60.0f) % 10) + p->prisoners, idx = 0;
            while (steps-- > 0) idx = (idx + 15) % 16;
            score = bonus_tab[idx];
            se_play(0x53);
        }
    } else {                                        /* a prisoner */
        if (difficulty != 3) {
            /* the gift's word over the place (the game's popup kinds 3, 2, 5, 4) */
            if (type == 11) { time_left += 30 * 60; add_popup_word(p->pos, 3); }
            if (type == 12) { p->hp = max_hp[difficulty]; add_popup_word(p->pos, 2); if (fx_tex) { vfx_heal(p->pos); vfx_heal_ring(p->pos); } }
            if (type == 13) { p->w6_time += 15 * 60; set_weapon(p, 6); add_popup_word(p->pos, 5); }
            if (type == 14) { p->shield = 15 * 60; add_popup_word(p->pos, 4); }
        }
        p->chain++;
        score = p->chain <= 10 ? p->chain * 100 : (p->chain % 10 + 1) * 1000;
        p->prisoners++;
        if (getenv("AS_TELE")) printf("as_view: tele rescue frame %d kind %d\n", frame_no, type);
        /* the prisoner's voice by his kind (two samples at three pitches), then the rescue jingle 0x53 */
        switch (type) {
        case 9: se_play(0x14); break;
        case 10: se_play_ex(0x15, 0x10FF, 0x1000); break;
        case 11: se_play_ex(0x14, 0xAFF, 0xD00); break;
        case 12: se_play_ex(0x15, 0x10FF, 0x1300); break;
        case 13: se_play_ex(0x14, 0xAFF, 0x1300); break;
        default: se_play_ex(0x15, 0x10FF, 0xD00); break;
        }
        /* the quota: the voice 0x05 with GO TO THE EXIT (the exit's door gives its own 0x43 when it opens) */
        if (pl[0].prisoners + pl[1].prisoners >= quota && !quota_met) quota_met = 1;      /* (msg_update: the message and its voice) */
        se_play(0x53);
    }
    (void)n;
    return score;
}

static void items_update(void)
{
    int i;
    /* AS_RESCUELOOP=<frames> (a test, for pictures on the hardware): every so many frames of play the rescue's
       effects are started again at player 1: the blue floor glow and streaks, the points, the word LIFE UP and its
       green strands and glows. Nothing else happens (no sound, no score, no prisoner). With 36 a word and the
       effects are on the screen at every moment. */
    {
        static int rl = -1;
        if (rl < 0) { const char *e = getenv("AS_RESCUELOOP"); rl = e ? atoi(e) : 0; }
        if (rl > 0 && gstate == GS_PLAY && pl[0].active && !(pl[0].flags & (PF_DEAD | PF_FALL)) && frame_no % rl == 0) {
            add_popup(pl[0].pos, 100);
            add_popup_word(pl[0].pos, 2);
            if (fx_tex) { vfx_rescue(pl[0].pos); vfx_heal(pl[0].pos); vfx_heal_ring(pl[0].pos); }
            if (getenv("AS_TELE")) printf("as_view: tele rescueloop frame %d\n", frame_no);
        }
    }
    for (i = 0; i < nitem; i++) {
        Item *it = &item[i];
        Player *p;
        float dx, dz;
        it->t += 1.0f / 60.0f;
        if (it->flags & 2) continue;
        if (it->flags & 1) {                        /* a rescued prisoner plays his release animation, then is gone */
            const Model *m = m_pris[(it->type - 9) % 6];
            const Anim *a = m && m->na > 1 ? &m->anim[1] : NULL;
            if (!a || it->t > a->dur) it->flags |= 2;   /* (the game's end test: the time past the length) */
            continue;
        }
        if (it->type == 100) {                      /* a map terminal: the stage map shows while a player stands at it */
            if (gstate == GS_PLAY && (p = nearest_player(it->pos, 0))) {
                dx = p->pos[0] - it->pos[0]; dz = p->pos[2] - it->pos[2];
                if (sqrtf(dx * dx + dz * dz) <= PRADIUS + 64.0f) map_t = 240;
            }
            continue;
        }
        if (gstate != GS_PLAY || !on_screen(it->pos, 0.2f)) continue;
        if (!(p = nearest_player(it->pos, 0)) || (p->flags & (PF_DEAD | PF_FALL))) continue;
        dx = p->pos[0] - it->pos[0]; dz = p->pos[2] - it->pos[2];
        if (sqrtf(dx * dx + dz * dz) > PRADIUS + 64.0f) continue;
        {
            int score = item_pickup(it->type, p, (int)(p - pl), it->pos);
            float pp[3] = { it->pos[0], 200, it->pos[2] };
            add_score(p, score);
            add_popup(it->pos, score);
            /* the release animation comes through a blend of rate 0.5 (0x15FAC8): it stands at its start for 4 frames (the
               original's prisoner is gone between 85 and 90 frames after the rescue; the animation alone is 80) */
            if (it->type >= 9) { it->flags |= 1; it->t = -4.0f / 60.0f; if (fx_tex) vfx_rescue(it->pos); else burst(pp, 16, 10, 16, 0x80E0FF); }
            else { it->flags |= 2; if (!fx_tex) burst(pp, 10, 8, 12, 0xFFFF80); }      /* (the game: only the sound and the score) */
        }
    }
}

static void doors_update(void)
{
    int i;
    for (i = 0; i < ndoor; i++) {
        Door *d = &door[i];
        const Model *m = m_door[d->type ? 1 : 0];
        float dur = m && m->na ? m->anim[0].dur : 1.0f, old = d->t;
        int want;
        if (d->type == 1) want = quota_met;
        else {
            Player *p = nearest_player(d->pos, 0);
            float dx = p ? p->pos[0] - d->pos[0] : 0, dz = p ? p->pos[2] - d->pos[2] : 0;
            want = p ? sqrtf(dx * dx + dz * dz) <= PRADIUS + 150.0f : d->state;
        }
        if (want != d->state) { d->state = want; se_play(0x43); }
        /* the animation runs at rate 0.7 of the model player's 30 steps a second */
        d->t += (d->state ? 1.0f : -1.0f) * 0.7f / 30.0f;
        if (d->t < 0) d->t = 0;
        if (d->t > dur) d->t = dur;
        (void)old;
    }
}

/* poses door i and keeps its leaves' triangles for the collision tests */
static void door_pose(int i, int draw)
{
    Door *d = &door[i];
    Model *m = m_door[d->type ? 1 : 0];
    float root[12];
    uint32_t k;
    if (!m) return;
    root_at(root, d->yaw, d->pos, 1.0f);
    pose_model(m, root, m->na ? &m->anim[0] : NULL, d->t, NULL, 0);
    d->ntri = 0;
    for (k = 0; k + 2 < m->nt * 3 && d->ntri < 32; k += 3) {
        int j;
        for (j = 0; j < 3; j++) {
            const Vert *v = &m->out[m->idx[k + j]];
            float *o = d->tri + d->ntri * 9 + j * 3;
            o[0] = v->x * root[0] + v->y * root[3] + v->z * root[6] + root[9];
            o[1] = v->x * root[1] + v->y * root[4] + v->z * root[7] + root[10];
            o[2] = v->x * root[2] + v->y * root[5] + v->z * root[8] + root[11];
        }
        d->ntri++;
    }
    if (draw) draw_model(m);
}

static void doors_collision(void)
{
    int i;
    ndyn = 0;
    for (i = 0; i < ndoor; i++) {
        door_pose(i, 0);
        if (ndyn + (uint32_t)door[i].ntri > MAXDYN) break;
        memcpy(coll + (nwall + ndyn) * 9, door[i].tri, (size_t)door[i].ntri * 36);
        ndyn += (uint32_t)door[i].ntri;
    }
    coll_bounds(nwall, ndyn);
}

/* ---------------------------------------------------------------- the large messages and the clock's last minute
 * The game's message element (UI element 0x25: start 0x1A9D10, run 0x1AA120, table 0x2DE680 of 32-byte records:
 * place, size, sprite, blink, repeat, voice) has two slots; the clock's element (0x1A8CC0) fills them:
 *   slot 0: 2 GO TO THE EXIT (voice 0x05) when the quota is met (not in a boss room, not in the last stage)
 *   slot 1: 4 CAUTION! (voice 0x06) while 1200 < clock <= 1800, 3 HURRY UP! (voice 0x07) at 1200 and below; taken
 *           away again when the clock is put above 1800 (the TIME+30 prisoner)
 * A message that is put in starts in the middle of the screen (320, 240): it fades in to 0.7 over 30 frames while
 * a copy grows from 1.0 to 1.2 times and fades out, then it blinks: 60 frames down to nothing, 60 up, and so on.
 * Whenever it is at nothing it moves to its place over the gauge, and the other slot's message, if there is one,
 * takes its turn (the game does that on every frame the alpha is under 10 of 255: seven frames, so it changes).
 * The two messages with the repeat mark say their voice again every 180 frames of their own turns.
 * At 1800 and below a siren (the looping 0x44) runs, louder in four steps, and the picture pulses red (0 to 32
 * of 255 and back, 30 frames each way); the clock's digits are yellow under a minute and red under half, its
 * panel 1.2 and 1.5 times the size; from 11 seconds on the seconds left are shown large in mid-screen and spoken
 * (voices 0x08 "ten" to 0x12 "zero": 0x12 - n, 36 frames after the second begins, as the continue count).
 * Seen and timed in the original: pictures open1_q_*, open1_c_*, log logs_open1.txt (as-compare/open_notes.md). */
static struct { int id[2], cur, down, mid; float t, rep; } msg;
static int alarm_on, alarm_snd, alarm_vol, count_n = -1;
static float count_t;
static const struct { float w; int sheet_b, px, py, snd, repeat; } msg_tab[5] = {
    { 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0 }, { 208, 1, 304, 0, 0x05, 0 }, { 144, 0, 368, 440, 0x07, 1 }, { 144, 0, 368, 464, 0x06, 1 } };

static void msg_show(int slot, int id)
{
    msg.id[slot] = id; msg.cur = slot; msg.down = 1; msg.mid = 1; msg.t = 0; msg.rep = 180;
    se_play(msg_tab[id].snd);
}

static void msg_clear(void)
{
    memset(&msg, 0, sizeof msg);
    if (alarm_on) se_stop(&alarm_snd);
    alarm_on = 0; alarm_vol = 0; count_n = -1;
}

static float msg_alpha(void)                    /* 0 .. 0.7 */
{
    float u = msg.t - 30;
    if (u < 0) return msg.down ? 0.7f * msg.t / 30.0f : 0;
    u = fmodf(u, 120.0f);
    u = u < 60 ? u / 60 : (120 - u) / 60;
    return 0.7f * (msg.down ? 1 - u : u);
}

static int clock_caution(void) { return gstate == GS_PLAY && time_left <= 1800 && time_left > 0; }

static void msg_update(void)
{
    if (gstate != GS_PLAY) {
        if (alarm_on) { se_stop(&alarm_snd); alarm_on = 0; }
        return;
    }
    if (quota_met && room == 0 && !boss_only && msg.id[0] != 2 && quota > 0) msg_show(0, 2);
    if (time_left > 1800) msg.id[1] = 0;
    else if (time_left > 1200) { if (msg.id[1] != 4) msg_show(1, 4); }
    else if (msg.id[1] != 3) msg_show(1, 3);
    if (clock_caution()) {                          /* the siren: the game's SePlay(0x44) and its volume by the time left */
        int vol = time_left > 900 ? 0x57F : time_left > 600 ? 0xD72 : time_left > 300 ? 0x1565 : 0x1D59;
        if (!alarm_on) { alarm_snd = se_loop_ex(0x44, 0xAFF, 0x1000); alarm_on = 1; alarm_vol = 0; }
        if (vol != alarm_vol) { se_volume(alarm_snd, vol); alarm_vol = vol; }
    } else if (alarm_on) { se_stop(&alarm_snd); alarm_on = 0; }
    if (msg.id[0] || msg.id[1]) {
        msg.t += 1;
        if (msg.t > 29) {                           /* the element's run state begins when its start (30 frames) is over */
            int id = msg.id[msg.cur];
            if (id && msg_tab[id].repeat && msg.rep > 0 && (msg.rep -= 1) <= 0) { se_play(msg_tab[id].snd); msg.rep = 180; }
            if (msg_alpha() * 255.0f < 10.0f) { msg.mid = 0; if (msg.id[msg.cur ^ 1]) msg.cur ^= 1; }
        }
    }
    if (time_left < 660 && time_left > 0) {        /* the last seconds, counted aloud */
        int n = (int)(time_left / 60.0f);
        if (n != count_n) { count_n = n; count_t = 0; } else count_t += 1;
        if (count_t == 36) se_play(0x12 - n);
    } else count_n = -1;
}

/* NOW LOADING: the original shows a black screen with this strip (texture "nowroading", 512 x 64, drawn 640 x 96 of
 * its 448 lines at the bottom: seen at 351..454 of 480, pictures open1_c_2353 and on) while it reads the next scene
 * or stage from the disc: about 220 frames before an escape scene, 190 before a stage. The port reads its files in
 * one go inside a logic step, so the strip is drawn and shown once, just before the reading starts, and stays up
 * for exactly as long as the reading takes (a blink on a PC, longer from the MiSTer's card). Not at the program's
 * start (nothing to draw with yet) and not behind the title. AS_NOLOADING=1 leaves it out. */
static SDL_Window *the_win;
static int the_mh, no_loading;
static GLuint loading_tex;
static void loading_screen(void)
{
    if (!the_win || !loading_tex || no_loading || gstate == GS_TITLE) return;
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, 640, 480, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    blit(loading_tex, 512, 64, 0, 0, 512, 64, 0, 351, 640, 103, 0xFFFFFFFF);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glColor4ub(255, 255, 255, 255);
    projection();
    {   /* AS_LOADSHOT=<prefix>: a test - each loading screen written as a picture (numbered from 90000) and logged */
        static int n;
        const char *e = getenv("AS_LOADSHOT");
        if (e) { glFinish(); write_ppm(e, 90000 + n); printf("as_view: loading screen %d at frame %d\n", n, frame_no); n++; }
    }
#ifdef MISTER_PINEDRA
    if (the_mh) MH_PndOverlay(W, H);
#endif
    SDL_GL_SwapWindow(the_win);
}

/* ---------------------------------------------------------------- the stage's rules */
static void load_room(int r)
{
    char name[64];
    free_scene();
    snprintf(name, sizeof name, r ? "bstage%02d.bin" : "stage%02d.bin", stage);
    scene_ps2cull = 1; load_scene(name); scene_ps2cull = 0;
    snprintf(name, sizeof name, r ? "bcoll%02d.bin" : "coll%02d.bin", stage); load_coll(name);
    room = r;
    /* the boss room has no doors, items or trigger boxes */
    ndoor = r ? 0 : ndoor_s; nitem = r ? 0 : nitem_s; ntrig = r ? 0 : ntrig_s;
}

/* The last picture of the 3D view, kept as a texture and laid over the next ones while it fades: the demos'
 * dissolves. Works only if the GL library can copy the screen into a texture; if not, nothing is laid over. */
static GLuint grab_tex;
static int grab_request, grab_ok = -1, grab_test;
static int grab_late;       /* take the picture after the overlay is drawn: the overlay then feeds itself (a trail) */
static float dissolve_a, dissolve_step;

static void grab_frame(void)
{
    grab_request = 0;
    if (grab_ok == 0 || W > 1024 || H > 512) return;
    while (glGetError() != GL_NO_ERROR) ;
    if (!grab_tex) {
        glGenTextures(1, &grab_tex);
        glBindTexture(GL_TEXTURE_2D, grab_tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1024, 512, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    }
    glBindTexture(GL_TEXTURE_2D, grab_tex);
    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, W, H);
    grab_ok = glGetError() == GL_NO_ERROR;
    if (!grab_ok) printf("as_view: the GL library cannot copy the screen: no dissolves\n");
}

static void dissolve(float alpha, float frames)
{
    if (grab_ok != 1 || frames <= 0) return;
    dissolve_a = alpha; dissolve_step = alpha / frames;
}

/* The game's blur overlay during play (0x1435B0 + 0x1435D0: the frame before, laid over the new one at an alpha
 * that falls to nothing over `frames`): a motion trail behind whatever moves; a standing picture does not change.
 * The boss documents call it a "screen fade", and the port had drawn white flashes for it; the original shows
 * none (pictures o23bb_f360: the dash's smear; o23d_e29_1_22: the laser's; the last boss's flame leaves the
 * picture's mean where it was). On the MiSTer it is left out in the fights (a screen copy and a full-screen
 * blended layer every frame for up to 300 frames). */
static int trail_left;
static void trail(float alpha, float frames)
{
#ifdef MISTER_PINEDRA
    (void)alpha; (void)frames;
#else
    if (grab_ok == 0 || frames <= 0) return;
    if (trail_left <= 0) grab_request = 1;      /* (a running trail is only set back to its full strength) */
    dissolve_a = alpha; dissolve_step = alpha / frames;
    trail_left = (int)frames;
#endif
}

static void dissolve_draw(void)
{
    float u = (float)W / 1024.0f, v = (float)H / 512.0f;
    if (dissolve_a <= 0 || grab_ok != 1) return;
    glBindTexture(GL_TEXTURE_2D, grab_tex);
    glEnable(GL_TEXTURE_2D);
    glColor4f(1, 1, 1, dissolve_a);
    glBegin(GL_QUADS);
    glTexCoord2f(0, v); glVertex2f(0, 0); glTexCoord2f(u, v); glVertex2f(640, 0);
    glTexCoord2f(u, 0); glVertex2f(640, 480); glTexCoord2f(0, 0); glVertex2f(0, 480);
    glEnd();
}

static void menu_update(void);
static void result_begin(void);                 /* as_menu.h: the stage result's panel and name entry */
static int result_update(void);
static void menu_enter(void);
static void menu_to_title(void);
static int menu_stage_attack(void);
static void goentry_begin(void);                /* as_menu.h: the TOTAL SCORE table's name entry at a game over */
static int goentry_update(void), goentry_open(int i);
static void goentry_draw(void);
static int sv_unlock;                           /* as_save.h: the cleared-game extras, part of the save */
static int sv_cleared[4];                       /* per difficulty: bit n = stage n + 1 cleared (the game's save block +0x2594); bit 6 = the game cleared */
static void save_changed(void);
static int cont_row;
#include "as_demo.h"

/* AS_FILLSTAT=1 (a test): what vfx_draw sent this frame, in screens; after every vfx_draw (the game's and the escape scene's) */
static void fill_report(void)
{
    if (!vfx_fillstat) return;
    if (vfx_fillstat == 1)
        fprintf(stderr, "fill frame %d demo %d t %.0f: marks %.2f blended %.2f added %.2f sum %.2f screens, %d quads\n", frame_no, demo, demo_t,
            vfx_fill[0], vfx_fill[1], vfx_fill[2], vfx_fill[0] + vfx_fill[1] + vfx_fill[2], vfx_fill_n);
    fx_fill_last[0] = vfx_fill[0]; fx_fill_last[1] = vfx_fill[1]; fx_fill_last[2] = vfx_fill[2]; fx_quads_last = vfx_fill_n;
    vfx_fill[0] = vfx_fill[1] = vfx_fill[2] = 0; vfx_fill_n = 0;
}

#include "as_scene.h"

static void load_stage(int n)
{
    char name[64];
    int i;
    loading_screen();
    stage = n;
    /* what the stage before left loaded and this one does not use: every boss's models (each boss room loads its
     * own again) and the boss scenes' two models */
    if (!getenv("AS_NOGC")) boss_models_free();
    for (i = 0; i < 2 && !getenv("AS_NOGC"); i++) if (dm_boss[i]) { free_model(dm_boss[i]); dm_boss[i] = NULL; }
    cams_free(&dc_boss);
    for (i = 0; i < npath; i++) free(path[i].p);
    npath = nitem = ndoor = ntrig = nplace = 0;
    snprintf(name, sizeof name, "stage%02d.txt", stage); load_stage_table(name);
    boss_only = !data_exists("stage%02d.bin", stage);
    demo_load_stage();
    if (boss_only) demo_load_boss();
    if (boss_only) { for (i = 0; i < npath; i++) free(path[i].p); nitem_s = ndoor_s = ntrig_s = npath = nplace = 0; }
    load_room(boss_only ? 1 : 0);
    for (i = 0; i < 2; i++) {
        free_model(m_door[i]);
        snprintf(name, sizeof name, "door%02d_%d.bin", stage, i); m_door[i] = load_model(name, 0);
    }
    enemies_load();
    if (map_tex) glDeleteTextures(1, &map_tex);
    snprintf(name, sizeof name, "map%d.bin", stage);
    map_tex = load_image(name, NULL, NULL);
    map_t = 0;
    snprintf(name, sizeof name, "bstage%02d.bin", stage);
    have_boss_room = 0;
    {
        FILE *bf = data_open(name, 0);
        if (bf) { fclose(bf); have_boss_room = 1; if (boss_only || getenv("AS_NOGC")) boss_load(); }
    }
    if (getenv("AS_NOBOSS")) have_boss_room = 0;
    mem_report("stage load");
}

/* all players have left through the exit and the picture is black: on to the boss room (0x144A90) */
static void enter_boss_room(void)
{
    static const float bonus[4] = { 60, 45, 30, 45 };
    int i;
    loading_screen();
    load_room(1);
    vfx_reset();
    msg_clear();
    /* only what a room needs is kept loaded: the stage's enemies go, the boss's models come */
    if (!getenv("AS_NOGC")) {
        int k;
        for (k = 0; k < K_STAGE_END; k++) if (m_kind[k]) { free_model(m_kind[k]); m_kind[k] = NULL; }
        boss_load();
    }
    demo_load_boss();
    memset(shot, 0, sizeof shot); memset(fx, 0, sizeof fx); memset(popup, 0, sizeof popup);
    for (i = 0; i < 2; i++) {
        Player *p = &pl[i];
        if (!p->active || !(p->flags & PF_EXITED)) continue;
        p->flags = 0;
        p->pos[0] = boss_start[0] + (i ? 135.0f : 0.0f); p->pos[1] = 0; p->pos[2] = boss_start[1];
        memcpy(p->good, p->pos, 12);
        p->yaw = p->move_ang = p->fire_ang = 0; p->legs = 0; p->inv = 120; p->pend = 0;
    }
    time_left += bonus[difficulty] * 60;
    cam_dist = 1800; cam_pitch = 300; cam_timer = 0;
    cam_target[0] = boss_start[0]; cam_target[1] = PRADIUS; cam_target[2] = boss_start[1];
    enemies_reset();
    se_stop_loops();
    sound_bank = 1;
    boss_enter();
    music_track_after(stage_track(1), 15, MUS_WAIT_BOSS);
    gstate = GS_PLAY; gstate_t = 0;
    mem_report("boss room");
    if (stage == 0 && !no_enemy) boss_update();     /* one step puts stage 1's slimes on their rings: the entry demo shows them */
    demo_start(2);
}

/* The result screen's numbers (0x1AF1D0) and the clear rank (0x1AF9F0):
 *   time: 300 for every whole second of the stage's time limit not used (the boss room's extra time does not
 *     count), and 60,000 more for none left over or more than 100
 *   rescue: 200 each, and 30,000 more for all 16; kills 100 each; highest combo 100 each
 *   rank bonus: S 300,000, A 200,000, B 100,000, C 60,000, D 30,000 */
typedef struct { int time, rescue, kill, combo, rank_bonus, total, rank, secs_left; float clear_frames; } Result;
static Result result[2];
static float stage_frames;
static int no_continue[2] = { 1, 1 }, no_timer;      /* AS_NOTIMER: the time limit stands still (tests) */

static void result_compute(int n)
{
    static const int bonus[6] = { 0, 300000, 200000, 100000, 60000, 30000 };
    const Player *p = &pl[n];
    Result *r = &result[n];
    float left = time_limit[difficulty] * 60 - stage_frames, T = time_left;
    int neg = left < 0, secs, pris = pl[0].prisoners + pl[1].prisoners, clean = p->no_damage && p->no_death;
    int s, a, b, c;
    if (neg) left = 0;
    secs = (int)(left / 60.0f);
    r->clear_frames = stage_frames; r->secs_left = secs;
    r->time = secs * 300 + (((!neg && secs == 0) || secs > 100) ? 60000 : 0);
    r->rescue = p->prisoners * 200 + (p->prisoners > 15 ? 30000 : 0);
    r->kill = p->kills * 100;
    r->combo = p->best_combo * 100;
    s = clean + (p->opt_uses == 0) + (pris == 16);
    a = clean + (p->opt_uses == 0) + (T >= 1800) + (pris == 16);
    b = (p->no_death == 1) + (p->opt_uses < 2) + (T >= 1200) + (pris == 13) + (p->kills > 100);
    c = (p->deaths < 2) + (p->opt_uses < 2) + (T >= 900) + (pris == 12) + (p->kills > 80);
    if (s >= 3 && no_continue[n] == 1) r->rank = 1;
    else if (a >= 2 && b >= 3 && p->deaths <= 1 && no_continue[n] == 1) r->rank = 2;
    else if (clean) r->rank = 3;
    else if (b >= 3 && p->deaths <= 1 && no_continue[n] != 0) r->rank = 3;
    else if (c >= 2 && p->deaths <= 3) r->rank = 4;
    else r->rank = 5;
    r->rank_bonus = bonus[r->rank];
    r->total = r->time + r->rescue + r->kill + r->combo + r->rank_bonus;
}

static void stage_reset(int keep_players)
{
    sa_gain[0] = sa_gain[1] = 0;
    int i;
    vfx_reset();
    msg_clear();
    stage_frames = 0;
    fov_half_deg = game_fov;                    /* (the player select screen has its own angle) */
    if (!keep_players) no_continue[0] = no_continue[1] = 1;
    float p0[3] = { start_pos[0], 0, start_pos[1] }, p1[3] = { start_pos[0] + 135, 0, start_pos[1] };
    Player keep[2];
    const char *e;
    memcpy(keep, pl, sizeof keep);
    if (room != 0 && !boss_only) {              /* back from the boss room: the stage's own things again */
        load_room(0);
        if (!getenv("AS_NOGC")) { boss_models_free(); enemies_load(); }
    }
    sound_bank = boss_only; if (boss_only) music_track_after(stage_track(1), 15, MUS_WAIT_BOSS); else music_track_in(stage_track(0), 0);
    if (boss_only) { p0[0] = boss_start[0]; p0[2] = boss_start[1]; p1[0] = p0[0] + 135; p1[2] = p0[2]; }
    fade = 0; white_a = 0;
    if ((e = getenv("AS_POS")) && sscanf(e, "%f,%f", &p0[0], &p0[2]) == 2) { p1[0] = p0[0] + 135; p1[2] = p0[2]; }
    for (i = 0; i < nitem; i++) { item[i].flags = 0; }
    for (i = 0; i < ndoor; i++) { door[i].state = 0; door[i].t = 0; }
    memset(shot, 0, sizeof shot); memset(fx, 0, sizeof fx); memset(popup, 0, sizeof popup);
    enemies_reset();
    for (i = 0; i < 2; i++) {
        int was = keep[i].active;
        player_spawn(&pl[i], i ? p1 : p0);
        pl[i].active = i == 0 || (keep_players && was);
        if (keep_players && was) {
            pl[i].score = keep[i].score; pl[i].lives = keep[i].lives > 0 ? keep[i].lives : 3;
            pl[i].kills = keep[i].kills; pl[i].best_combo = keep[i].best_combo;
        }
        if ((e = getenv("AS_WEAPON"))) set_weapon(&pl[i], atoi(e) % 7);
        if ((e = getenv("AS_LIVES")) && atoi(e) > 0) pl[i].lives = atoi(e);      /* a test: start with so many lives */
        if ((e = getenv("AS_SCORE")) && !keep_players) pl[i].score = atoi(e);    /* a test: start with this score */
        if (getenv("AS_SHIELD")) pl[i].shield = 15 * 60;
        if (getenv("AS_W6")) { pl[i].w6_time = 15 * 60; set_weapon(&pl[i], 6); }
        if (getenv("AS_OPTIONS")) pl[i].option_stock = 2;
    }
    quota = (e = getenv("AS_QUOTA")) ? atoi(e) : quota_tab[difficulty];
    quota_met = quota <= 0; exits_open = 0;
    time_left = time_limit[difficulty] * 60;
    if ((e = getenv("AS_CLOCK")) && atof(e) > 0) time_left = (float)atof(e);      /* a test: the clock starts at so many frames */
    gstate = GS_PLAY; gstate_t = 0;
    cam_dist = 1750; cam_pitch = 300; cam_timer = 0;
    cam_target[0] = p0[0]; cam_target[1] = PRADIUS; cam_target[2] = p0[2];
    enemy_scale = 1; bomb_owner = -1;
    if (boss_only) {
        quota_met = 1; cam_dist = 1800; boss_enter();
        /* the last stage has the plain time limit: no boss room bonus (the original's clock reads 10800 on NORMAL
           when its fight starts; the port had 13500) */
        time_left = time_limit[difficulty] * 60;
    }
}

#define CONT_T0 40          /* frames from the last life lost to the CONTINUE? prompt */
#define CONT_T 570          /* frames the prompt stands: the count 9 to 0 from frame 6, a second each, the 0 for 24 frames */
static int over_time;       /* the game over came from a time over */
static float timeover_next;  /* GS_TIMEOVER: the frame of the next blast */
#define OUT_PRESS 450       /* frames a player who is out reads GAME OVER before PRESS START (while the other plays on) */
static float out_t[2];      /* frames since a player went out of the game while the other plays on */

static void rules_update(void)
{
    int i, in_play = 0, alive = 0;
    gstate_t += 1;
    for (i = 0; i < 2; i++) {
        Player *p = &pl[i];
        if (!p->active) {
            /* Start on a pad whose player is not in the game: join next to the other player */
            /* (not in STAGE ATTACK: the game's join and continue test, 0x145400, answers no at once in that mode) */
            if (gstate == GS_PLAY && !menu_stage_attack() && pad[i].start && !pad_prev[i].start && pl[1 - i].active && !(pl[1 - i].flags & (PF_EXITED | PF_OUT))) {
                float pos[3] = { pl[1 - i].pos[0], 0, pl[1 - i].pos[2] };
                int k;
                for (k = 0; k < 4; k++) {
                    float q[3] = { pos[0] + (k == 0 ? 135.0f : k == 2 ? -135.0f : 0), 0, pos[2] + (k == 1 ? 135.0f : k == 3 ? -135.0f : 0) };
                    if (over_floor(q)) { memcpy(pos, q, 12); break; }
                }
                player_spawn(p, pos);
                /* joining counts as a continue: the new player's score starts at 1 (seen in the original: pad 2's
                   Start in a one-player game gave player 2 three lives, full hit points and the score 00000001) */
                p->score = 1; no_continue[i] = 0;
            }
            continue;
        }
        /* Out of lives while the other player goes on (seen in the original with two pads, pictures two_p2out_*):
           his score field reads GAME OVER and his panel goes, from about 540 frames after his death PRESS START;
           Start on his pad then puts him back beside the other player with three lives, full hit points and 120
           frames of protection, his score cut to his count of continues, as the single player's continue does.
           Start is taken as soon as he is out, also while GAME OVER still shows (tried in the original in the ninth
           pass: he went out 93 frames after his death and a Start 171 frames after it brought him back at once;
           the port had waited for PRESS START). */
        if ((p->flags & PF_OUT) && gstate == GS_PLAY && pl[1 - i].active && !(pl[1 - i].flags & PF_OUT)) {
            out_t[i] += 1;
            if (out_t[i] >= 2 && pad[i].start && !pad_prev[i].start && !(pl[1 - i].flags & PF_EXITED)) {
                float pos[3] = { pl[1 - i].pos[0], 0, pl[1 - i].pos[2] };
                int k, sc = p->score % 10 + 1;
                for (k = 0; k < 4; k++) {
                    float q[3] = { pos[0] + (k == 0 ? 135.0f : k == 2 ? -135.0f : 0), 0, pos[2] + (k == 1 ? 135.0f : k == 3 ? -135.0f : 0) };
                    if (over_floor(q)) { memcpy(pos, q, 12); break; }
                }
                hiscore_note(p->score); no_continue[i] = 0;
                p->pos[0] = pos[0]; p->pos[1] = 0; p->pos[2] = pos[2];
                memcpy(p->good, p->pos, 12);
                p->lives = 3; p->hp = max_hp[difficulty]; p->inv = 120;
                p->flags &= ~(PF_OUT | PF_HIDDEN | PF_DEAD | PF_FALL);
                p->legs = 0; p->anim_t = 0; p->chain = 0; p->combo = 0; p->combo_t = 0; p->pend = 0;
                p->score = sc > 9 ? 9 : sc;
                out_t[i] = 0;
            }
        } else out_t[i] = 0;
        if (!(p->flags & (PF_EXITED | PF_OUT))) in_play++;
        if (p->lives > 0 || (p->flags & (PF_DEAD | PF_FALL))) alive++;
    }
    if (bomb_owner >= 0) {                          /* the option attack: 45 frames of charge, 150 of blast, 15 of fade */
        bomb_t += 1;
        if (bomb_t > 45 && bomb_t <= 195) {
            float n = bomb_t - 45, r = 128 + 0.075f * n * (n - 1);
            if (r > 1600) r = 1600;
            enemies_hit_sphere(r, bomb_pos, bomb_owner, 2.0f * dmg_mult[difficulty], 5, 0);
            shake = 4;
        }
        if (bomb_t >= 210) { bomb_owner = -1; enemy_scale = 1; for (i = 0; i < 2; i++) if (pl[i].active) pl[i].inv = 120; }
    }
    if (gstate != GS_TOBOSS && gstate != GS_TIMEOVER && fade > 0 && (fade -= 1.0f / 45.0f) < 0) fade = 0;
    /* the original starts the death demo 2 frames after the boss's last hit point (measured in the stage 2 fight:
       hit points gone at frame 981 of the fight, demo flag at 983); the port waited 40 */
    if (room == 1 && gstate == GS_PLAY && !demo3_played && !no_enemy && boss_is_dead() && ++demo_dead_wait > 2) {
        demo3_played = 1;                           /* the boss is beaten: its last scene, then the stage is cleared */
        if (demo_start(3)) return;
    }
    if (room == 1 && gstate == GS_PLAY && boss_done()) {        /* the boss is beaten: the stage is cleared */
        gstate = GS_CLEAR; gstate_t = 0; music_track_in(103, 5);
    }
    switch (gstate) {
    case GS_PLAY:
        if (bomb_owner < 0) { if (!no_timer) time_left -= 1; stage_frames += 1; }
        if (time_left <= 0) {                       /* time over: every player loses a life, the stage starts again */
            time_left = 0; gstate = GS_TIMEOVER; gstate_t = 0; timeover_next = 1;
            msg_clear();
            for (i = 0; i < 2; i++) if (pl[i].active && !(pl[i].flags & PF_OUT)) player_lose_life(&pl[i]);
            break;
        }
        for (i = 0; i < 2; i++) {                   /* a player in his exit box leaves the stage */
            Player *p = &pl[i];
            if (!p->active || (p->flags & (PF_EXITED | PF_OUT | PF_DEAD | PF_FALL))) continue;
            if (trig_test(4 + i)) { p->flags |= PF_EXITED | PF_HIDDEN; in_play--; }
        }
        if (in_play == 0) {
            int out = 0, gone = 0;
            for (i = 0; i < 2; i++) if (pl[i].active) { gone += (pl[i].flags & PF_EXITED) != 0; out += (pl[i].flags & PF_OUT) != 0; }
            if (gone && room == 0 && have_boss_room) { gstate = GS_TOBOSS; gstate_t = 0; music_fade(30, 0); }    /* the stage's music goes over 30 frames as the exit is entered (0x145190) */
            else if (gone) { gstate = GS_CLEAR; gstate_t = 0; music_track_in(103, 5); }
            else if (out) { gstate = GS_GAMEOVER; gstate_t = 0; over_time = 0; goentry_begin(); }
        }
        break;
    case GS_TOBOSS:                                 /* fade out, change rooms, fade in */
        /* the game: black over 10 frames (FadeOut 10.0) and the music over 30, which it waits for; then it
           reads the boss room (92 frames in the emulator from the last player's entry to the room) */
        fade = gstate_t / 10.0f; if (fade > 1) fade = 1;
        if (gstate_t >= 45) enter_boss_room();
        break;
    case GS_TIMEOVER:
        /* The time bomb goes off (VFXND_TimeBomb 0x12ADB0; seen in the original from the clock's 0 on: pictures
           open1_c_1904..2397, log logs_open1.txt). No text. For 300 frames a blast every 5 to 10 frames at a chance
           place within 1,000 of the view's middle and 100 to 420 above the floor (sound 0x2C at volume 0x1FFF and
           a chance pitch 0x400..0x7FF, a shake, the pad's motors); the HUD is gone after about 40 frames; the
           picture smears and goes white (measured: 9 % at 100 frames, 22 % at 150, 40 % at 200, 65 % at 250, white
           at 300: the square of the time); from 302 it goes black within 26 frames; the music fades at 349. Then the
           stage starts again from its approach scene, a life less. (The port showed TIME OVER and held the blasts
           back to the last 60 frames, as the earlier comparison had caught only the end.) */
        if (gstate_t <= 300) {
            float u = gstate_t / 300.0f, wv = u * u;
            const float sm = 0.6f;                  /* the smear's strength */
            /* the white is drawn over the picture that the smear then lays over the next one, so it piles up:
               to show wv of white the overlay's own alpha is wv (1 - sm) / (1 - sm wv) */
            white_step = 0; white_a = grab_ok == 1 ? wv * (1 - sm) / (1 - sm * wv) : wv;
            if (gstate_t >= timeover_next) {
                float wait = 5.0f + 5.0f * frand();
                float at[3] = { cam_target[0] + 1000.0f * (frand() * 2 - 1), 100.0f + 320.0f * frand(), cam_target[2] + 1000.0f * (frand() * 2 - 1) };
                timeover_next = gstate_t + wait;
                se_play_ex(0x2C, 0x1FFF, 0x400 + (int)(frand() * 1023.0f));
                if (fx_tex) vfx_timebomb_blast(at);
                shake = wait; rumble(127, wait * 0.5f);
            }
            /* the smear: each finished picture laid over the next (the demos' means) */
            if (gstate_t <= 1 && grab_ok != 0) grab_request = 1;
            else if (grab_ok == 1) { dissolve_a = sm; dissolve_step = 0; grab_late = 1; }
        } else {
            dissolve_a = 0;
            white_step = 0; white_a = 1;
            fade = (gstate_t - 302) / 26.0f;
            if (fade < 0) fade = 0;
            if (fade > 1) fade = 1;
        }
        if (gstate_t == 349) music_fade(20, 0);         /* 20 frames (0x1455A0) */
        if (gstate_t > 350) {
            white_a = 0; fade = 0;
            if (alive) {
                sc_stage = stage; sc_keep = 1; sc_two = 0; sc_skip = 0;
                if (!scene_begin(4, stage)) stage_reset(1);
            } else { gstate = GS_GAMEOVER; gstate_t = 0; over_time = 1; goentry_begin(); }
        }
        break;
    case GS_CLEAR:
        if (gstate_t == 1 && !boss_only)            /* (the last stage gives no clear bonuses: seen in the original) */
            for (i = 0; i < 2; i++) if (pl[i].active) {
                result_compute(i);
                add_score(&pl[i], result[i].total);
            }
        if (gstate_t == 1) result_begin();
        if (gstate_t > 1 && result_update()) {      /* Start or OK once the lines and the name are done (as_menu.h) */
            /* STAGE ATTACK is one stage: after its result the game ends (hdAsCtlProc's exit code 1: no escape
               scene, no next stage; the save, then the title) */
            if (menu_stage_attack()) { menu_to_title(); break; }
            /* on to the next stage that has data; after the last one, the first again */
            int next = stage + 1;
            char nm[32];
            FILE *nf;
            snprintf(nm, sizeof nm, "stage%02d.bin", next);
            if ((nf = data_open(nm, 0))) fclose(nf);
            else if (data_exists("bstage%02d.bin", next)) ;
            else {                                  /* that was the last stage: the ending, then the title */
                for (i = 0; i < 2; i++) if (pl[i].active) hiscore_note(pl[i].score);
                if (!scene_begin(6, 0)) { gstate = GS_ENDING; gstate_t = 0; }
                break;
            }
            /* the escape from this stage, the approach to the next, then the stage */
            sc_stage = next; sc_keep = 1; sc_two = 0; sc_skip = 0;
            if (!scene_begin(5, stage) && !scene_begin(4, next)) scene_start_stage();
        }
        break;
    case GS_GAMEOVER: {
        /* As the original runs it (compared in PCSX2): CONTINUE? with a count from 9 to 0, a second each, and
         * PRESS START BUTTON. START: the game goes on where it stopped (the enemies and the clock as they
         * were), three lives again, and the score falls to its count of continues (its last digit, one more
         * each time, 9 at most). No answer: GAME OVER on black, then the title. After a time over there is
         * no clock left to go on with, so the stage starts again. */
        int ok = 0, u;
        /* a score that makes the TOTAL SCORE table: the name is asked for first, under the score; CONTINUE? waits
           (the game's HUD panel, 0x1ABEE0, and its game UI state 0x1B7AA0; seen in the original, m_o7_go_o) */
        if (goentry_update()) { gstate_t = 1; break; }
        /* STAGE ATTACK has no CONTINUE (0x145400, 0x1B7AA0, read in the eighth pass): the HUD goes and GAME OVER comes at
           once (spoken, 0x13), stands 300 frames or until Start, then the save and the title */
        if (menu_stage_attack() && !over_time && gstate_t < CONT_T0 + CONT_T + 64) gstate_t = CONT_T0 + CONT_T + 64;
        u = (int)gstate_t - CONT_T0;
        for (i = 0; i < 2; i++) ok |= (pad[i].start && !pad_prev[i].start) || (pad[i].a && !pad_prev[i].a);
        /* (STAGE ATTACK: the voice when GAME OVER has come in, 30 frames after its first frame; then 300 frames or Start) */
        if (menu_stage_attack() && !over_time && u == CONT_T + 64 + 30) se_play(0x13);
        if (menu_stage_attack() && !over_time && (u >= CONT_T + 64 + 330 || (u > CONT_T + 64 + 30 && ok))) { menu_to_title(); break; }
        /* the count is spoken (the original's log: sounds 0x09 "nine" to 0x12 "zero", 60 frames apart from 6 frames
           into the prompt; the prompt ends 570 frames in; GAME OVER is spoken, 0x13, 65 frames after that and
           stands for about 380 frames) */
        if (u >= 6 && u < CONT_T + 0 && (u - 6) % 60 == 0 && (u - 6) / 60 <= 9) se_play(0x09 + (u - 6) / 60);
        if (u == CONT_T + 65 && !(menu_stage_attack() && !over_time)) se_play(0x13);
        if (gstate_t > CONT_T0 && gstate_t <= CONT_T0 + CONT_T && ok) {
            int sc[2] = { pl[0].score % 10 + 1, pl[1].score % 10 + 1 }, act[2] = { pl[0].active, pl[1].active };
            /* With two players only the one whose pad gave Start goes on (the original with both out: pad 2's
               Start brought back player 2 alone, score 2 after his second continue; player 1 stayed out). After
               a time over the stage starts again for both, as before. */
            if (act[0] && act[1] && !over_time)
                for (i = 0; i < 2; i++)
                    if (!((pad[i].start && !pad_prev[i].start) || (pad[i].a && !pad_prev[i].a))) { act[i] = 0; out_t[i] = OUT_PRESS; }
            for (i = 0; i < 2; i++) if (act[i]) { hiscore_note(pl[i].score); no_continue[i] = 0; }
            if (over_time) {
                for (i = 0; i < 2; i++) if (act[i]) pl[i].lives = 3;
                stage_reset(1);
            } else {
                for (i = 0; i < 2; i++) if (act[i]) {
                    Player *p = &pl[i];
                    p->lives = 3; p->hp = max_hp[difficulty]; p->inv = 120;
                    p->flags &= ~(PF_OUT | PF_HIDDEN | PF_DEAD | PF_FALL);
                    p->legs = 0; p->anim_t = 0; p->chain = 0; p->combo = 0; p->combo_t = 0;
                }
                gstate = GS_PLAY; gstate_t = 0;
            }
            for (i = 0; i < 2; i++) if (act[i]) pl[i].score = sc[i] > 9 ? 9 : sc[i];
        } else if (gstate_t > CONT_T0 + CONT_T + 380) menu_to_title();
        break;
    }
    case GS_ENDING:
        if (gstate_t > 1500 || (gstate_t > 180 && (pad[0].start || pad[1].start))) {
            menu_to_title();
        }
        break;
    case GS_TITLE:                                  /* the title and its menus (as_menu.h) */
        menu_update();
        break;
    }
}

/* ---------------------------------------------------------------- camera (hdAsCameraProc, 0x18C1D0) */
static void camera_update(float *cam, float *look_at)
{
    float goal[3], err = 0, pitch_goal = 300, sub[3][3], lo = room ? 1800.0f : 1500.0f, hi = room ? 5000.0f : 2500.0f;
    int i, n = 0, zone;
    goal[0] = goal[1] = goal[2] = 0;
    for (i = 0; i < 2; i++)
        if (pl[i].active && !(pl[i].flags & (PF_EXITED | PF_OUT))) {
            sub[n][0] = pl[i].pos[0]; sub[n][1] = PRADIUS; sub[n][2] = pl[i].pos[2];
            goal[0] += pl[i].pos[0]; goal[2] += pl[i].pos[2]; n++;
        }
    if (room == 1 && boss_camera(sub[2])) {
        if (n == 0) memcpy(sub[0], sub[2], 12);
        else if (n == 1) memcpy(sub[1], sub[2], 12);
        goal[0] += sub[2][0]; goal[2] += sub[2][2]; n++;
    }
    if (n == 0) memcpy(goal, cam_target, 12);
    else { goal[0] /= (float)n; goal[2] /= (float)n; goal[1] = PRADIUS; }
    if (n == 1) {
        cam_timer += 1;
        if (cam_timer > 300) err = 1750 - cam_dist;
    } else if (n >= 2) {
        /* Two or three subjects (hdAsCameraProc 0x18C1D0, the branch for more than one): each one's place on the
           screen (the players at their own height, the boss at its camera point's) against the screen shrunk by 128
           pixels left and right and 96 top and bottom; what sticks out, as the length of the overshoot, pushes the
           camera back, and 90 frames with all of them inside let it come closer by 20 a step. The camera's target
           is not the middle of their places in the world: it is the floor (y = 0) under the middle of their places
           on the screen. Read from the original in the last boss's fight: target (-84.4, 0, 107.8) for the player
           at (-150, 135, 600) and the boss point (0, 130, -350), distance 2,037 and standing still (the subjects sit
           on the margin). With the world's middle at the players' height the port stood at 2,215. */
        float over = 0, sx, sy, ax = 0, ay = 0, bx = 1.0f - 128.0f / 320.0f, by = 1.0f - 96.0f / 224.0f;
        int seen = 0;
        for (i = 0; i < n; i++) {
            float ox, oy;
            if (!to_screen(sub[i], &sx, &sy)) { over += 200; continue; }
            ox = fabsf(sx) > bx ? (fabsf(sx) - bx) * 320.0f : 0; oy = fabsf(sy) > by ? (fabsf(sy) - by) * 224.0f : 0;
            if (ox > 0 || oy > 0) over += sqrtf(ox * ox + oy * oy);
            ax += sx; ay += sy; seen++;
        }
        if (seen == n) {
            float ky = tanf(RAD(fov_half_deg)), kx = ky * (float)W / (float)H, dir[3];
            ax /= (float)n; ay /= (float)n;
            for (i = 0; i < 3; i++) dir[i] = fwd[i] + rgt[i] * ax * kx + up[i] * ay * ky;
            if (dir[1] < -1e-4f) {
                float t = -eye[1] / dir[1];
                goal[0] = eye[0] + dir[0] * t; goal[1] = 0; goal[2] = eye[2] + dir[2] * t;
            }
        }
        if (over > 0) { err = over; cam_timer = 0; }
        else if ((cam_timer += 1) > 90) err = -20;
    }
    zone = trig_test(1);
    if (zone) { err = trig[zone - 1].extra[0] - cam_dist; pitch_goal = trig[zone - 1].extra[1]; }
    if (gstate == GS_CLEAR && room == 1) {          /* (the last stage too: picture s7k_900 of the original) */
        /* behind the result panel the original looks down on the middle of the boss room from about 2,400 */
        goal[0] = 0; goal[1] = PRADIUS; goal[2] = 0; err = 2400 - cam_dist; zone = 0;
    }
    for (i = 0; i < 3; i++) cam_target[i] += (goal[i] - cam_target[i]) * (room ? 1.0f : 0.2f);
    cam_pitch += (pitch_goal - cam_pitch) * (room ? 1.0f : 0.02f);
    cam_dist += err * (room ? 0.4f : 0.1f);
    if (!zone) { if (cam_dist < lo) cam_dist = lo; if (cam_dist > hi) cam_dist = hi; }
    {   /* test switches AS_CAMPITCH / AS_CAMDIST: the game camera's pitch (degrees, 300 is the game's) and distance
           held at a value, as the comparison writes them into the original's camera work */
        static float tp = -1, td = -1;
        if (tp == -1) { tp = getenv("AS_CAMPITCH") ? (float)atof(getenv("AS_CAMPITCH")) : 0; td = getenv("AS_CAMDIST") ? (float)atof(getenv("AS_CAMDIST")) : 0; }
        if (tp > 0) cam_pitch = tp;
        if (td > 0) cam_dist = td;
    }
    memcpy(look_at, cam_target, 12);
    if (shake > 0) { look_at[0] += (frand() - 0.5f) * shake * 4; look_at[1] += (frand() - 0.5f) * shake * 4; shake -= 1; }
    cam[0] = look_at[0];
    cam[1] = look_at[1] - sinf(RAD(cam_pitch)) * cam_dist;
    cam[2] = look_at[2] + cosf(RAD(cam_pitch)) * cam_dist;
}

/* ---------------------------------------------------------------- drawing the game */
static void draw_player(int n)
{
    Player *p = &pl[n];
    Model *m = m_player[n ^ p1_char], *w;       /* the menu's choice: player 1 as Ricky or as Marie */
    const Anim *legs, *body;
    char name[24];
    float root[12];
    int bone, wb;
    if (!m || !p->active || (p->flags & (PF_HIDDEN | PF_EXITED | PF_OUT))) return;
    if (p->legs >= 40) snprintf(name, sizeof name, "base_bomset%02d", p->legs - 39);       /* 40, 41: at the time bomb */
    else snprintf(name, sizeof name, "base_%02d", p->legs + (p->legs == 10 || p->legs == 20 ? p->strafe : 0));
    legs = find_anim(m, name);
    snprintf(name, sizeof name, "blend_%02d_w%02d", p->legs + (p->legs == 10 || p->legs == 20 ? p->strafe : 0), p->weapon);
    body = find_anim(m, name);
    if (!legs) legs = find_anim(m, "base_00");
    if (p->legs != p->legs_shown) { p->anim_t = 0; p->legs_shown = p->legs; }
    if (legs) {
        float t = p->legs >= 30 ? (p->anim_t < legs->dur ? p->anim_t : legs->dur) : fmodf(p->anim_t, legs->dur);
        float tb = body ? (p->legs >= 30 ? (p->anim_t < body->dur ? p->anim_t : body->dur) : fmodf(p->anim_t, body->dur)) : 0;
        if ((legs != p->la || body != p->lb) && p->la) {       /* a new animation: blend from the old pose over 8 frames */
            p->ba = p->la; p->bb = p->lb; p->bta = p->lta; p->btb = p->ltb; p->blend = 8;
        }
        p->la = legs; p->lb = body; p->lta = t; p->ltb = tb;
        if (p->blend > 0) { bl_a0 = p->ba; bl_a1 = p->bb; bl_t0 = p->bta; bl_t1 = p->btb; bl_w = p->blend / 8.0f; }
        root_at(root, p->yaw + 180.0f, p->pos, 1.0f);
        pose_model(m, root, legs, t, body, tb);
        if (m->nb > 34) {                           /* LIFE UP's aura: its 36 places on the posed bones (as_vfx.h cure_aura_at) */
            static const int pr[9][2] = { { 10, 12 }, { 13, 14 }, { 14, 22 }, { 25, 26 }, { 26, 34 }, { 2, 3 }, { 3, 5 }, { 6, 7 }, { 7, 9 } };
            int a, b;
            for (a = 0; a < 36; a++)
                for (b = 0; b < 3; b++)
                    cure_bone[n][a][b] = m->world[pr[a / 4][0]][9 + b] + (m->world[pr[a / 4][1]][9 + b] - m->world[pr[a / 4][0]][9 + b]) * (float)(a % 4) / 3.0f;
            cure_bone_src[n] = p->pos; cure_bone_frame[n] = frame_no;
        }
    }
    /* the gun hangs on a body node: 3000 for weapon 5, 2000 for the others; its second node is the muzzle */
    w = m_weapon[p->weapon];
    bone = bone_by_id(m, p->weapon == 5 ? 3000 : 2000);
    wb = -1;
    if (w && bone >= 0) {
        pose_model(w, m->world[bone], w->na ? &w->anim[0] : NULL, 0, NULL, 0);
        wb = w->nb > 1 ? 1 : 0;
        memcpy(p->muzzle, &w->world[wb][9], 12);
    } else { p->muzzle[0] = p->pos[0]; p->muzzle[1] = 150; p->muzzle[2] = p->pos[2]; }
    if (m_option)
        for (bone = 0; bone < p->option_stock && bone < 2; bone++) {
            float r[12];
            root_at(r, p->opt_yaw[bone] + 180.0f, p->opt_pos[bone], 1.0f);
            pose_model(m_option, r, m_option->na ? &m_option->anim[0] : NULL, 0, NULL, 0);
            draw_model(m_option);
        }
    bone = bone_by_id(m, p->weapon == 5 ? 3000 : 2000);
    if (p->inv > 0 && (frame_no & 2) && !demo && intro_t <= 0 && !(p->flags & (PF_DEAD | PF_FALL))) return;     /* blinking */
    draw_model(m);
    if (w && bone >= 0 && !(p->flags & (PF_DEAD | PF_FALL))) draw_model(w);
}

static void draw_lights(void)
{
    int i;
    glBindTexture(GL_TEXTURE_2D, glow_tex);
    glEnable(GL_BLEND);
    glDepthMask(GL_FALSE);
    /* blob shadows */
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    if (demo == 2 || demo == 3) {                   /* the boss's scene: its shadow (size 512) at the room's middle */
        static const float mid0[3] = { 0, 0, 0 };
        disc(mid0, 2, 256, 0x00000060);
    }
    if (!demo && room == 1 && stage == 1 && b1_on && !b1_dead && a_hp > 0 && !no_enemy) {
        /* the floating first form of the stage 2 boss throws a blob shadow (seen in the original, picture s2b_f900) */
        float g[3] = { a_pos[0], 0, a_pos[2] };
        disc(g, 2, 256, 0x00000060);
    }
    for (i = 0; i < 2 && demo < 2 && !(fx_skip & 1); i++)
        if (pl[i].active && !(pl[i].flags & (PF_HIDDEN | PF_EXITED | PF_OUT | PF_FALL))) disc(pl[i].pos, 2, PRADIUS * 0.5f, 0x00000070);
    for (i = 0; i < MAXENEMY && !(fx_skip & 1); i++)
        if (enemy[i].state == EN_ALIVE && enemy[i].active && enemy[i].hp > 0 && enemy[i].pos[1] > 0 && !enemy_is_part(&enemy[i])
            && on_screen(enemy[i].pos, 0.2f)) {
            float g[3] = { enemy[i].pos[0], 0, enemy[i].pos[2] };
            disc(g, 2, enemy[i].radius * 0.6f, 0x00000070);
        }
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    for (i = 0; i < MAXSHOT && !(fx_skip & 2); i++) {
        const Shot *s = &shot[i];
        if (!s->state) continue;
        switch (s->kind) {
        case 0: case 6: case 7:
            if (fx_tex) {                               /* the game's shot picture, laid along the shot */
                float d[3] = { s->head[0] - s->tail[0], 0, s->head[2] - s->tail[2] }, sx, sz;
                norm(d);
                sx = -d[2] * 34; sz = d[0] * 34;
                glBindTexture(GL_TEXTURE_2D, fx_tex);
                glColor4ub(255, 200, 96, 255);
                glBegin(GL_QUADS);
                glTexCoord2f(192 / 512.0f, 1.0f); glVertex3f(s->tail[0] - sx, s->tail[1], s->tail[2] - sz);
                glTexCoord2f(256 / 512.0f, 1.0f); glVertex3f(s->tail[0] + sx, s->tail[1], s->tail[2] + sz);
                glTexCoord2f(256 / 512.0f, 0.5f); glVertex3f(s->head[0] + sx, s->head[1], s->head[2] + sz);
                glTexCoord2f(192 / 512.0f, 0.5f); glVertex3f(s->head[0] - sx, s->head[1], s->head[2] - sz);
                glEnd();
                glBindTexture(GL_TEXTURE_2D, glow_tex);
            } else { beam(s->tail, s->head, 70, 0xFF9020B0); beam(s->tail, s->head, 26, 0xFFF0A0FF); }
            break;
        case 1: if (s->state == 1) { beam(s->tail, s->head, 120, 0x40A0FFC0); beam(s->tail, s->head, 44, 0xC0E8FFFF); } break;
        case 2:
            if (s->state == 1) { spark(s->head, 40, 0xFF8020FF); spark(s->head, 18, 0xFFFFC0FF); }
            else { float r = 384.0f * (1.0f - s->timer / 20.0f * 0.6f); disc(s->head, 20, r, 0xFFA04080); spark(s->head, r * 0.5f, 0xFFE0A0C0); }
            break;
        case 3:
            if (fx_tex) { vfx_fire_wave(s->tail, s->head, s->radius); spark(s->head, s->radius * 0.6f, 0xFFC060C0); }
            else { beam(s->tail, s->head, s->radius * 1.6f, 0xFF602090); spark(s->head, s->radius * 1.3f, 0xFFA020FF); spark(s->head, s->radius * 0.5f, 0xFFFFC0FF); }
            break;
        case 4:                                     /* (on the MiSTer every third puff: big see-through layers are slow there) */
            if (fx_tex) { if (!vfx_light_blast || (i % 3) == 0) vfx_flame_puff(s->head, (float)s->age); }
            else spark(s->head, 30 + s->radius * 0.2f, 0xFF803000 | (uint32_t)(s->age < 32 ? 110 - s->age * 3 : 0));
            break;
        case 5: spark(s->head, 60, 0xFF8040C0); spark(s->head, 26, 0xFFFFFFFF); break;
        }
    }
    if (demo == 2) demo_strands();
    if (demo == 0 && !(fx_skip & 512)) { vfx_auras(); cure_draw(); }
    vfx_draw();
    fill_report();
    if (0) {                                        /* (the port's first muzzle flash; as_vfx.h has the game's) */
        glBindTexture(GL_TEXTURE_2D, fx_tex);
        for (i = 0; i < 2; i++) {
            const Player *p = &pl[i];
            float d[3], t0[3], sx, sz, len = 70 + 30 * (float)(frame_no & 1);
            if (!p->active || !p->firing || (p->flags & (PF_HIDDEN | PF_EXITED | PF_OUT | PF_FALL | PF_DEAD)) || (frame_no & 3) > 1) continue;
            fwd_of(p->fire_ang, d);
            t0[0] = p->pos[0] + d[0] * 95; t0[1] = p->pos[1] + 92; t0[2] = p->pos[2] + d[2] * 95;
            sx = -d[2] * 20; sz = d[0] * 20;
            glColor4ub(255, 220, 140, 230);
            glBegin(GL_QUADS);
            glTexCoord2f(448 / 512.0f, 0.75f); glVertex3f(t0[0] - sx, t0[1], t0[2] - sz);
            glTexCoord2f(480 / 512.0f, 0.75f); glVertex3f(t0[0] + sx, t0[1], t0[2] + sz);
            glTexCoord2f(480 / 512.0f, 0.5f); glVertex3f(t0[0] + sx + d[0] * len, t0[1], t0[2] + sz + d[2] * len);
            glTexCoord2f(448 / 512.0f, 0.5f); glVertex3f(t0[0] - sx + d[0] * len, t0[1], t0[2] - sz + d[2] * len);
            glEnd();
        }
        glBindTexture(GL_TEXTURE_2D, glow_tex);
    }
    for (i = 0; i < MAXFX && !(fx_skip & 64); i++) {
        const Fx *f = &fx[i];
        uint32_t a;
        if (f->life <= 0) continue;
        a = (uint32_t)(255.0f * f->life / f->life0);
        if (fx_tex && (f->kind == 2 || f->kind == 1)) {
            /* an explosion (its 16 frames in turn) or a puff of the game's smoke, facing the camera */
            int fr = (int)((1.0f - f->life / f->life0) * 16.0f);
            float r = f->kind == 2 ? f->size : 1.6f * f->size * (2.0f - f->life / f->life0), u0, v0, u1, v1;
            if (fr > 15) fr = 15;
            if (f->kind == 2) { u0 = (float)(fr % 8) * 64 / 512.0f; v0 = (float)(fr / 8) * 64 / 256.0f; u1 = u0 + 64 / 512.0f; v1 = v0 + 64 / 256.0f; }
            else { u0 = 128 / 512.0f; v0 = 0.5f; u1 = 192 / 512.0f; v1 = 0.75f; }
            glBindTexture(GL_TEXTURE_2D, fx_tex);
            if (f->kind == 2) glColor4ub(255, 255, 255, 255);
            else glColor4ub((uint8_t)(f->rgb >> 16), (uint8_t)(f->rgb >> 8), (uint8_t)f->rgb, (uint8_t)(a / 2));
            glBegin(GL_QUADS);
            glTexCoord2f(u0, v1); glVertex3f(f->pos[0] - (rgt[0] + up[0]) * r, f->pos[1] - (rgt[1] + up[1]) * r, f->pos[2] - (rgt[2] + up[2]) * r);
            glTexCoord2f(u1, v1); glVertex3f(f->pos[0] + (rgt[0] - up[0]) * r, f->pos[1] + (rgt[1] - up[1]) * r, f->pos[2] + (rgt[2] - up[2]) * r);
            glTexCoord2f(u1, v0); glVertex3f(f->pos[0] + (rgt[0] + up[0]) * r, f->pos[1] + (rgt[1] + up[1]) * r, f->pos[2] + (rgt[2] + up[2]) * r);
            glTexCoord2f(u0, v0); glVertex3f(f->pos[0] - (rgt[0] - up[0]) * r, f->pos[1] - (rgt[1] - up[1]) * r, f->pos[2] - (rgt[2] - up[2]) * r);
            glEnd();
            glBindTexture(GL_TEXTURE_2D, glow_tex);
            continue;
        }
        if (f->kind == 2) continue;
        if (fx_tex && f->kind == 0) {
            /* a red burst is drawn with the game's blood splats, a gray one with its flesh chunks */
            int cr = (int)(f->rgb >> 16 & 255), cg = (int)(f->rgb >> 8 & 255), cb = (int)(f->rgb & 255);
            int blood = cr > 2 * cg && cr > 2 * cb, gray = abs(cr - cg) < 48 && abs(cg - cb) < 48 && cr < 0xE0;
            if (blood || gray) {
                float w = blood ? 64.0f : 32.0f, r = blood ? 2.2f * f->size * (1.4f - 0.6f * f->life / f->life0) : 1.1f * f->size;
                float u0 = ((blood ? 256.0f : 384.0f) + (float)(i & 1) * w) / 512.0f, v0 = 0.5f, u1 = u0 + w / 512.0f, v1 = v0 + w / 256.0f;
                glBindTexture(GL_TEXTURE_2D, fx_tex);
                glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                glColor4ub((uint8_t)cr, (uint8_t)cg, (uint8_t)cb, (uint8_t)(a > 255 ? 255 : a));
                glBegin(GL_QUADS);
                glTexCoord2f(u0, v1); glVertex3f(f->pos[0] - (rgt[0] + up[0]) * r, f->pos[1] - (rgt[1] + up[1]) * r, f->pos[2] - (rgt[2] + up[2]) * r);
                glTexCoord2f(u1, v1); glVertex3f(f->pos[0] + (rgt[0] - up[0]) * r, f->pos[1] + (rgt[1] - up[1]) * r, f->pos[2] + (rgt[2] - up[2]) * r);
                glTexCoord2f(u1, v0); glVertex3f(f->pos[0] + (rgt[0] + up[0]) * r, f->pos[1] + (rgt[1] + up[1]) * r, f->pos[2] + (rgt[2] + up[2]) * r);
                glTexCoord2f(u0, v0); glVertex3f(f->pos[0] - (rgt[0] - up[0]) * r, f->pos[1] - (rgt[1] - up[1]) * r, f->pos[2] - (rgt[2] - up[2]) * r);
                glEnd();
                glBlendFunc(GL_SRC_ALPHA, GL_ONE);
                glBindTexture(GL_TEXTURE_2D, glow_tex);
                continue;
            }
        }
        spark(f->pos, 1.8f * f->size * (f->kind == 1 ? 2.0f - f->life / f->life0 : 0.4f + 0.6f * f->life / f->life0), f->rgb << 8 | a);
    }
    if (!(fx_skip & 128)) eshots_draw();
    if (room == 1 && !(fx_skip & 256)) boss_lights();
    if (bomb_owner >= 0 && !(fx_skip & 256)) {
        float n = bomb_t - 45, r = n > 0 ? 128 + 0.075f * n * (n - 1) : 60 + bomb_t * 2;
        if (r > 1600) r = 1600;
        disc(bomb_pos, 30, r, bomb_t < 196 ? 0x80C0FF50 : 0x80C0FF20);
        disc(bomb_pos, 32, r * 0.92f, 0x2040A040);
    }
    for (i = 0; i < 2 && !(fx_skip & 256); i++)
        if (pl[i].active && pl[i].shield > 0 && !(pl[i].flags & (PF_HIDDEN | PF_EXITED | PF_OUT)))
            disc(pl[i].pos, 140, PRADIUS * 1.2f, 0x60FFA040);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_TEXTURE_2D);
    glColor4ub(255, 255, 255, 255);
}

/* ---------------------------------------------------------------- the game's HUD, from its sheet UI_001A
 * The places were measured on screenshots of the PlayStation 2 game (see ATTRIBUTION.md); the pieces are drawn
 * one texel to one pixel of the 640 x 480 screen. Player 2's panel is player 1's, mirrored. */
static int old_hud;

/* a piece of the sheet at (x, y); mirrored about the screen's middle for player 2 */
static void ui_piece(int mirror, float px, float py, float pw, float ph, float x, float y, uint32_t rgba)
{
    if (mirror) blit(ui_tex, ui_w, ui_h, px + pw, py, -pw, ph, 640 - x - pw, y, pw, ph, rgba);
    else blit(ui_tex, ui_w, ui_h, px, py, pw, ph, x, y, pw, ph, rgba);
}

/* a piece stretched to width w: its two ends (cap texels wide) as they are, the middle stretched */
static void ui_bar(float px, float py, float pw, float ph, float cap, float x, float y, float w)
{
    blit(ui_tex, ui_w, ui_h, px, py, cap, ph, x, y, cap, ph, 0xFFFFFFFF);
    blit(ui_tex, ui_w, ui_h, px + cap, py, pw - 2 * cap, ph, x + cap, y, w - 2 * cap, ph, 0xFFFFFFFF);
    blit(ui_tex, ui_w, ui_h, px + pw - cap, py, cap, ph, x + w - cap, y, cap, ph, 0xFFFFFFFF);
}

/* the message whose turn it is (msg_update), and the last seconds' number */
static void msg_draw(void)
{
    int id = msg.id[msg.cur];
    if (id && uib_tex && ui_tex) {
        GLuint tex = msg_tab[id].sheet_b ? uib_tex : ui_tex;
        int tw = msg_tab[id].sheet_b ? 512 : ui_w, th = msg_tab[id].sheet_b ? 64 : ui_h;
        /* 1.5 times the sprite (24 lines of the game's 448 are 38 here); its middle at 240, later at 393 (the
           original's GO TO THE EXIT: 375 to 411) */
        float a = msg_alpha(), w = msg_tab[id].w * 1.5f, h = 38, cy = msg.mid ? 240.0f : 393.0f;
        blit(tex, tw, th, (float)msg_tab[id].px, (float)msg_tab[id].py, msg_tab[id].w, 24, 320 - w * 0.5f, cy - h * 0.5f, w, h, 0xFFFFFF00 | (uint32_t)(a * 255));
        if (msg.down && msg.t < 30) {              /* the copy that grows and goes while the message comes in */
            float g = 1.0f + 0.2f * msg.t / 30.0f, a2 = 0.7f * (1.0f - msg.t / 30.0f);
            blit(tex, tw, th, (float)msg_tab[id].px, (float)msg_tab[id].py, msg_tab[id].w, 24, 320 - w * g * 0.5f, cy - h * g * 0.5f, w * g, h * g, 0xFFFFFF00 | (uint32_t)(a2 * 255));
        }
    }
    if (count_n >= 0 && count_t < 57 && ui_tex) {
        /* the number: the sheet's light blue digits, 20 apart and 24 high, growing from 0.7 to 3 times over 36
           frames while it goes from half to full strength, then fading over 21 (0x1AAA20) */
        float sc = count_t < 36 ? 0.7f + 2.3f * count_t / 36.0f : 3.0f, a = count_t < 36 ? 0.5f + 0.5f * count_t / 36.0f : 1.0f - (count_t - 36) / 21.0f;
        int nd = count_n >= 10 ? 2 : 1, k;
        float dw = 20 * sc, dh = 24 * sc * 480.0f / 448.0f, x0 = 320 - dw * (float)nd * 0.5f;
        for (k = 0; k < nd; k++) {
            int dg = nd == 2 ? (k ? count_n % 10 : count_n / 10) : count_n;
            blit(ui_tex, ui_w, ui_h, (float)dg * 18 + 1, 448, 18, 24, x0 + dw * (float)k, 240 - dh * 0.5f, dw * 0.9f, dh, 0xFFFFFF00 | (uint32_t)(a * 255));
        }
    }
}

static void draw_game_hud(void)
{
    static const float icon[7][2] = { { 161, 11 }, { 161, 107 }, { 209, 11 }, { 161, 155 }, { 161, 59 }, { 209, 59 }, { 209, 107 } };
    char s[64];
    int i, k, top = hiscore;
    if (intro_t >= intro_hud_t + INTRO_TEXT && intro_t > 0 && uib_tex) {     /* THE TIME BOMB IS SET ! (454 x 40 at 93, 220 in the original) */
        float u = intro_t - intro_hud_t - INTRO_TEXT, a = u < 12 ? u / 12 : u > 100 ? (124 - u) / 24 : 1;
        /* 0.7: the original's text is translucent (its band's mean green 68 over a floor of 17.5; opaque gave 91) */
        blit(uib_tex, 512, 64, 0, 24, 302, 24, 93, 220, 454, 40, 0xFFFFFF00 | (uint32_t)(a * 0.7f * 255));
    }
    /* the score line: 1UP, TOP, 2UP */
    for (i = 0; i < 2; i++) if (pl[i].active && pl[i].score > top) top = pl[i].score;
    blit(ui_tex, ui_w, ui_h, 33, 113, 30, 15, 57, 27, 30, 15, 0xFFFFFFFF);
    blit(ui_tex, ui_w, ui_h, 96, 113, 31, 15, 262, 27, 31, 15, 0xFFFFFFFF);
    blit(ui_tex, ui_w, ui_h, 64, 113, 31, 15, 465, 27, 31, 15, 0xFFFFFFFF);
    /* a player who is out while the other plays on: GAME OVER, later PRESS START, and no panel (the original, two_p2out_*) */
    for (i = 0; i < 2; i++) {
        int out = pl[i].active && (pl[i].flags & PF_OUT) && gstate == GS_PLAY;
        snprintf(s, sizeof s, "%08d", i == 1 ? pl[1].score : pl[0].score);
        text(i ? 503 : 97, 28, 2, 0, i == 0 || pl[1].active || gstate == GS_GAMEOVER ? 0xFFFFFF : 0x909090,
            (gstate == GS_GAMEOVER && !goentry_open(i)) || (out && out_t[i] < OUT_PRESS) ? "GAME OVER" : (pl[i].active && !out) || goentry_open(i) ? s :
            menu_stage_attack() ? "" : "PRESS START");       /* (STAGE ATTACK: nobody can join, the field is empty: the original, m_o7_sa_o) */
    }
    snprintf(s, sizeof s, "%08d", top); text(300, 28, 2, 0, 0xFFFFFF, s);
    for (i = 0; i < 2; i++) {
        const Player *p = &pl[i];
        float frac = p->hp / max_hp[difficulty], bw;
        static int hud_out_t[2];
        int slid = 0;
        if (!p->active || ((p->flags & PF_OUT) && gstate == GS_PLAY)) continue;
        /* Out of lives: the life panel (bracket, gauge, lives, weapon, combo) closes whether or not a name entry
           follows (the HUD panel 0x1ABEE0 state 4; its close 0x1ACEF0: 30 frames, sliding 30 pixels outward while it
           fades; seen in the original's game over pictures: the panel is gone beside HI-SCORE!). Not at a time over.
           Here: the slide, without the fade. */
        if (gstate == GS_GAMEOVER && !over_time && p->lives < 1) {
            if (++hud_out_t[i] > 30) continue;
            glPushMatrix(); glTranslatef(i ? (float)hud_out_t[i] : -(float)hud_out_t[i], 0, 0); slid = 1;
        } else hud_out_t[i] = 0;
        if (frac < 0) frac = 0;
        if (frac > 1) frac = 1;
        if (i == 0) {
            ui_piece(0, 328, 72, 70, 54, -16, 81, 0xFFFFFFFF);  /* the bracket: lower, upper and inner parts */
            ui_piece(0, 348, 228, 58, 36, 36, 45, 0xFFFFFFFF);
            ui_piece(0, 435, 132, 75, 42, 43, 87, 0xFFFFFFFF);
            ui_piece(0, 412, 228, 98, 34, 100, 45, 0xFFFFFFFF); /* the life bar's frame */
            ui_piece(0, 280, 276, 62, 26, 123, 87, 0xFFFFFFFF); /* the lives' box */
        } else {
            /* player 2: the sheet has every one of these pieces a second time, mirrored (with the shadow still to
             * the lower right), so the panel is the mirror image at the right edge */
            blit(ui_tex, ui_w, ui_h, 404, 72, 68, 54, 640 + 16 - 68, 81, 68, 54, 0xFFFFFFFF);
            blit(ui_tex, ui_w, ui_h, 452, 268, 58, 36, 640 - 36 - 58, 45, 58, 36, 0xFFFFFFFF);
            blit(ui_tex, ui_w, ui_h, 436, 180, 75, 42, 640 - 43 - 75, 87, 75, 42, 0xFFFFFFFF);
            blit(ui_tex, ui_w, ui_h, 348, 268, 98, 34, 640 - 100 - 98, 45, 98, 34, 0xFFFFFFFF);
            blit(ui_tex, ui_w, ui_h, 280, 244, 62, 26, 640 - 123 - 62, 87, 62, 26, 0xFFFFFFFF);
        }
        bw = 81 * frac;
        rect(i ? 640 - 107 - bw : 107, 61, bw, 9, frac > 0.3f ? 0x20F040FF : 0xFF4030FF);
        blit(ui_tex, ui_w, ui_h, icon[p->weapon][0], icon[p->weapon][1], 46, 26, i ? 640 - 57 - 46 : 57, 73, 46, 26, 0xFFFFFFFF);
        for (k = 0; k < p->lives - 1 && k < 3; k++)     /* the icons are the spare lives (seen in the original: 3 lives, 2 icons) */
            blit(ui_tex, ui_w, ui_h, 129, 97, 14, 14, i ? 640 - 128 - 14 - (float)k * 16 : 128 + (float)k * 16, 93, 14, 14, 0xFFFFFFFF);
        if (p->lives > 3) { snprintf(s, sizeof s, "+%d", p->lives - 3); text(i ? 640 - 190 : 190, 92, 2, i ? 2 : 0, 0x60F0C0, s); }
        if (p->combo >= 2) {                        /* the combo counter: the sheet's blue digits and COMBO */
            float cx = i ? 507 : 146;                   /* COMBO stands still; the digits end just before it */
            int n = p->combo > 999 ? 999 : p->combo, nd = n >= 100 ? 3 : n >= 10 ? 2 : 1, dv = n >= 100 ? 100 : n >= 10 ? 10 : 1;
            for (k = 0; k < nd; k++, dv /= 10) blit(ui_tex, ui_w, ui_h, (float)(n / dv % 10) * 18 + 1, 448, 18, 24, cx - 4 - 17 * (float)(nd - k), 137, 18, 24, 0xFFFFFFFF);
            blit(ui_tex, ui_w, ui_h, 179, 474, 50, 13, cx, 146, 50, 13, 0xFFFFFFFF);
        }
        {                                           /* not on the game's panel: option stock and the timed pickups */
            float x = i ? 640 - 8 : 8;
            s[0] = 0;
            if (p->option_stock > 0) snprintf(s, sizeof s, "OPT %d", p->option_stock);
            if (p->w6_time > 0) snprintf(s + strlen(s), sizeof s - strlen(s), "  W %d", (int)(p->w6_time / 60) + 1);
            if (p->shield > 0) snprintf(s + strlen(s), sizeof s - strlen(s), "  SHIELD %d", (int)(p->shield / 60) + 1);
            if (s[0]) text(x, 168, 2, i ? 2 : 0, 0x60F0C0, s);
        }
        if (slid) glPopMatrix();
    }
    {   /* the timer: minutes ' seconds " hundredths, in the sheet's slanted digits. Seen in the original (pictures
           open2_clk_3660 / 3540 / 1860 / 1740): green, yellow under a minute and red under half a minute, and the
           panel 1.2 and 1.5 times its size then (widths 136 / 160 / 200 of 640), about its middle */
        static float ts = 1;
        uint32_t col = time_left < 30 * 60 ? 0xFF3028FF : time_left < 60 * 60 ? 0xF0E020FF : 0x30FF50FF;
        int t = time_left > 0 ? (int)time_left : 0, m = t / 3600, sec = t / 60 % 60, cc = t % 60 * 100 / 60;
        int d[4] = { m / 10 % 10, m % 10, sec / 10, sec % 10 };
        float x = 264, want = time_left < 30 * 60 ? 1.5f : time_left < 60 * 60 ? 1.2f : 1.0f;
        ts += (want - ts) * 0.2f;
        if (fabsf(want - ts) < 0.01f) ts = want;
        glPushMatrix();
        glTranslatef(320.5f, 68.0f, 0); glScalef(ts, ts, 1); glTranslatef(-320.5f, -68.0f, 0);
        ui_bar(364, 4, 50, 34, 18, 253, 51, 135);
        for (k = 0; k < 4; k++) {
            blit(ui_tex, ui_w, ui_h, (float)d[k] * 24, 488, 24, 24, x, 57, 24, 24, col); x += 19;
            if (k == 1) { blit(ui_tex, ui_w, ui_h, 240, 488, 16, 24, x + 2, 57, 16, 24, col); x += 9; }
        }
        blit(ui_tex, ui_w, ui_h, 160, 472, 12, 16, x + 4, 60, 12, 16, col); x += 12;
        blit(ui_tex, ui_w, ui_h, (float)(cc / 10) * 16, 472, 16, 16, x, 66, 16, 16, col);
        blit(ui_tex, ui_w, ui_h, (float)(cc % 10) * 16, 472, 16, 16, x + 11, 66, 16, 16, col);
        glPopMatrix();
    }
    if (room == 1 || boss_only) {                   /* the boss's gauge */
        float g = boss_gauge();
        /* the gauge fills up from empty when the fight starts (the original shows about an eighth, in red, 70
           frames after the entry demo and a full one by 250) */
        /* Ninth pass, the game's gauge widget (HUD child 8, fill 0x1B43A0, data 0x2DEA90: step 2.0): the shown value
           starts at 0 and moves 2 gauge units a frame toward the boss's value, up at the fight's start and down after
           damage (the piece between the two is red then); the gauge's full value is 100, and 200 for the stage 2
           boss (its two forms). The color goes by shown / full: green over 0.4, yellow over 0.2, else red (0x1AD9D0).
           Measured in the original (stage 2, a picture every 5 frames from the entry demo's end): nothing at frame
           65, 12 % in red at 80, 25 % yellow at 93, 49 % green at 118, 92 % at 160, full from 174: 1 % a frame from
           frame 68. (The port had filled every boss's gauge over 200 frames from frame 45.) */
        static int fill_t, fill_frame = -1;
        static float shown;
        float full = stage == 1 ? 200.0f : 100.0f;
        int df = frame_no - fill_frame > 0 && frame_no - fill_frame <= 30 ? frame_no - fill_frame : 0;     /* game frames, also when pictures are skipped */
        if (frame_no - fill_frame > 30 || frame_no < fill_frame) { fill_t = 0; shown = 0; }        /* the HUD was away: a new fight */
        fill_t += df;
        fill_frame = frame_no;
        if (g >= 0) {
            float target = (g > 1 ? 1 : g) * full, f;
            for (; df > 0 && fill_t >= 69; df--) {
                if (fabsf(target - shown) <= 2.0f) shown = target;
                else shown += target > shown ? 2.0f : -2.0f;
            }
            f = shown / full;
            ui_bar(364, 44, 50, 26, 14, 80, 424, 480);
            if (shown > target) rect(100 + 440 * target / full, 430, 440 * (shown - target) / full, 15, 0xFF0000FF);
            rect(100, 430, 440 * (shown > target ? target / full : f), 15, f > 0.4f ? 0x0CCB15FF : f > 0.2f ? 0xBCD21CFF : 0xF20403FF);
        }
    } else {
        /* the prisoners: 16 places; a rescue takes the last icon away; the orange part is as many places as the
         * quota, at the right end, so the exit opens when no icon is left on orange (two screenshots agree) */
        int q = quota > 16 ? 16 : quota, left = 16 - (pl[0].prisoners + pl[1].prisoners);
        float x0 = 199 + (float)(16 - q) * 16 - 4;
        ui_bar(364, 44, 50, 26, 14, 180, 424, 280);
        if (!quota_met) {                           /* with the exit open the orange part is gone */
            rect(x0, 429, 446 - x0, 16, 0xE86020FF);
            blit(ui_tex, ui_w, ui_h, 149, 112, 10, 16, 446, 429, 10, 16, 0xFFFFFFFF);
        }
        for (k = 0; k < left; k++) blit(ui_tex, ui_w, ui_h, 145, 97, 14, 14, 199 + (float)k * 16, 430, 14, 14, 0xFFFFFFFF);
        if (quota_met && gstate == GS_PLAY && !uib_tex && (frame_no & 32)) text(320, 402, 2, 1, 0x60FF60, "GO TO THE EXIT");
    }
    if (gstate == GS_PLAY) msg_draw();
}

#include "as_menu.h"
#include "as_save.h"

#include "as_auto.h"

/* (the stage result screen is result_draw in as_menu.h) */
static void draw_hud(void)
{
    char s[64];
    int i;
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, 640, 480, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    for (i = 0; i < MAXPOP; i++) {                  /* score popups over the place they belong to */
        float sx, sy;
        const float *src = popup[i].src ? popup[i].src : popup[i].pos;
        float age = 51 - popup[i].t, q[3], off, al;      /* 1 on the frame it is made */
        int n6;
        if (popup[i].t <= 0 || age < 2) continue;
        n6 = (int)age - 2; if (n6 > 6) n6 = 6;
        off = 150.0f + 112.5f * (1.0f - powf(0.6f, (float)n6));
        al = age <= 44 ? 42.5f * (age - 1) : 255.0f - 42.5f * (age - 44);     /* (the hold measured: full at 44, gone by 51) */
        q[0] = src[0]; q[1] = src[1] + off + (popup[i].src ? PRADIUS : 0); q[2] = src[2];      /* (the game's player place is his middle, 135 up) */
        if (al <= 0 || !to_screen(q, &sx, &sy)) continue;
        text_alpha = al > 255 ? 255 : (int)al;
        if (popup[i].word) text(320 + sx * 320, 240 - sy * 240 - 7.1f, 2, 1, popup[i].rgb, popup[i].word);
        else {
            snprintf(s, sizeof s, "%d", popup[i].value);
            text(320 + sx * 320, 240 - sy * 240 - 7.1f, 2, 1, 0xFFFFFF, s);
        }
        text_alpha = 255;
    }
    dissolve_draw();
    if (grab_test) {                                /* AS_GRABTEST: the screen copied at frame 120, shown small */
        if (frame_no == 120) grab_request = 1;
        if (grab_ok == 1) blit(grab_tex, 1024, 512, 0, (float)H, (float)W, -(float)H, 20, 300, 200, 150, 0xFFFFFFFF);
    }
    if (demo == 9) ;
    else if (demo) demo_bars();
    else if (gstate == GS_CLEAR) ;                  /* the result screen stands alone */
    else if (gstate == GS_GAMEOVER && gstate_t > CONT_T0) ;     /* and so does the continue prompt */
    else if (intro_t > 0 && intro_t < intro_hud_t + INTRO_HUD) ;        /* at the bomb: no HUD yet */
    else if (gstate == GS_TIMEOVER && gstate_t > 40) ;           /* the bomb has gone off: the HUD is gone (the original: after about 40 frames) */
    else if (ui_tex && !old_hud && gstate != GS_TITLE) {
        if (clock_caution()) {                      /* the last half minute: the picture pulses red, 0 to 32 of 255 and back in 60 frames */
            float u = fmodf((float)frame_no, 60.0f) / 30.0f;
            rect(0, 0, 640, 480, 0xFF000000 | (uint32_t)(32.0f * (u < 1 ? u : 2 - u)));
        }
        draw_game_hud();
    }
    else {
    for (i = 0; i < 2 && gstate != GS_TITLE; i++) {
        const Player *p = &pl[i];
        float x = i ? 456.0f : 24.0f;
        uint32_t col = i ? 0xFF80C0 : 0x80C0FF;
        if (!p->active) { if (i) text(616, 12, 2, 2, 0x909090, "2P PRESS START"); continue; }
        snprintf(s, sizeof s, "%dP %8d", i + 1, p->score);
        text(x, 12, 2, 0, col, s);
        rect(x, 30, 136, 10, 0x000000A0);
        rect(x + 2, 32, 132 * (p->hp / max_hp[difficulty]), 6, p->hp > max_hp[difficulty] * 0.3f ? 0x40E060FF : 0xFF4030FF);
        if (ui_tex) {
            /* the weapons' icons on the game's HUD sheet (UI_001A): G shot, L laser, B grenade, F fireball, FF flame,
             * H homing missile, S fan; 46 x 26 each */
            static const float icon[7][2] = { { 161, 11 }, { 161, 107 }, { 209, 11 }, { 161, 155 }, { 161, 59 }, { 209, 59 }, { 209, 107 } };
            blit(ui_tex, ui_w, ui_h, icon[p->weapon][0], icon[p->weapon][1], 46, 26, x + 44, 41, 46, 26, 0xFFFFFFFF);
            snprintf(s, sizeof s, "*%d", p->lives);
            text(x, 44, 2, 0, 0xFFFFFF, s);
            snprintf(s, sizeof s, "OPT %d", p->option_stock);
            text(x + 98, 44, 2, 0, 0xFFFFFF, s);
        } else {
            snprintf(s, sizeof s, "*%d  %s  OPT %d", p->lives, wname[p->weapon], p->option_stock);
            text(x, 44, 2, 0, 0xFFFFFF, s);
        }
        if (p->combo >= 2) { snprintf(s, sizeof s, "%d HIT", p->combo); text(x, 62, 2, 0, 0xFFE040, s); }
        if (p->w6_time > 0) { snprintf(s, sizeof s, "%d", (int)(p->w6_time / 60) + 1); text(x + 150, 28, 2, 0, 0xFFA040, s); }
        if (p->shield > 0) { snprintf(s, sizeof s, "SHIELD %d", (int)(p->shield / 60) + 1); text(x + 96, 62, 2, 0, 0x60FFA0, s); }
    }
    if (gstate != GS_TITLE) {
        snprintf(s, sizeof s, "%d:%02d", (int)(time_left / 3600), (int)(time_left / 60) % 60);
        text(320, 10, 3, 1, time_left < 30 * 60 ? 0xFF5040 : 0xFFFFFF, s);
        snprintf(s, sizeof s, room ? "STAGE %d BOSS" : "STAGE %d  RESCUED %d/%d", stage + 1, pl[0].prisoners + pl[1].prisoners, quota);
        text(320, 38, 2, 1, quota_met ? 0x60FF60 : 0xFFFFFF, s);
    }
    if (quota_met && room == 0 && gstate == GS_PLAY && (frame_no & 32)) text(320, 440, 2, 1, 0x60FF60, "EXIT OPEN");
    if (room == 1 && boss_gauge() >= 0) {
        rect(170, 452, 300, 12, 0x000000A0);
        rect(172, 454, 296 * boss_gauge(), 8, 0xFF4030FF);
        text(160, 452, 2, 2, 0xFFFFFF, "BOSS");
    }
    }
    if (map_t > 0 && map_tex && room == 0 && gstate == GS_PLAY && stage < 6) {
        /* the stage map (0x1AB330): the players and the prisoners not yet rescued, by the game's table 0x2DDE40:
         * origin x, z; world width, depth; offset x, y; map width, height (for a map drawn 96 wide; here twice that) */
        static const float mt[6][8] = { { 0, -500, 3600, 3600, 0, 1, 39, 38 }, { 0, 0, 3600, 3700, 0, 0, 39, 39 }, { 0, 50, 4500, 4500, 0, 0, 38, 38 },
            { 0, 0, 3500, 3400, 0, 1, 39, 37 }, { 0, 0, 3600, 3700, 0, 1, 38, 37 }, { 100, 0, 3600, 3700, 0, 0, 39, 38 } };
        const float *t = mt[stage], mx0 = 36, my0 = 156;
        blit(map_tex, 64, 64, 0, 0, 64, 64, mx0, my0, 120, 128, 0xFFFFFFB0);
        for (i = 0; i < nitem; i++)
            if (item[i].type >= 9 && item[i].type <= 14 && item[i].flags == 0)
                rect(mx0 + 60 + 1.25f * (t[6] * (item[i].pos[0] - t[0]) / t[2] + t[4]) - 2, my0 + 64 + 1.34f * (t[7] * (item[i].pos[2] - t[1]) / t[3] + t[5]) - 2, 4, 4, 0xFFFFFFFF);
        for (i = 0; i < 2; i++)
            if (pl[i].active && !(pl[i].flags & PF_OUT) && (frame_no & 8))
                rect(mx0 + 60 + 1.25f * (t[6] * (pl[i].pos[0] - t[0]) / t[2] + t[4]) - 2, my0 + 64 + 1.34f * (t[7] * (pl[i].pos[2] - t[1]) / t[3] + t[5]) - 2, 5, 5, 0xFF2020FF);
    }
    if (gstate == GS_CLEAR) result_draw();          /* as_menu.h */
    else if (gstate == GS_GAMEOVER) { goentry_draw(); continue_draw(gstate_t - CONT_T0); }
    else if (gstate == GS_ENDING) {
        rect(0, 0, 640, 480, 0x000000C0);
        text(320, 120, 4, 1, 0x60FF60, "CONGRATULATIONS");
        text(320, 170, 2, 1, 0xFFFFFF, "ALL SEVEN STAGES CLEARED");
        for (i = 0; i < 2; i++) if (pl[i].active) {
            snprintf(s, sizeof s, "%dP  SCORE %d", i + 1, pl[i].score);
            text(320, 230 + (float)i * 34, 3, 1, 0xFFE040, s);
        }
        snprintf(s, sizeof s, "HI-SCORE %d", hiscore);
        text(320, 330, 3, 1, 0xFFFFFF, s);
    }
    if (gstate == GS_TITLE) menu_draw();
    if (paused) pause_draw();
    if (white_a > 0) rect(0, 0, 640, 480, 0xFFFFFF00 | (uint32_t)(255.0f * white_a));
    if (fade > 0) rect(0, 0, 640, 480, (uint32_t)(255.0f * (fade > 1 ? 1 : fade)));
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glColor4ub(255, 255, 255, 255);
    projection();
}

static void draw_world(void)
{
    int i, boss_first;
    double t_in = seconds();
    if (demo >= 4) { scene_draw(); return; }
    if (gstate == GS_TITLE) { if (msub == M_PSEL) psel_draw3d(); return; }      /* the title's pattern covers the screen */
    /* Stage 7's boss is drawn before its room: it stands over a fifth of the picture and has no see-through parts, so
       the room behind it then fails the depth test in place of being textured, written and painted over (AS_DRAWSTAT:
       0.33 screens less written by the room). The picture is the same: the boss's solid pass and its second passes
       (depth "equal" on that pass) come out as before, and nothing blended is drawn between the room and the boss.
       AS_NOBOSSFIRST=1: the room first, as before. */
    {
        static int off = -1;
        if (off < 0) off = getenv("AS_NOBOSSFIRST") != NULL;
        boss_first = !off && demo < 2 && room == 1 && stage == 6;
    }
    model_cull_ok = 1;
    if (boss_first) { ds_boss = 1; boss_draw(); ds_boss = 0; }
    scene_pass = 0;
    draw_scene();
    scene_pass = -1;
    t_scene += seconds() - t_in;
    for (i = 0; i < ndoor; i++) door_pose(i, on_screen(door[i].pos, 0.6f));
    for (i = 0; i < nitem; i++) {
        Item *it = &item[i];
        float root[12];
        Model *m;
        if ((it->flags & 2) || it->type == 100 || !on_screen(it->pos, 0.25f)) continue;
        if (it->type <= 8) {
            m = m_item[it->type];
            if (!m) continue;
            root_at(root, it->yaw, it->pos, 1.0f);
            pose_model(m, root, m->na ? &m->anim[0] : NULL, m->na ? fmodf(it->t, m->anim[0].dur) : 0, NULL, 0);
            draw_model(m);
        } else {
            const Anim *a;
            m = m_pris[(it->type - 9) % 6];
            if (!m) continue;
            a = m->na ? &m->anim[(it->flags & 1) && m->na > 1 ? 1 : 0] : NULL;
            root_at(root, it->yaw, it->pos, 1.0f);
            pose_model(m, root, a, a ? ((it->flags & 1) ? (it->t < 0 ? 0 : it->t < a->dur ? it->t : a->dur) : fmodf(it->t, a->dur)) : 0, NULL, 0);
            draw_model(m);
            if (!(it->flags & 1) && m_trap) {       /* the capsule that holds him */
                pose_model(m_trap, root, m_trap->na ? &m_trap->anim[0] : NULL, 0, NULL, 0);
                draw_model(m_trap);
            }
        }
    }
    if (demo >= 2) {                                /* the boss's scene: its demo model */
        demo_draw();
        if (demo == 2 && stage == 0 && room == 1) { b_rings_only = 1; boss_draw(); b_rings_only = 0; }     /* and stage 1's rings of slimes */
        if ((demo == 2 || demo == 3) && stage == 2 && room == 1) { b2_eggs_only = 1; boss_draw(); b2_eggs_only = 0; }      /* stage 3's eggs stand in the room in both boss demos (seen in the original) */
    }
    else {
        enemies_draw();
        if (room == 1 && !boss_first) { ds_boss = 1; boss_draw(); ds_boss = 0; }
        /* after the last boss the players are not shown (the original's empty room behind the score) */
        for (i = 0; i < 2; i++) if (!(boss_only && gstate == GS_CLEAR)) draw_player(i);
    }
    model_cull_ok = 0;
    scene_pass = 1;                                /* the room's blended textures (gratings, glass) over the models */
    draw_scene();
    scene_pass = -1;
    ds_set(DS_EFFECTS);
    if (!DS_SKIP(DS_EFFECTS)) {
        /* The effects are blended quads of pictures with empty corners and rims (the blood, the glows, the floor
           marks): a pixel whose alpha is nothing changes nothing when it is blended or added, so it is thrown away
           before the blend (alpha test "greater than 0", as the room's blended pass has it): the same picture, and no
           read and write of the frame buffer for those pixels. In play the blood of hits and kills is 1 to 1.6 screens
           of blending a frame on average and 4 to 9 in the heaviest seconds (AS_DRAWSTAT).
           AS_NOFXALPHATEST=1: every pixel blended, as before. */
        static int off = -1;
        if (off < 0) off = getenv("AS_NOFXALPHATEST") != NULL;
        if (!off) { glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0.0f); }
        draw_lights();
        if (!off) glDisable(GL_ALPHA_TEST);
    }
    ds_set(-1);
}

static int shots_alive(void)
{
    int i, n = 0;
    for (i = 0; i < MAXSHOT; i++) n += shot[i].state != 0;
    return n;
}

static void logic_step(void)
{
    int i;
    frame_no++;
    music_step(frame_no);
    if (dissolve_a > 0) dissolve_a -= dissolve_step;
    if (trail_left > 0) { trail_left--; if (grab_ok == 1) grab_late = 1; }      /* a trail feeds itself (trail()) */
    if (rumble_t > 0) rumble_t -= 1;
    if (demo == 9) { demo_t += 1; rules_update(); return; }     /* the title over the opening scene */
    if (demo == 1 && !no_enemy && room == 0) {      /* the fly-by: the walkers near the camera's view walk */
        en_demo = 1;
        en_demo_focus[0] = eye[0] + fwd[0] * 900; en_demo_focus[2] = eye[2] + fwd[2] * 900;
        enemies_update();
        en_demo = 0;
    }
    if (demo == 1) pl[0].anim_t += 1.0f / 60.0f;
    if (demo) { demo_step(); return; }
    if (intro_t > 0) {
        Player *p = &pl[0];
        intro_t += 1;
        /* the voice that goes with THE TIME BOMB IS SET ! (the original: sound 0x04, 57 frames after its intro flag falls) */
        if (intro_t >= intro_hud_t + INTRO_TEXT && intro_t - 1 < intro_hud_t + INTRO_TEXT && room == 0) se_play(0x04);
        /* the stage's music comes up over 60 frames from the end of the intro flag (the original's log: its fade-in
           call 594 frames after the flag came up; the port started the track at the last shot's end, 60 frames early) */
        if (intro_t >= intro_hud_t && intro_t - 1 < intro_hud_t) music_track_after(stage_track(room), 60, MUS_WAIT_STAGE);
        p->anim_t += 1.0f / 60.0f;
        p->legs = intro_t < intro_hud_t ? 40 : intro_t < intro_hud_t + INTRO_TEXT ? 41 : 0;
        if (fade > 0 && (fade -= 1.0f / 15.0f) < 0) fade = 0;      /* the original is at full brightness here */
        /* The enemies run from the end of the intro flag, 178 frames before the clock and the player's control:
           measured in the original's stage 4, where the nest 340 units from the start (first timer 300 frames,
           caterpillar speed 6) reaches the standing player 159 frames after the clock starts; with the enemies
           held until the clock the port's first hit came at 337. */
        if (intro_t >= intro_hud_t && !no_enemy && room == 0) {
            pl[0].inv = pl[1].inv = 2;                              /* nobody is hurt before the clock starts */
            enemies_update();
        }
        if (intro_t >= intro_hud_t + 178) { intro_t = 0; pl[0].inv = pl[1].inv = 120; }
        vfx_update();
        return;
    }
    if (pause_update()) return;                     /* Start: the pause menu */
    {   /* AS_P2OUT=<frame>: a test - player 2 is out of lives from that frame (to see what the other player's game shows) */
        static int p2out = -2;
        if (p2out == -2) p2out = getenv("AS_P2OUT") ? atoi(getenv("AS_P2OUT")) : -1;
        if (frame_no == p2out && pl[1].active) { pl[1].lives = 0; pl[1].hp = 0; pl[1].flags |= PF_OUT | PF_HIDDEN; }
    }
    doors_update();
    doors_collision();
    for (i = 0; i < 2; i++) { player_update(i); options_update(i); flame_sound(i); }
    shots_update();
    if (!no_enemy) enemies_update();
    if (room == 1 && !no_enemy) boss_update();
    items_update();
    rules_update();
    msg_update();
    for (i = 0; i < MAXFX; i++)
        if (fx[i].life > 0) {
            fx[i].life -= 1;
            fx[i].pos[0] += fx[i].vel[0]; fx[i].pos[1] += fx[i].vel[1]; fx[i].pos[2] += fx[i].vel[2];
            if (fx[i].kind == 0) fx[i].vel[1] -= 0.4f;
        }
    vfx_update();
    for (i = 0; i < MAXPOP; i++) if (popup[i].t > 0) popup[i].t -= 1;
    if (white_a > 0 && (white_a -= white_step) < 0) white_a = 0;
    if (map_t > 0) map_t -= 1;
}

int main(int argc, char **argv)
{
    const char *e, *shot_prefix = getenv("AS_SHOT"), *shot_at = getenv("AS_SHOTAT");
    int vsync = (e = getenv("AS_VSYNC")) ? atoi(e) : 1, realtime = getenv("AS_REALTIME") != NULL;
    double limit = (e = getenv("AS_SECS")) ? atof(e) : 86400.0;
    double t0, tprev, tlast, worst = 0, quit_hold = 0, acc = 0;
    int frame = 0, running = 1, mh = 0, lastn = 0, i, next_shot = shot_at ? atoi(shot_at) : -1;
    char name[64];
    SDL_Window *win;
    SDL_GLContext gl;

    if (argc < 2) die("usage: as_view <data folder> [stage]   (see the top of as_view.c)");
    datadir = argv[1];
    stage = argc > 2 ? atoi(argv[2]) : (e = getenv("AS_STAGE")) ? atoi(e) : 0;
    if ((e = getenv("AS_W"))) W = atoi(e);
    if ((e = getenv("AS_H"))) H = atoi(e);
    if ((e = getenv("AS_DIFF"))) difficulty = atoi(e) & 3;
    mips = getenv("AS_NOMIPS") == NULL;
    god = getenv("AS_GOD") != NULL;
    no_enemy = getenv("AS_NOENEMY") != NULL;
    script = getenv("AS_SCRIPT");
    script2 = getenv("AS_SCRIPT2");
    if ((e = getenv("AS_CULL"))) cull_models = atoi(e);
    if ((e = getenv("AS_DMG"))) dmg_scale = (float)atof(e);
    setvbuf(stdout, NULL, _IOLBF, 0);
#if defined(__arm__) && defined(__VFP_FP__)
    {   /* tiny (denormal) numbers in the models' weights and matrices make the ARM's floating point trap into the
         * kernel for every operation; with "flush to zero" and "default NaN" they are plain zeros */
        unsigned fpscr;
        __asm__ volatile("vmrs %0, fpscr" : "=r"(fpscr));
        fpscr |= (1u << 24) | (1u << 25);
        __asm__ volatile("vmsr fpscr, %0" : : "r"(fpscr));
    }
#endif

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

    m_player[0] = load_model("p1.bin", 1);
    m_player[1] = load_model("p2.bin", 1);
    for (i = 0; i < 7; i++) { snprintf(name, sizeof name, "wep%d.bin", i); m_weapon[i] = load_model(name, 0); }
    for (i = 0; i < 9; i++) { snprintf(name, sizeof name, "item%02d.bin", i < 8 ? i : 50); m_item[i] = load_model(name, 0); }
    for (i = 0; i < 6; i++) { snprintf(name, sizeof name, "pris%d.bin", i); m_pris[i] = load_model(name, 0); }
    m_trap = load_model("trap.bin", 0);
    m_option = load_model("option.bin", 0);
    load_stage(stage);
    font_init();
    gfont_tex = getenv("AS_OWNFONT") ? 0 : load_image("font.bin", NULL, NULL);
    logo_tex = load_image("logo.bin", &logo_w, &logo_h);
    ui_tex = load_image("ui.bin", &ui_w, &ui_h);
    uib_tex = load_image("ui_b.bin", NULL, NULL);    /* UI_001B: the large messages */
    uic_tex = load_image("ui_c.bin", NULL, NULL);    /* UI_002: the rank letters */
    loading_tex = load_image("loading.bin", NULL, NULL);     /* the NOW LOADING strip (loading_screen) */
    no_loading = getenv("AS_NOLOADING") != NULL;
    the_win = win; the_mh = mh;
    no_morph = getenv("AS_NOMORPH") != NULL;
    morph_log = getenv("AS_MORPHLOG") != NULL;
    grab_test = getenv("AS_GRABTEST") != NULL;
    mem_log = getenv("AS_MEMLOG") != NULL;
    auto_on = getenv("AS_AUTOPILOT") != NULL;
    auto_dodge = getenv("AS_AUTODODGE") ? atoi(getenv("AS_AUTODODGE")) : 0;      /* 1 the dodge (as_auto.h), 2 the plain circling */
    no_timer = getenv("AS_NOTIMER") != NULL;
    if (getenv("AS_FOV")) game_fov = fov_half_deg = (float)atof(getenv("AS_FOV"));
    if (getenv("AS_UVRATE")) matfx_rate = (float)atof(getenv("AS_UVRATE"));
    if (getenv("AS_SEED")) rng = (uint32_t)strtoul(getenv("AS_SEED"), NULL, 0);     /* a test: another run of the chance numbers */
    if (getenv("AS_DECALS")) { decal_max = atoi(getenv("AS_DECALS")); if (decal_max > MAXDECAL) decal_max = MAXDECAL; }
    if (getenv("AS_CHAR")) p1_char = atoi(getenv("AS_CHAR")) & 1;
#ifdef MISTER_PINEDRA
    vfx_light_blast = getenv("AS_FULLBLAST") == NULL;
    /* the death demos are lighter again (as_vfx.h); AS_FULLFX=1: every effect as the PC build draws it, for a
       comparison (all the particle slots too); AS_FULLFX=2: the level before, "light blast" alone */
    vfx_light_fx = vfx_light_blast;
    if (getenv("AS_FULLFX")) {
        vfx_light_fx = 0;
        if (atoi(getenv("AS_FULLFX")) != 2) { vfx_light_blast = 0; vp_max = MAXVP; }
    }
#else
    vfx_light_blast = getenv("AS_LIGHTBLAST") != NULL;
    if (getenv("AS_LIGHTFX")) vfx_light_blast = vfx_light_fx = 1;      /* a test: what the MiSTer build draws */
#endif
    vfx_fillstat = getenv("AS_FILLSTAT") != NULL;
    ds_on = getenv("AS_DRAWSTAT") ? atoi(getenv("AS_DRAWSTAT")) : 0;
    spike_ms = getenv("AS_SPIKELOG") ? atoi(getenv("AS_SPIKELOG")) : 0;
    if (spike_ms == 1) spike_ms = 30;
    if ((ds_on || spike_ms) && !vfx_fillstat) vfx_fillstat = 2;      /* the effects' areas are counted, not printed frame by frame */
    ds_skip = getenv("AS_DRAWSKIP") ? atoi(getenv("AS_DRAWSKIP")) : 0;
    fx_skip = getenv("AS_FXSKIP") ? atoi(getenv("AS_FXSKIP")) : 0;
    /* AS_EXPDEPTH=1 or 2 (a test): the explosion's sprite buffers drawn in their order with depth writes (as_vfx.h).
       Tried against the original's escape pictures and refuted: the ball goes dark and torn (mean red 74 against 148). */
    vfx_exp_depth = vfx_light_blast ? 0 : getenv("AS_EXPDEPTH") ? atoi(getenv("AS_EXPDEPTH")) : 1;
    se_log = getenv("AS_SELOG") ? atoi(getenv("AS_SELOG")) : 0;
    pad_log = getenv("AS_PADLOG") ? (atoi(getenv("AS_PADLOG")) > 1 ? atoi(getenv("AS_PADLOG")) : 1) : 0;      /* 2: both pads' words too (read_pads) */
#ifdef MISTER_PINEDRA
    if (pad_log) {                                  /* once at the start: what count_gamepads() finds (every input device by name, and whether it counts) */
        padlog_now = 1;
        (void)count_gamepads();
        padlog_now = 0;
        fflush(stderr);
    }
#endif
    tele_on = getenv("AS_TELE") != NULL;
    if (getenv("AS_SEVOL")) se_vol = atoi(getenv("AS_SEVOL"));
    if (getenv("AS_MUSVOL")) music_vol = atoi(getenv("AS_MUSVOL"));
    old_hud = getenv("AS_OLDHUD") != NULL;
    no_demo = getenv("AS_NODEMO") || (getenv("AS_SCRIPT") && !getenv("AS_DEMO"));    /* scripted tests count frames */
    fx_tex = getenv("AS_NOFX") ? 0 : load_image("fx.bin", NULL, NULL);
    if (fx_tex) {                                   /* the game's soft glow instead of the port's own */
        GLuint g = load_image("glow.bin", NULL, NULL);
        if (g) {
            glow_tex = g;
            glBindTexture(GL_TEXTURE_2D, glow_tex);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
        }
    }
    {
        menu_load();                                /* as_menu.h: the ranking (hiscore.txt) and the title's pictures */
    }
    sound_init();
    printf("as_view: %u scene textures, %u meshes, %u wall and %u floor triangles; all loaded in %.2f s, GL error %04x\n",
        ntex, nmesh, nwall, nfloor, seconds() - t0, (unsigned)glGetError());

    glViewport(0, 0, W, H);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDisable(GL_CULL_FACE);
    glDisable(GL_LIGHTING);
    glEnable(GL_TEXTURE_2D);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    projection();
    stage_reset(0);
    if (getenv("AS_2P")) {                          /* a test: player 2 in the game from the start, 135 to player 1's right as the game places him */
        float p1[3] = { pl[0].pos[0] + 135, 0, pl[0].pos[2] };
        player_spawn(&pl[1], p1);
    }
    for (menu_nstage = 1; menu_nstage < 8; menu_nstage++) {      /* the stages there is data for */
        if (!data_exists("stage%02d.bin", menu_nstage) && !data_exists("bstage%02d.bin", menu_nstage)) break;
    }
    menu_stage = stage;
    if (!script && !shot_prefix && !getenv("AS_NOTITLE") && !getenv("AS_BOSS")) { gstate = GS_TITLE; gstate_t = 0; }
    if (getenv("AS_SA")) mmode = 1;             /* a test: the game started without the menu is a STAGE ATTACK */
    if (getenv("AS_TITLE")) { gstate = GS_TITLE; gstate_t = 0; }
    if (gstate == GS_TITLE) {
        menu_enter();
        /* the program starts with the save panel on black (as_save.h: loading, or the question when there is no
           save yet), then the opening story, as the original does after its logos (not in a scripted test, unless
           AS_INTRO asks for it; AS_NOINTRO leaves it out); the title's music from then */
        sv_intro = (!script || getenv("AS_INTRO")) && !getenv("AS_NOINTRO");
        sv_begin(SVK_BOOT);
    }
    if ((e = getenv("AS_FLOORMAP"))) {              /* a test: the floor around x,z as text ('#' floor, '.' none), 10 units a cell */
        float cx = 0, cz = 0, st = 10;
        int ix, iz;
        sscanf(e, "%f,%f,%f", &cx, &cz, &st);      /* x, z and the cell size (10 if left out) */
        for (iz = -30; iz <= 30; iz++) {
            char line[96];
            for (ix = -45; ix <= 45; ix++) { float q[3] = { cx + (float)ix * st, 100, cz + (float)iz * st }; line[ix + 45] = over_floor(q) ? '#' : '.'; }
            line[91] = 0;
            printf("floor z %7.1f  %s\n", cz + (float)iz * st, line);
        }
        return 0;
    }
    if (getenv("AS_LOADTEST")) {                    /* a test: every stage and its boss room in turn, twice; memory printed */
        int round, st;
        mem_log = 1;
        for (round = 0; round < 2; round++)
            for (st = 0; st < 7; st++) {
                load_stage(st);
                stage_reset(0);
                if (have_boss_room && !boss_only) enter_boss_room();
                demo = 0;
            }
        return 0;
    }
    if ((e = getenv("AS_SCENE"))) { sc_stage = stage; sc_keep = 0; sc_two = 0; scene_begin(atoi(e), stage); }   /* a test: scene 4 to 8 */
    else if (gstate == GS_PLAY && !getenv("AS_BOSS")) demo_start(boss_only ? 2 : 1);
    if (getenv("AS_BOSS") && have_boss_room) {     /* a test: straight into the boss room */
        for (i = 0; i < 2; i++) if (pl[i].active) pl[i].flags |= PF_EXITED | PF_HIDDEN;
        enter_boss_room();
    }

    t0 = tprev = tlast = seconds();
    while (running) {
        SDL_Event ev;
        double now = seconds(), sp_t[4], sp_swap0;
        unsigned long long sp_tris, sp_calls, sp_begins;
        float cam[3], look_at[3];
        int steps;
        while (SDL_PollEvent(&ev))
            if (ev.type == SDL_QUIT || (ev.type == SDL_KEYDOWN && ev.key.keysym.sym == SDLK_ESCAPE)) running = 0;

        /* logic runs in steps of 1/60 s; a slow frame runs several (at most 4) */
        acc += (now - tprev) * 60.0;
        tprev = now;
        /* (a test run with pictures steps once a drawn frame, as fast as it draws; AS_REALTIME=1 keeps the clock's
           pace there too: the sound written to a file by the mix test then has the game's own timing) */
        steps = shot_prefix && !realtime ? 1 : (int)acc;
        if (steps < 1) steps = vsync ? 1 : 0;
        if (steps > 4) steps = 4;
        acc -= steps;
        if (acc < 0 || acc > 4) acc = 0;
        sp_tris = tris_drawn; sp_calls = batches_drawn; sp_begins = begins_drawn; sp_t[0] = seconds();
        t_logic -= seconds();
        for (i = 0; i < steps; i++) {
            read_pads(mh);
            if (pad[0].start && pad[0].select) {
                if (quit_hold == 0) quit_hold = seconds();
                else if (seconds() - quit_hold > 2) running = 0;
            } else quit_hold = 0;
            logic_step();
            if (tele_on) {      /* AS_TELE: one line whenever player 1's lives or hit points change (as as-compare/tele.py prints for the original) */
                static int tl = -1, th = -1, tk = -1, tn, td = -1, tg = -1;
                {
                    static int cam_every = -1;      /* AS_CAMLOG=n: also the game camera's distance every n frames */
                    if (cam_every < 0) cam_every = getenv("AS_CAMLOG") ? atoi(getenv("AS_CAMLOG")) : 0;
                    if (cam_every > 0 && frame_no % cam_every == 0 && !demo)
                        printf("as_view: tele cam frame %d distance %.0f room %d\n", frame_no, cam_dist, room);
                }
                if (pl[0].lives != tl || (int)pl[0].hp != th || pl[0].kills != tk || demo != td || gstate != tg || ++tn >= 300) {
                    tl = pl[0].lives; th = (int)pl[0].hp; tk = pl[0].kills; tn = 0; td = demo; tg = gstate;
                    printf("as_view: tele frame %d timer %.1f lives %d hp %.1f pos %.1f %.1f %.1f speed %.2f kills %d score %d state %d demo %d\n",
                        frame_no, time_left, pl[0].lives, pl[0].hp, pl[0].pos[0], pl[0].pos[1], pl[0].pos[2], pl[0].speed, pl[0].kills, pl[0].score, gstate, demo);
                }
            }
            if (pad_log && frame_no % 30 == 0)      /* AS_PADLOG: the pad as the game sees it, twice a second */
                printf("as_view: pad 1: move %.2f %.2f fire %.2f %.2f a%d b%d r%d start%d; state %d demo %d, facing %.0f, hp %.0f score %d, %d shots\n",
                    pad[0].mx, pad[0].mz, pad[0].fx, pad[0].fz, pad[0].a, pad[0].b, pad[0].r, pad[0].start, gstate, demo, pl[0].yaw, pl[0].hp,
                    pl[0].score, shots_alive());
        }
        t_logic += seconds();
#ifdef MISTER_PINEDRA
        if (mh && !MH_CheckAlive()) running = 0;
        if (mh) {                                   /* the pad's motors, while something asked for them */
            static int was;
            int rs = rumble_t > 0 ? rumble_s : 0;
            if (rs || was) MH_Rumble(rs, rs / 2);
            was = rs;
        }
#endif
        camera_update(cam, look_at);
        if (demo) demo_view(cam, look_at);
        music_pump();

        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        /* under a demo's bars nothing needs drawing: the 3D view is cut to the band between them */
        if (demo && demo != 8 && !getenv("AS_NOSCISSOR")) { glEnable(GL_SCISSOR_TEST); glScissor(0, H * 68 / 480, W, H - 2 * (H * 68 / 480)); }      /* the bars are 64 of the game's 448 lines: 68.6 of 480 (measured in the original's pictures: 68) */
        look(cam, look_at);
        sp_t[1] = seconds();
        draw_world();
        glDisable(GL_SCISSOR_TEST);
        if (grab_request) grab_frame();
        sp_t[2] = seconds();
        ds_set(DS_HUD);
        if (!DS_SKIP(DS_HUD)) draw_hud();
        if (ds_on || spike_ms) {
            int q;
            cnt_particles = cnt_decals = cnt_shots = 0;
            for (q = 0; q < vp_max; q++) cnt_particles += vp[q].on != 0;
            for (q = 0; q < MAXDECAL; q++) cnt_decals += decal[q].alpha > 0;
            for (q = 0; q < MAXSHOT; q++) cnt_shots += shot[q].state != 0;
        }
        ds_frame(frame_no);
        sp_t[3] = seconds();
        if (grab_late) { grab_frame(); grab_late = 0; }
        if (shot_prefix && frame_no == next_shot) {
            glFinish();
            write_ppm(shot_prefix, frame_no);
            shot_at = strchr(shot_at, ',');
            next_shot = shot_at ? atoi(++shot_at) : -1;
        }
#ifdef MISTER_PINEDRA
        if (mh) MH_PndOverlay(W, H);
#endif
        sp_swap0 = seconds();
        t_swap -= seconds();
        SDL_GL_SwapWindow(win);
        t_swap += seconds();
        frame++;
        if (spike_ms) {                             /* AS_SPIKELOG: a slow frame's times and what it held */
            double end = seconds(), ms = (end - now) * 1000.0;
            if (ms > spike_ms && frame > 1)
                printf("as_view: spike frame %d (drawn %d): %.1f ms = logic %.1f (%d steps; autopilot %.1f) + world %.1f + hud %.1f + shot/overlay %.1f + swap %.1f; "
                    "%d particles, %d floor marks, %d shots, %d enemies; %llu draw calls + %llu glBegin groups, %llu triangles; effects %d quads, "
                    "%.2f + %.2f + %.2f screens (marks, blended, added); %d files opened, %d textures uploaded, %d models loaded; stage %d room %d state %d demo %d\n",
                    frame_no, frame, ms, (sp_t[1] - sp_t[0]) * 1000.0, steps, spike_t_auto * 1000.0, (sp_t[2] - sp_t[1]) * 1000.0, (sp_t[3] - sp_t[2]) * 1000.0,
                    (sp_swap0 - sp_t[3]) * 1000.0, (end - sp_swap0) * 1000.0, cnt_particles, cnt_decals, cnt_shots, enemies_alive(),
                    batches_drawn - sp_calls, begins_drawn - sp_begins, tris_drawn - sp_tris, fx_quads_last, fx_fill_last[0], fx_fill_last[1], fx_fill_last[2],
                    spike_files, spike_uploads, spike_models, stage + 1, room, gstate, demo);
        }
        spike_files = spike_uploads = spike_models = 0; spike_t_auto = 0;

        now = seconds();
        if (now - tprev > worst && frame > 1) worst = now - tprev;
        if (now - tlast >= 2.0) {
            printf("as_view: %.2f ms/frame (%.1f fps), worst %.1f ms; frame %d p1 at %.0f %.0f hp %.0f score %d, %d enemies\n",
                (now - tlast) * 1000.0 / (frame - lastn), (frame - lastn) / (now - tlast), worst * 1000.0, frame_no,
                pl[0].pos[0], pl[0].pos[2], pl[0].hp, pl[0].score, enemies_alive());
            printf("as_view: per frame ms: logic %.2f, scene %.2f, pose %.2f, models %.2f, swap %.2f\n", t_logic * 1000 / (frame - lastn),
                t_scene * 1000 / (frame - lastn), t_pose * 1000 / (frame - lastn), t_draw * 1000 / (frame - lastn), t_swap * 1000 / (frame - lastn));
            if (auto_on) printf("as_view: per frame ms: of the logic, the autopilot (a test tool, AS_AUTOPILOT) takes %.2f\n", t_auto * 1000 / (frame - lastn));
            t_auto = 0;
            printf("as_view: per frame: %u poses, %u skinned (%u vertices), %u keys looked through\n", n_pose / (unsigned)(frame - lastn),
                n_skin / (unsigned)(frame - lastn), n_skin_verts / (unsigned)(frame - lastn), n_keys / (unsigned)(frame - lastn));
            n_pose = n_skin = n_skin_verts = n_keys = 0;
            t_logic = t_scene = t_pose = t_draw = t_swap = 0;
            tlast = now; lastn = frame; worst = 0;
        }
        if (now - t0 >= limit || (shot_prefix && next_shot < 0 && !script)) running = 0;
    }
    glFinish();
    {
        double secs = seconds() - t0;
        morph_report();
        se_report();
        printf("%dx%d  %d frames in %.2f s  = %.1f fps  (%.2f ms/frame)  avg %.0f triangles in %.0f draw calls per frame, GL error %04x\n",
            W, H, frame, secs, frame / secs, secs * 1000.0 / frame, (double)tris_drawn / frame,
            (double)batches_drawn / frame, (unsigned)glGetError());
        matfx_report(frame);
    }
    if (audio_dev) SDL_CloseAudioDevice(audio_dev);
    SDL_GL_DeleteContext(gl);
    SDL_DestroyWindow(win);
    SDL_Quit();
#ifdef MISTER_PINEDRA
    if (mh) MH_Close();
#endif
    return 0;
}
