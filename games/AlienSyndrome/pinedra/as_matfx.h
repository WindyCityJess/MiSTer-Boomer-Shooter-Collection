/* as_matfx.h: the models' material effects (RenderWare's MatFX), part of as_view.c.
 *
 * The game's enemies, players, items and ships are not drawn with their texture alone: a material can have
 *   - an environment map: a small picture of highlights, looked up with the normal as the camera sees it and
 *     added to the first pass, times a coefficient (the players' armor, the bosses, the stage 3 and 6 enemies);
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
    GLuint *tex;
    FxEffect *fx;
    FxRun *run;
    float *normal;              /* per vertex, in the model's bind pose (flag 1) */
    float *uv2;                 /* per vertex: the second set of texture coordinates (flag 2) */
    float *uv;                  /* per vertex: the coordinates of the pass being drawn */
} MatFx;

static int matfx_state = -1;                    /* 1 on, 0 off (AS_NOMATFX) */
static int matfx_leq;                           /* AS_MATFXLEQ */
static unsigned long long matfx_tris;           /* triangles drawn by the effect passes */
static unsigned long long matfx_all0, matfx_fx0, matfx_peak_all, matfx_peak_fx;     /* for the busiest frame */
static int matfx_frame = -1, matfx_peak_frame;
static int frame_no, stage, room;               /* as_view.c's: the logic frame, the stage, 1 in its boss room */
static float rgt[3], up[3];                     /* as_view.c's camera: right and up in the world */

static int matfx_on(void)
{
    if (matfx_state < 0) { matfx_state = getenv("AS_NOMATFX") == NULL; matfx_leq = getenv("AS_MATFXLEQ") != NULL; }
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
     * off where the busiest frame is over 19,000: bosses 1, 3 and 5. AS_MATFXALL=1 draws them there too. */
    static const unsigned char boss_off[7] = { 1, 0, 1, 0, 1, 0, 0 };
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
    return x;
}

static void matfx_free(MatFx *x)
{
    uint32_t i;
    if (!x) return;
    glDeleteTextures((GLsizei)x->ntex, x->tex);
    for (i = 0; i < x->nfx; i++) { free(x->fx[i].kb); free(x->fx[i].kf); }
    for (i = 0; i < x->nrun; i++) free(x->run[i].vert);
    free(x->tex); free(x->fx); free(x->run); free(x->normal); free(x->uv2); free(x->uv); free(x);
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
/* How fast the models' UV animations run: 1/24 s of animation a game frame. Measured on the stage 6 boss's sac,
 * whose added green texture has a black middle and a 4 s animation that zooms into it and back: in the original
 * the sac is bright, dark and bright again every 96 frames (pictures o13ff_0..225 every 15 frames, and o13ff_720
 * dark, _765 bright, _900 dark, all at the same phase of 96). The port ran them at 1/60 (240 frames a cycle), and
 * its notes called the sac "bright early in the fight, dark later, rule not found". AS_UVRATE=<per second> for tests. */
static float matfx_rate = 24.0f;
static void matfx_begin(const Model *c)
{
    const MatFx *x = c->fx;
    uint32_t i, k;
    float t = (float)frame_no / matfx_rate, m[4];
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

/* Sets the strength of a model's added second textures (1 = as the file says). Used for the green sac on the stage 6
 * boss's back: in the original it shows its base texture almost alone (mean green of the sac 54.7 in the entry
 * demo, 52.4 in the port without the pass, 127 with it at full strength); why the game's pass is so weak there
 * was not found (the slimes' pass, of the same kind, matches at full strength). */
static void matfx_dual_strength(Model *c, float s)
{
    uint32_t i;
    if (!c || !c->fx) return;
    for (i = 0; i < c->fx->nfx; i++) if (c->fx->fx[i].kind == FX_DUAL) c->fx->fx[i].coef = s;
}

/* The same for a model's environment maps (1 = as the file says). Used for the stage 5 boss's two demo models: in the
 * original's demos the head shows its ridged texture with little shine (pictures s5b_d120, s5k_60); with the pass at
 * the strength that fits the stage 1 boss the port's head was a plain glossy white. */
static void matfx_env_strength(Model *c, float s)
{
    uint32_t i;
    if (!c || !c->fx) return;
    for (i = 0; i < c->fx->nfx; i++) if (c->fx->fx[i].kind == FX_ENV) c->fx->fx[i].coef *= s;
}

/* After the model's first pass, inside draw_model() (the model's matrix and vertex arrays are set): the second
 * passes. Leaves the GL state as draw_model() had it. */
static void matfx_draw(const Model *c)
{
    const MatFx *x = c->fx;
    uint32_t i, k, drawn = 0;
    float t = (float)frame_no / matfx_rate;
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
            glDisableClientState(GL_COLOR_ARRAY);
            /* half the coefficient: measured against the original in the stage 1 boss demo (the petals' mean red
               is 55 without the pass, 131 with it at full strength, 94 in the original; the core 99 / 131 / 113) */
            glColor4f(e->coef * 0.5f, e->coef * 0.5f, e->coef * 0.5f, 1.0f);
            glBlendFunc(GL_ONE, GL_ONE);
        } else {
            float m[4] = { 1, 1, 0, 0 };
            if (e->nkf) matfx_keys(e->kf, e->nkf, e->dur, t, m);
            for (k = 0; k < r->nvert; k++) {
                uint32_t v = r->vert[k];
                float u0 = (e->uvset && x->uv2) ? x->uv2[v * 2] : c->v[v].u, v0 = (e->uvset && x->uv2) ? x->uv2[v * 2 + 1] : c->v[v].v;
                x->uv[v * 2] = u0 * m[0] + m[2]; x->uv[v * 2 + 1] = v0 * m[1] + m[3];
            }
            if (e->coef < 0.999f) {                  /* a pass turned down by matfx_dual_strength(): one plain strength */
                glDisableClientState(GL_COLOR_ARRAY);
                glColor4f(e->coef, e->coef, e->coef, 1.0f);
            } else glEnableClientState(GL_COLOR_ARRAY);     /* times the vertex colors, as the first pass: measured against the original */
            glBlendFunc(matfx_blend(e->src), matfx_blend(e->dst));
        }
        glBindTexture(GL_TEXTURE_2D, x->tex[e->tex]);
        glDrawElements(GL_TRIANGLES, (GLsizei)(r->count * 3), GL_UNSIGNED_SHORT, c->idx + r->first * 3);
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
