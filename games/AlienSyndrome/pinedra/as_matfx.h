/* as_matfx.h: the models' material effects (RenderWare's MatFX), part of as_view.c.
 *
 * The game's enemies, players, items and ships are not drawn with their texture alone: a material can have
 *   - an environment map: a small picture of highlights, looked up with the normal as the camera sees it and
 *     added to the first pass, times the first pass's vertex color and a coefficient (the players' armor, the
 *     bosses, the stage 3 and 6 enemies);
 *   - a second texture drawn over the first with a blend (always one + one in this game: added), with its own
 *     texture coordinates that move by a RenderWare UV animation (the slimes' mottled glow, the items' shine);
 *   - a UV animation of the base texture alone (the stage 2 boss's body, the stage 3 boss's).
 * build-tools/rwchar.py writes them after the model as the part "MFX1" (its layout is in a comment there); a
 * model file without the part is drawn as before.
 *
 * Each effect run is a second pass over its triangles: additive, depth test "equal", no depth write. The
 * coordinates of the pass are worked out on the processor (no texture matrix, no texture generation), only for
 * the vertices the run uses.
 *
 * AS_NOMATFX=1 turns all of it off (the part is not even loaded). AS_MATFXLEQ=1 draws the passes with the depth
 * test "less or equal" in place of "equal" (for a GL whose two passes do not come out at the same depth).
 * On the MiSTer the passes are left out in the boss rooms of stages 1, 3 and 5 (matfx_room_off() below, with the
 * measurements); AS_MATFXALL=1 draws them there too.
 * The triangles the passes add are counted in the program's totals, and apart in its last line.
 */

enum { FX_ENV = 2, FX_DUAL = 4, FX_UV = 5 };

typedef struct { float t, su, sv, mu, mv; } FxKey;          /* u' = u * su + mu, v' = v * sv + mv at time t */
typedef struct {
    uint32_t kind; int32_t tex; float coef; uint32_t src, dst, uvset; float dur; uint32_t nkb, nkf, pad;
    FxKey *kb, *kf;             /* the base texture's keys, the effect texture's keys */
} FxEffect;
typedef struct { uint32_t first, count, fx; uint32_t *vert, nvert; } FxRun;   /* triangles first .. first + count - 1; the vertices they use */
typedef struct MatFx {
    uint32_t ntex, nfx, nrun, flags;
    uint32_t natom;             /* how many atomics the game renders for the model: its animations' steps a frame */
    GLuint *tex;
    FxEffect *fx;
    FxRun *run;
    float *normal;              /* per vertex, in the model's bind pose (flag 1) */
    float *uv2;                 /* per vertex: the second set of texture coordinates (flag 2) */
    float *uv;                  /* per vertex: the coordinates of the pass being drawn */
    uint8_t *col;               /* per vertex: the colors of an environment pass whose coefficient is not 1 */
} MatFx;

static int matfx_state = -1;                    /* 1 on, 0 off (AS_NOMATFX) */
static int matfx_leq;                           /* AS_MATFXLEQ */
static int matfx_envhalf;                       /* AS_ENVHALF: the environment pass at the old fitted half strength */
static unsigned long long matfx_tris;           /* triangles drawn by the effect passes */
static unsigned long long matfx_all0, matfx_fx0, matfx_peak_all, matfx_peak_fx;     /* for the busiest frame */
static int matfx_frame = -1, matfx_peak_frame;
static int frame_no, stage, room;               /* as_view.c's: the logic frame, the stage, 1 in its boss room */
static float rgt[3], up[3];                     /* as_view.c's camera: right and up in the world */

static int matfx_on(void)
{
    if (matfx_state < 0) { matfx_state = getenv("AS_NOMATFX") == NULL; matfx_leq = getenv("AS_MATFXLEQ") != NULL; matfx_envhalf = getenv("AS_ENVHALF") != NULL; }
    return matfx_state;
}

/* Boss rooms whose picture is already at the MiSTer GPU's limit (about 19,000 triangles a frame for 56 fps) are
 * drawn without the second passes there; the table is filled from measurements (docs). The PC build draws all. */
static int matfx_room_off(void)
{
#ifdef MISTER_PINEDRA
    /* measured on the PC build, 1800 frames in each room with effects on, the player standing still: triangles
     * per frame on average / in the busiest frame (and the second passes' share of each):
     *   boss 1  24036 / 29893  (8100 / 10155)     boss 2  13427 / 15174  (4054 / 4366)
     *   boss 3  15167 / 20563  (4876 /  6967)     boss 4  11389 / 13337  (1981 / 2343)
     *   boss 5  13060 / 24868  (1339 /  3351)     boss 6  11713 / 16079  (1058 / 1321)
     *   boss 7  14784 / 16632  (3966 /  4361)
     * off where the busiest frame is over 19,000: bosses 1, 3 and 5. AS_MATFXALL=1 draws them there too.
     * Boss 7 as well (Jess, 2026-12-22): on the SS1 its fight ran 48 to 49 frames a second with them and 58.7
     * without (tools/MiSTer_Tools/tools/perf/PERF.md). */
    static const unsigned char boss_off[7] = { 1, 0, 1, 0, 1, 0, 1 };
    static int all = -1;
    if (all < 0) all = getenv("AS_MATFXALL") != NULL;
    if (!all && room == 1 && stage >= 0 && stage < 7 && boss_off[stage]) return 1;
#endif
    return 0;
}

/* Reads the "MFX1" part of a model file, if it is next. magic holds the last four bytes load_model() read: the
 * morph part's name (then this part's name is still to be read) or already this part's. */
static MatFx *matfx_load(FILE *f, char *magic, uint32_t nv, uint32_t nt, const uint16_t *idx, int mip)
{
    MatFx *x;
    uint32_t i, k, hd[4];
    if (!matfx_on()) return NULL;
    if (!memcmp(magic, "MRP2", 4) && fread(magic, 1, 4, f) != 4) return NULL;
    if (memcmp(magic, "MFX1", 4)) return NULL;
    x = calloc(1, sizeof *x);
    RD(hd, 16, f);
    x->ntex = hd[0]; x->nfx = hd[1]; x->nrun = hd[2]; x->flags = hd[3];
    x->natom = (hd[3] >> 8) & 255; if (!x->natom) x->natom = 1;
    x->tex = calloc(x->ntex ? x->ntex : 1, sizeof(GLuint));
    glGenTextures((GLsizei)x->ntex, x->tex);
    for (i = 0; i < x->ntex; i++) {
        uint32_t th[3];
        uint8_t *px;
        RD(th, 12, f);
        px = malloc(th[0] * th[1] * 4);
        RD(px, th[0] * th[1] * 4, f);
        glBindTexture(GL_TEXTURE_2D, x->tex[i]);
        upload(px, th[0], th[1], mip);
        free(px);
    }
    x->fx = calloc(x->nfx ? x->nfx : 1, sizeof *x->fx);
    for (i = 0; i < x->nfx; i++) {
        FxEffect *e = &x->fx[i];
        RD(e, 40, f);
        if (e->tex >= (int32_t)x->ntex) die("bad effect texture");
        e->kb = malloc((e->nkb ? e->nkb : 1) * sizeof(FxKey)); e->kf = malloc((e->nkf ? e->nkf : 1) * sizeof(FxKey));
        RD(e->kb, e->nkb * sizeof(FxKey), f); RD(e->kf, e->nkf * sizeof(FxKey), f);
    }
    x->run = calloc(x->nrun ? x->nrun : 1, sizeof *x->run);
    for (i = 0; i < x->nrun; i++) {
        FxRun *r = &x->run[i];
        uint8_t *seen;
        RD(r, 12, f);
        if (r->fx >= x->nfx || r->first > nt || r->count > nt - r->first) die("bad effect run");
        seen = calloc(nv ? nv : 1, 1);
        r->vert = malloc((r->count + 1) * 3 * sizeof(uint32_t));
        for (k = r->first * 3; k < (r->first + r->count) * 3; k++)
            if (idx[k] < nv && !seen[idx[k]]) { seen[idx[k]] = 1; r->vert[r->nvert++] = idx[k]; }
        free(seen);
    }
    if (x->flags & 1) { x->normal = malloc(nv * 12); RD(x->normal, nv * 12, f); }
    if (x->flags & 2) { x->uv2 = malloc(nv * 8); RD(x->uv2, nv * 8, f); }
    x->uv = calloc(nv ? nv : 1, 8);
    x->col = calloc(nv ? nv : 1, 4);
    return x;
}

static void matfx_free(MatFx *x)
{
    uint32_t i;
    if (!x) return;
    glDeleteTextures((GLsizei)x->ntex, x->tex);
    for (i = 0; i < x->nfx; i++) { free(x->fx[i].kb); free(x->fx[i].kf); }
    for (i = 0; i < x->nrun; i++) free(x->run[i].vert);
    free(x->tex); free(x->fx); free(x->run); free(x->normal); free(x->uv2); free(x->uv); free(x->col); free(x);
}

/* the keys' transform at time t (seconds; the animation repeats): o = scale u, scale v, move u, move v */
static void matfx_keys(const FxKey *k, uint32_t n, float dur, float t, float *o)
{
    uint32_t i;
    const FxKey *a, *b;
    float f = 0;
    if (dur > 0) t = fmodf(t, dur);
    for (i = 1; i < n; i++) if (k[i].t >= t) break;
    if (i >= n) a = b = &k[n - 1];
    else { a = &k[i - 1]; b = &k[i]; if (b->t > a->t) f = (t - a->t) / (b->t - a->t); }
    o[0] = a->su + (b->su - a->su) * f; o[1] = a->sv + (b->sv - a->sv) * f;
    o[2] = a->mu + (b->mu - a->mu) * f; o[3] = a->mv + (b->mv - a->mv) * f;
    o[2] -= floorf(o[2]); o[3] -= floorf(o[3]);            /* the textures repeat: keeps the numbers small */
}

/* Before the model's first pass: the base texture's coordinates of the runs whose base texture is animated. */
/* How fast the models' UV animations run, read from the game: a model instance is set up with a step of 0.5 frames =
 * 0.5 * 0.04167 s (0x14EE60, fields +0x11C / +0x120), and the instance's render callback (0x14FD60) sets every
 * animated material to the instance's time and then adds the step - once for every atomic of the model that is
 * rendered. So a model of one atomic gains 1/48 s a frame and a model of N atomics N/48 s (the model file's effect
 * part carries N). Measured in the running original too (the instances' time word read through memory): 1/48 s a
 * frame for two one-atomic models, 6/48 s for one of six atomics.
 * The stage 6 boss's sac (one atomic, a 4 s animation that zooms into its added green texture and back) is bright,
 * dark and bright again every 96 frames in the original (pictures o13ff_*): the texture is bright at both ends of the
 * zoom and darkest halfway, so a bright-dark cycle is 2 s of animation = 96 frames at 1/48. (An earlier pass took the
 * 96 frames for the whole 4 s and set 1/24: twice too fast.) AS_UVRATE=<per second> for tests. */
static float matfx_rate = 48.0f;
/* A demo's model runs its UV animation on the demo's clock: started at 0 with the scene and stepped by half a 24th of
 * a second a frame, like its skeleton and its camera (docs/logic_demos.md 2.5: the loader starts whatever the file
 * has, and 0x29F340 gives every layer the same step: layer 4 is this one), again once per rendered atomic.
 * demo_draw() sets the time (seconds); under 0 = the game's. */
static float matfx_time = -1.0f;
static void matfx_begin(const Model *c)
{
    const MatFx *x = c->fx;
    uint32_t i, k;
    float t = (matfx_time >= 0 ? matfx_time : (float)frame_no / matfx_rate) * (float)x->natom, m[4];
    for (i = 0; i < x->nrun; i++) {
        const FxRun *r = &x->run[i];
        const FxEffect *e = &x->fx[r->fx];
        if (!e->nkb) continue;
        matfx_keys(e->kb, e->nkb, e->dur, t, m);
        for (k = 0; k < r->nvert; k++) {
            uint32_t v = r->vert[k];
            c->out[v].u = c->v[v].u * m[0] + m[2]; c->out[v].v = c->v[v].v * m[1] + m[3];
        }
    }
}

static GLenum matfx_blend(uint32_t rw)          /* RenderWare's blend numbers */
{
    static const GLenum gl[12] = { GL_ONE, GL_ZERO, GL_ONE, GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA,
        GL_DST_ALPHA, GL_ONE_MINUS_DST_ALPHA, GL_DST_COLOR, GL_ONE_MINUS_DST_COLOR, GL_SRC_ALPHA_SATURATE };
    return rw < 12 ? gl[rw] : GL_ONE;
}

/* (The stage 6 boss's sac shows its base texture alone in the entry demo: that demo model's atomic is skinned with a
 * right-to-render of the plain skin pipeline, which draws no effect pass at all. build-tools/rwchar.py leaves the
 * effects of such atomics out of the model file; the fitted strength 0.05 that stood here is gone.) */

/* After the model's first pass, inside draw_model() (the model's matrix and vertex arrays are set): the second
 * passes. Leaves the GL state as draw_model() had it. */
static void matfx_draw(const Model *c)
{
    const MatFx *x = c->fx;
    uint32_t i, k, drawn = 0;
    int colptr = 0;
    float t = (matfx_time >= 0 ? matfx_time : (float)frame_no / matfx_rate) * (float)x->natom;
    if (matfx_room_off()) return;
    if (frame_no != matfx_frame) {              /* the busiest frame so far (from one frame's first pass here to the next's) */
        unsigned long long all = tris_drawn - matfx_all0, fx = matfx_tris - matfx_fx0;
        if (matfx_frame >= 0 && all > matfx_peak_all) { matfx_peak_all = all; matfx_peak_fx = fx; matfx_peak_frame = matfx_frame; }
        matfx_frame = frame_no; matfx_all0 = tris_drawn; matfx_fx0 = matfx_tris;
    }
    for (i = 0; i < x->nrun; i++) {
        const FxRun *r = &x->run[i];
        const FxEffect *e = &x->fx[r->fx];
        if (e->kind != FX_ENV && e->kind != FX_DUAL) continue;
        if (e->tex < 0 || !r->count) continue;
        if (ds_on || ds_skip) { int cat = ds_boss ? DS_BOSSFX : DS_MODELFX; if (DS_SKIP(cat)) continue; ds_set(cat); }
        if (!drawn++) {
            glEnable(GL_BLEND);
            glDepthMask(GL_FALSE);
            if (!matfx_leq) glDepthFunc(GL_EQUAL);
            glDisable(GL_ALPHA_TEST);
            glEnable(GL_TEXTURE_2D);
            glTexCoordPointer(2, GL_FLOAT, 0, x->uv);
        }
        if (e->kind == FX_ENV) {
            /* the normal as the camera sees it: through the vertex's first bone, the model's root, then onto the
             * camera's right and up; one pair of rows per bone, made when first needed */
            static float rows[256][6];
            static unsigned char have[256];
            const float *root = c->root;
            if (!x->normal) continue;
            memset(have, 0, c->nb < 256 ? c->nb : 256);
            for (k = 0; k < r->nvert; k++) {
                uint32_t v = r->vert[k];
                const float *n = &x->normal[v * 3], *q;
                unsigned b = c->v[v].bone[0];
                if (b >= c->nb) b = 0;
                if (!have[b]) {
                    const float *s = c->skin[b];
                    float w[9], l;
                    int a, j;
                    for (a = 0; a < 3; a++)
                        for (j = 0; j < 3; j++) w[a * 3 + j] = s[a * 3] * root[j] + s[a * 3 + 1] * root[3 + j] + s[a * 3 + 2] * root[6 + j];
                    l = sqrtf(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]);
                    l = l > 1e-9f ? 0.5f / l : 0.5f;
                    for (a = 0; a < 3; a++) {
                        rows[b][a] = (w[a * 3] * rgt[0] + w[a * 3 + 1] * rgt[1] + w[a * 3 + 2] * rgt[2]) * l;
                        rows[b][3 + a] = -(w[a * 3] * up[0] + w[a * 3 + 1] * up[1] + w[a * 3 + 2] * up[2]) * l;
                    }
                    have[b] = 1;
                }
                q = rows[b];
                x->uv[v * 2] = 0.5f + n[0] * q[0] + n[1] * q[1] + n[2] * q[2];
                x->uv[v * 2 + 1] = 0.5f + n[0] * q[3] + n[1] * q[4] + n[2] * q[5];
            }
            /* The pass's vertex color, read from the game's PS2 MatFX code: the VU1 program takes the color the first
               pass left in the vertex buffer (the lit, prelit color), multiplies it by the coefficient (the w of the
               matrix's third row), clamps at 255 and draws the map with it (0x303938 LQ.w, 0x303960 MUL, MINI 255,
               FTOI0); the bridge sets ALPHA_2 = 0x8000000068: source times 1 plus destination (0x1C49E8; with
               "frame buffer alpha" 0x58: source times destination alpha, used by no model here). So the map is
               added times the same vertex colors as the first pass, times the coefficient. The half coefficient
               that stood here was fitted to the stage 1 boss's demo, whose prelit colors are about half bright
               (mean 164 of 255). AS_ENVHALF=1 draws the old way (for pictures of the difference). */
            if (matfx_envhalf) {
                glDisableClientState(GL_COLOR_ARRAY);
                glColor4f(e->coef * 0.5f, e->coef * 0.5f, e->coef * 0.5f, 1.0f);
            } else if (e->coef > 0.999f && e->coef < 1.001f) {
                glEnableClientState(GL_COLOR_ARRAY);
            } else {
                for (k = 0; k < r->nvert; k++) {
                    uint32_t v = r->vert[k];
                    int j;
                    for (j = 0; j < 3; j++) {
                        float q2 = (float)(&c->out[v].r)[j] * e->coef;
                        x->col[v * 4 + j] = (uint8_t)(q2 > 255.0f ? 255.0f : q2);
                    }
                    x->col[v * 4 + 3] = 255;
                }
                glEnableClientState(GL_COLOR_ARRAY);
                glColorPointer(4, GL_UNSIGNED_BYTE, 0, x->col);
                colptr = 1;
            }
            glBlendFunc(GL_ONE, GL_ONE);
        } else {
            float m[4] = { 1, 1, 0, 0 };
            if (e->nkf) matfx_keys(e->kf, e->nkf, e->dur, t, m);
            for (k = 0; k < r->nvert; k++) {
                uint32_t v = r->vert[k];
                float u0 = (e->uvset && x->uv2) ? x->uv2[v * 2] : c->v[v].u, v0 = (e->uvset && x->uv2) ? x->uv2[v * 2 + 1] : c->v[v].v;
                x->uv[v * 2] = u0 * m[0] + m[2]; x->uv[v * 2 + 1] = v0 * m[1] + m[3];
            }
            glEnableClientState(GL_COLOR_ARRAY);     /* times the vertex colors, as the first pass: measured against the original */
            glBlendFunc(matfx_blend(e->src), matfx_blend(e->dst));
        }
        glBindTexture(GL_TEXTURE_2D, x->tex[e->tex]);
        glDrawElements(GL_TRIANGLES, (GLsizei)(r->count * 3), GL_UNSIGNED_SHORT, c->idx + r->first * 3);
        if (ds_on > 1 && ds_nframes == 59)
            printf("as_view: drawcall (next: a second pass of kind %u, coefficient %.3f, blend %u + %u, texture %d)\n", e->kind, e->coef, e->src, e->dst, e->tex);
        if (ds_on) ds_elems(&c->out[0].x, sizeof(Vert), c->idx + r->first * 3, r->count * 3);
        if (colptr) { glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Vert), &c->out[0].r); colptr = 0; }
        tris_drawn += r->count; matfx_tris += r->count;
        batches_drawn++;
    }
    if (drawn) {
        glEnableClientState(GL_COLOR_ARRAY);
        glColor4ub(255, 255, 255, 255);
        glTexCoordPointer(2, GL_FLOAT, sizeof(Vert), &c->out[0].u);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDisable(GL_BLEND);
        glDepthFunc(GL_LEQUAL);
        glDepthMask(GL_TRUE);
    }
}

/* for the program's last line */
static void matfx_report(int frames)
{
    if (!matfx_on()) { printf("as_view: material effects off (AS_NOMATFX)\n"); return; }
    printf("as_view: material effects: avg %.0f of the triangles per frame are their second passes; the busiest frame with them (%d): %llu triangles, %llu of them second passes\n",
        (double)matfx_tris / (frames > 0 ? frames : 1), matfx_peak_frame, matfx_peak_all, matfx_peak_fx);
}
