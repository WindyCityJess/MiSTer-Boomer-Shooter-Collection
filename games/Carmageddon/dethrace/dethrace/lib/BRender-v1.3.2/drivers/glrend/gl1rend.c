/*
 * glrend's fixed-function path (BRENDER_GL1): OpenGL 1.3/1.4 without shaders,
 * for the Pinedra GPU core on the MiSTer (its driver is OpenGL 1.4) and, to test
 * it, Mesa with a compatibility context on a PC.
 *
 * It draws what brender.vert/frag.glsl draw, with the same state:
 *
 * | shader                                   | here                                        |
 * |------------------------------------------|---------------------------------------------|
 * | lighting off: the texel                  | GL_COMBINE RGB = texture x primary (white)  |
 * | lighting, not prelit: surface x ka       | primary = surface colour x ka (a constant)  |
 * | lighting, prelit: vertex colour          | primary = the model's vertex colours        |
 * | no colour map: surface colour            | no texture, the colour worked out here      |
 * | colour key: black texels discarded       | black converted to alpha 0, alpha test > 0  |
 * | alpha = the primitive's alpha_val        | the texture environment's constant alpha    |
 * | 3dfx fog: 1 - exp(-d (z/yon)^2)          | GL_EXP2 with density sqrt(d) / yon          |
 * | environment maps (per pixel)             | per vertex on the CPU (as softrend)         |
 * | clip planes in BRender's screen space    | glClipPlane in eye space                    |
 * | locked back buffer, purple = nothing     | tiles of 64 x 64 drawn on, RGBA textures    |
 *
 * The shader's lights are switched off (DEBUG_DISABLE_LIGHTS), so are these.
 * Unlike the shader, no clear_colour is added to lit colours: the GL3 path reads
 * it from the screen pixelmap's asBack, a union member that holds asFront's
 * pointers there (it turns lit surfaces red on Mesa); where meant, it is zero.
 * State is cached here to keep the calls into Pinedra's driver few.
 * WindyCityJess, 2026-12-09.
 */
#include "brassert.h"
#include "drv.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

/*
 * gl1.h's stand-ins for glad
 */
struct gladGLversionStruct GLVersion;

typedef void(APIENTRYP gl1_generate_mipmap_fn)(GLenum target);
static gl1_generate_mipmap_fn p_glGenerateMipmap;

int gladLoadGLLoader(GLADloadproc load) {
    const char* version = (const char*)glGetString(GL_VERSION);

    if (version == NULL || sscanf(version, "%d.%d", &GLVersion.major, &GLVersion.minor) != 2) {
        return 0;
    }
    if (load != NULL) {
        p_glGenerateMipmap = (gl1_generate_mipmap_fn)load("glGenerateMipmap");
        if (p_glGenerateMipmap == NULL) {
            p_glGenerateMipmap = (gl1_generate_mipmap_fn)load("glGenerateMipmapEXT");
        }
    }
    return 1;
}

void GL1_GenerateMipmap(GLenum target) {
    if (p_glGenerateMipmap != NULL) {
        p_glGenerateMipmap(target);
    }
}

/*
 * Settings from the environment (read once)
 */
static struct {
    int mipmaps;  /* DETHRACE_GL1_MIPMAPS=0: level 0 only (the mip filters then take it) */
    int filter;   /* DETHRACE_GL1_FILTER=nearest|linear: overrides the game's choice */
    int fog;      /* DETHRACE_GL1_FOG=0: no fog, exp2: the GL 3 path's 3dfx approximation, linear: fog_min..fog_max */
    int stats;    /* DETHRACE_GL1_STATS=n: a line every n frames */
    int debug;    /* DETHRACE_GL1_DEBUG=n: the first n different states drawn with */
    int scan;     /* DETHRACE_GL1_SCAN=0: the overlay read row by row, tile by tile (the 2026-12-09 scan) */
    int oneflush; /* DETHRACE_GL1_ONEFLUSH=0: the game's flush before the pratcam reads and draws it all */
    int batch;    /* DETHRACE_GL1_BATCH=0: one mprotect() for every band written */
} cfg;

static struct {
    br_uint_32 frames;
    br_uint_32 draws, triangles, uploads, overlay_rows, overlay_defined, env_groups;
    br_uint_32 bands_read, deferred, fallbacks;
    br_uint_64 overlay_us;
} stats;

/*
 * What the GL state is known to be. -1: not known.
 */
static struct {
    int valid;
    GLuint texture;
    int texture_on;
    int blend_on;
    GLenum blend_src, blend_dst;
    int alpha_test;
    int fog_on;
    GLfloat fog_density;
    GLfloat fog_end;
    GLfloat fog_colour[3];
    int depth_test;
    int depth_mask;
    GLenum depth_func;
    int colour_mask;
    int keyed_env;
    GLfloat env_alpha;
    int colour_array;
    int texcoord_array;
    int tex_matrix_identity;
    GLfloat projection[16];
    GLfloat modelview[16];
    int projection_valid;
    int modelview_valid;
    GLenum matrix_mode;
} gs;

static int have_bgra_arrays;
static GLfloat scene_yon = 1.0f;

/* scratch arrays: texture coordinates (environment maps), colours, texels */
static void* scratch_uv;
static size_t scratch_uv_size;
static void* scratch_colour;
static size_t scratch_colour_size;
static void* scratch_texels;
static size_t scratch_texels_size;

static void* grow(void** buf, size_t* size, size_t want) {
    if (want > *size) {
        free(*buf);
        *size = want + want / 2;
        *buf = malloc(*size);
    }
    return *buf;
}

static void cap(GLenum what, int on, int* known) {
    if (*known != on) {
        if (on) {
            glEnable(what);
        } else {
            glDisable(what);
        }
        *known = on;
    }
}

static void client(GLenum what, int on, int* known) {
    if (*known != on) {
        if (on) {
            glEnableClientState(what);
        } else {
            glDisableClientState(what);
        }
        *known = on;
    }
}

static void bind_texture(GLuint tex) {
    if (gs.texture != tex) {
        glBindTexture(GL_TEXTURE_2D, tex);
        gs.texture = tex;
    }
}

/* the texture environment: RGB texture x primary; alpha the constant, x the texel's with the colour key */
static void texture_env(int keyed, GLfloat alpha) {
    if (gs.keyed_env != keyed) {
        glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_ALPHA, keyed ? GL_MODULATE : GL_REPLACE);
        gs.keyed_env = keyed;
    }
    if (gs.env_alpha != alpha) {
        GLfloat c[4] = { 0.0f, 0.0f, 0.0f, alpha };
        glTexEnvfv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_COLOR, c);
        gs.env_alpha = alpha;
    }
}

static void matrix_mode(GLenum mode) {
    if (gs.matrix_mode != mode) {
        glMatrixMode(mode);
        gs.matrix_mode = mode;
    }
}

static void load_matrix(GLenum mode, const GLfloat* m, GLfloat* known, int* valid) {
    if (*valid && memcmp(m, known, sizeof(GLfloat) * 16) == 0) {
        return;
    }
    matrix_mode(mode);
    glLoadMatrixf(m);
    memcpy(known, m, sizeof(GLfloat) * 16);
    *valid = 1;
}

static void reset_state(void) {
    memset(&gs, 0, sizeof(gs));
    gs.valid = 1;
    gs.texture = (GLuint)-1;
    gs.texture_on = -1;
    gs.blend_on = -1;
    gs.alpha_test = -1;
    gs.fog_on = -1;
    gs.fog_density = -1.0f;
    gs.fog_colour[0] = -1.0f;
    gs.depth_test = -1;
    gs.depth_mask = -1;
    gs.colour_mask = -1;
    gs.keyed_env = -1;
    gs.env_alpha = -1.0f;
    gs.colour_array = -1;
    gs.texcoord_array = -1;
    gs.tex_matrix_identity = 0;
    gs.matrix_mode = 0;
}

void GL1_Begin(br_device_pixelmap* screen) {
    const char* env;
    const char* ext;

    (void)screen;
    env = getenv("DETHRACE_GL1_MIPMAPS");
    cfg.mipmaps = env == NULL || atoi(env) != 0;
    env = getenv("DETHRACE_GL1_FILTER");
    cfg.filter = env == NULL ? 0 : (strcmp(env, "nearest") == 0 ? 1 : strcmp(env, "linear") == 0 ? 2 : 0);
    env = getenv("DETHRACE_GL1_FOG");
    cfg.fog = env == NULL ? 1 : strcmp(env, "linear") == 0 ? 2 : strcmp(env, "exp2") == 0 ? 1 : atoi(env) != 0;
    env = getenv("DETHRACE_GL1_STATS");
    cfg.stats = env != NULL ? atoi(env) : 0;
    env = getenv("DETHRACE_GL1_DEBUG");
    cfg.debug = env != NULL ? atoi(env) : 0;
    env = getenv("DETHRACE_GL1_SCAN");
    cfg.scan = env == NULL || atoi(env) != 0;
    env = getenv("DETHRACE_GL1_ONEFLUSH");
    cfg.oneflush = env == NULL || atoi(env) != 0;
    env = getenv("DETHRACE_GL1_BATCH");
    cfg.batch = env == NULL || atoi(env) != 0;

    ext = (const char*)glGetString(GL_EXTENSIONS);
    have_bgra_arrays = ext != NULL && (strstr(ext, "GL_ARB_vertex_array_bgra") != NULL || strstr(ext, "GL_EXT_vertex_array_bgra") != NULL);
    BrLogPrintf("GLREND: fixed-function path (GL 1.x): mipmaps %s, BGRA colour arrays %s, glGenerateMipmap %s\n",
        cfg.mipmaps ? "on" : "off", have_bgra_arrays ? "yes" : "no", p_glGenerateMipmap ? "yes" : "no (GL_GENERATE_MIPMAP)");
    BrLogPrintf("GLREND: gl1 overlay: %s scan, %s, re-protect %s\n", cfg.scan ? "tile-wise" : "row-wise",
        cfg.oneflush ? "one flush a frame (the pratcam's tiles before it)" : "two flushes a frame",
        cfg.batch ? "in runs of bands" : "band by band");

    glDisable(GL_LIGHTING);
    glDisable(GL_CULL_FACE);
    glShadeModel(GL_SMOOTH);
    glAlphaFunc(GL_GREATER, 0.0f);
    glFogi(GL_FOG_MODE, cfg.fog == 2 ? GL_LINEAR : GL_EXP2);
    glHint(GL_FOG_HINT, GL_NICEST);
    glEnableClientState(GL_VERTEX_ARRAY);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    /* unit 0: RGB = texture x primary colour, alpha from the constant (see texture_env) */
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
    glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_RGB, GL_MODULATE);
    glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE0_RGB, GL_TEXTURE);
    glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_RGB, GL_SRC_COLOR);
    glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE1_RGB, GL_PRIMARY_COLOR);
    glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND1_RGB, GL_SRC_COLOR);
    glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE0_ALPHA, GL_CONSTANT);
    glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_ALPHA, GL_SRC_ALPHA);
    glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE1_ALPHA, GL_TEXTURE);
    glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND1_ALPHA, GL_SRC_ALPHA);

    glMatrixMode(GL_TEXTURE);
    glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);
    reset_state();
    gs.tex_matrix_identity = 1;
    gs.matrix_mode = GL_MODELVIEW;
    GL_CHECK_ERROR();
}

/*
 * Textures: the colour map converted when it is first drawn and whenever the
 * palette changed since. RGBA, black with alpha 0 for the colour key.
 */
static void upload_texture(br_buffer_stored* buf, GLint min_filter, GLint mag_filter) {
    br_pixelmap* pm = buf->source;
    br_uint_8* out;
    int x, y, w = pm->width, h = pm->height;

    out = grow(&scratch_texels, &scratch_texels_size, (size_t)w * h * 4);
    if (pm->type == BR_PMT_INDEX_8 && buf->palette_pointer != NULL) {
        const br_colour* pal = buf->palette_pointer->entries;
        br_uint_32 lut[256];

        for (x = 0; x < 256; x++) {
            br_colour c = pal[x];
            br_uint_32 rgb = (br_uint_32)BR_RED(c) | (br_uint_32)BR_GRN(c) << 8 | (br_uint_32)BR_BLU(c) << 16;
            lut[x] = rgb | (rgb != 0 ? 0xff000000u : 0u);
        }
        for (y = 0; y < h; y++) {
            const br_uint_8* src = (const br_uint_8*)pm->pixels + (size_t)y * pm->row_bytes;
            br_uint_32* dst = (br_uint_32*)(out + (size_t)y * w * 4);
            for (x = 0; x < w; x++) {
                dst[x] = lut[src[x]];
            }
        }
    } else if (pm->type == BR_PMT_RGB_565) {
        for (y = 0; y < h; y++) {
            const br_uint_16* src = (const br_uint_16*)((const br_uint_8*)pm->pixels + (size_t)y * pm->row_bytes);
            br_uint_32* dst = (br_uint_32*)(out + (size_t)y * w * 4);
            for (x = 0; x < w; x++) {
                br_uint_32 c = src[x];
                br_uint_32 r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
                br_uint_32 rgb = (r << 3 | r >> 2) | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2) << 16;
                dst[x] = rgb | (c != 0 ? 0xff000000u : 0u);
            }
        }
    } else {
        return;
    }

    bind_texture(buf->gl_tex);
    /* filters before the image: Pinedra's one-pass upload wants one without mipmaps set first */
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mag_filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, mag_filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    if (cfg.mipmaps && p_glGenerateMipmap == NULL) {
        glTexParameteri(GL_TEXTURE_2D, GL_GENERATE_MIPMAP, GL_TRUE);
    }
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, out);
    buf->gl1_mipmaps = cfg.mipmaps;
    if (cfg.mipmaps && p_glGenerateMipmap != NULL) {
        p_glGenerateMipmap(GL_TEXTURE_2D);
    }
    if (min_filter != mag_filter) {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, min_filter);
    }
    buf->gl1_min_filter = min_filter;
    buf->gl1_mag_filter = mag_filter;
    stats.uploads++;
}

static void filters_of(const state_primitive* prim, br_boolean mipmaps, GLint* min_filter, GLint* mag_filter) {
    br_token filter = prim->filter, mip = prim->mip_filter;

    if (cfg.filter == 1) {
        filter = BRT_NONE;
    } else if (cfg.filter == 2) {
        filter = BRT_LINEAR;
    }
    if (!mipmaps) {
        mip = BRT_NONE;
    }
    if (filter == BRT_LINEAR) {
        *mag_filter = GL_LINEAR;
        *min_filter = mip == BRT_LINEAR ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR;
    } else {
        *mag_filter = GL_NEAREST;
        *min_filter = mip == BRT_LINEAR ? GL_NEAREST_MIPMAP_NEAREST : GL_NEAREST;
    }
}

/* binds the colour map's texture, converted and uploaded first when needed; 0: no texture */
static int use_colour_map(br_buffer_stored* buf, const state_primitive* prim) {
    GLint min_filter, mag_filter;
    GLuint tex = BufferStoredGLGetTexture(buf);

    if (tex == 0 || buf->source == NULL || buf->source->pixels == NULL) {
        return 0;
    }
    if (buf->paletted_source_dirty == BR_TRUE
        || (buf->palette_pointer != NULL && buf->palette_revision != buf->palette_pointer->revision)) {
        filters_of(prim, cfg.mipmaps, &min_filter, &mag_filter);
        upload_texture(buf, min_filter, mag_filter);
        buf->paletted_source_dirty = BR_FALSE;
        if (buf->palette_pointer != NULL) {
            buf->palette_revision = buf->palette_pointer->revision;
        }
        return 1;
    }
    bind_texture(tex);
    filters_of(prim, buf->gl1_mipmaps, &min_filter, &mag_filter);
    if (buf->gl1_min_filter != min_filter) {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, min_filter);
        buf->gl1_min_filter = min_filter;
    }
    if (buf->gl1_mag_filter != mag_filter) {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, mag_filter);
        buf->gl1_mag_filter = mag_filter;
    }
    return 1;
}

/* v1model.c's apply_depth_properties() through the cache */
static void depth_state(const state_stack* state, uint32_t states) {
    br_boolean depth_valid = BR_TRUE;
    int depth_test = -1;

    states = state->valid & states;
    if (states & MASK_STATE_OUTPUT) {
        depth_valid = state->output.depth != NULL;
    }
    if (states & MASK_STATE_SURFACE) {
        depth_test = !(state->surface.force_front || state->surface.force_back);
    }
    if (depth_valid == BR_TRUE && depth_test >= 0) {
        cap(GL_DEPTH_TEST, depth_test, &gs.depth_test);
    }
    if (states & MASK_STATE_PRIMITIVE) {
        int mask = (state->prim.flags & PRIMF_DEPTH_WRITE) != 0;
        GLenum func;

        if (gs.depth_mask != mask) {
            glDepthMask(mask ? GL_TRUE : GL_FALSE);
            gs.depth_mask = mask;
        }
        switch (state->prim.depth_test) {
        case BRT_GREATER:
            func = GL_GREATER;
            break;
        case BRT_LESS_OR_EQUAL:
            func = GL_LEQUAL;
            break;
        case BRT_GREATER_OR_EQUAL:
            func = GL_GEQUAL;
            break;
        case BRT_EQUAL:
            func = GL_EQUAL;
            break;
        case BRT_NOT_EQUAL:
            func = GL_NOTEQUAL;
            break;
        case BRT_NEVER:
            func = GL_NEVER;
            break;
        case BRT_ALWAYS:
            func = GL_ALWAYS;
            break;
        case BRT_LESS:
        default:
            func = GL_LESS;
            break;
        }
        if (gs.depth_func != func) {
            glDepthFunc(func);
            gs.depth_func = func;
        }
    }
}

/* the shader's SurfaceMapEnvironment() for each vertex, then the map transform */
static const GLfloat* environment_uvs(const struct v11group* g, const state_cache* cache, int local, const br_matrix23* mt) {
    GLfloat* uv = grow(&scratch_uv, &scratch_uv_size, sizeof(GLfloat) * 2 * g->nvertices);
    const br_matrix4* env = &cache->model.environment;
    const br_vector4* eye_m = &cache->model.eye_m;
    int i;

    for (i = 0; i < g->nvertices; i++) {
        const br_vector3* p = g->position + i;
        const br_vector3* nn = g->normal + i;
        float e[3], n[3], r[3], w[3], len, d, u, v;

        if (local) {
            e[0] = eye_m->v[0] - p->v[0];
            e[1] = eye_m->v[1] - p->v[1];
            e[2] = eye_m->v[2] - p->v[2];
        } else {
            e[0] = eye_m->v[0];
            e[1] = eye_m->v[1];
            e[2] = eye_m->v[2];
        }
        len = sqrtf(e[0] * e[0] + e[1] * e[1] + e[2] * e[2]);
        if (len > 0.0f) {
            e[0] /= len;
            e[1] /= len;
            e[2] /= len;
        }
        n[0] = nn->v[0];
        n[1] = nn->v[1];
        n[2] = nn->v[2];
        len = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (len > 0.0f) {
            n[0] /= len;
            n[1] /= len;
            n[2] /= len;
        }
        /* reflect(eye, n) */
        d = 2.0f * (n[0] * e[0] + n[1] * e[1] + n[2] * e[2]);
        r[0] = e[0] - d * n[0];
        r[1] = e[1] - d * n[1];
        r[2] = e[2] - d * n[2];
        /* into the environment's frame: the row vector r x M */
        w[0] = r[0] * env->m[0][0] + r[1] * env->m[1][0] + r[2] * env->m[2][0];
        w[1] = r[0] * env->m[0][1] + r[1] * env->m[1][1] + r[2] * env->m[2][1];
        w[2] = r[0] * env->m[0][2] + r[1] * env->m[1][2] + r[2] * env->m[2][2];
        len = sqrtf(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]);
        if (len > 0.0f) {
            w[0] /= len;
            w[1] /= len;
            w[2] /= len;
        }
        u = 0.5f + atan2f(w[0], -w[2]) * 0.159154943091895f;
        v = 0.5f - w[1] * 0.5f;
        uv[i * 2 + 0] = u * mt->m[0][0] + v * mt->m[1][0] + mt->m[2][0];
        uv[i * 2 + 1] = u * mt->m[0][1] + v * mt->m[1][1] + mt->m[2][1];
    }
    return uv;
}

static int is_identity23(const br_matrix23* m) {
    return m->m[0][0] == 1.0f && m->m[0][1] == 0.0f && m->m[1][0] == 0.0f && m->m[1][1] == 1.0f && m->m[2][0] == 0.0f
        && m->m[2][1] == 0.0f;
}

/* the map transform as the texture matrix: (u, v, 0, 1) x M */
static void texture_matrix(const br_matrix23* mt) {
    if (is_identity23(mt)) {
        if (!gs.tex_matrix_identity) {
            matrix_mode(GL_TEXTURE);
            glLoadIdentity();
            gs.tex_matrix_identity = 1;
        }
    } else {
        GLfloat m[16] = {
            mt->m[0][0], mt->m[0][1], 0.0f, 0.0f,
            mt->m[1][0], mt->m[1][1], 0.0f, 0.0f,
            0.0f, 0.0f, 1.0f, 0.0f,
            mt->m[2][0], mt->m[2][1], 0.0f, 1.0f
        };
        matrix_mode(GL_TEXTURE);
        glLoadMatrixf(m);
        gs.tex_matrix_identity = 0;
    }
}

static float clamp01(float v) {
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

void GL1_RenderGroup(br_geometry_stored* self, br_renderer* renderer, const gl_groupinfo* groupinfo) {
    state_cache* cache = &renderer->state.cache;
    br_renderer_state_stored* stored = groupinfo->stored;
    const struct v11group* g = groupinfo->group;
    state_stack* state;
    const state_surface* surf;
    const state_primitive* prim;
    br_matrix4 mv, p;
    int textured, blend_on, keyed, lighting, prelit, uv_source, colour_mask, fog_on;
    float sr, sg, sb, sa, alpha;
    const GLvoid* uvs;

    (void)self;
    if (g->nfaces == 0) {
        return;
    }
    if (stored) {
        state = &stored->state;
    } else {
        renderer->state.current->surface = groupinfo->default_state->state.surface;
        renderer->state.current->prim = groupinfo->default_state->state.prim;
        renderer->state.current->cull = groupinfo->default_state->state.cull;
        state = renderer->state.current;
    }
    surf = &state->surface;
    prim = &state->prim;

    /*
     * Matrices: the projection and the model-view as the shader has them. The
     * rest of StateGLUpdateModel() (inverses for the eye and normals) only for
     * environment maps.
     */
    uv_source = 0;
    if (state->valid & MASK_STATE_SURFACE) {
        uv_source = surf->mapping_source == BRT_ENVIRONMENT_LOCAL ? 1 : surf->mapping_source == BRT_ENVIRONMENT_INFINITE ? 2 : 0;
    }
    if (uv_source != 0) {
        StateGLUpdateModel(cache, &renderer->state.current->matrix);
        p = cache->model.p;
        mv = cache->model.mv;
    } else {
        BrMatrix4Copy(&p, &renderer->state.current->matrix.view_to_screen);
        VIDEOI_D3DtoGLProjection(&p);
        BrMatrix4Copy34(&mv, &renderer->state.current->matrix.model_to_view);
    }
    load_matrix(GL_PROJECTION, &p.m[0][0], gs.projection, &gs.projection_valid);
    load_matrix(GL_MODELVIEW, &mv.m[0][0], gs.modelview, &gs.modelview_valid);

    /* the surface (apply_stored_properties) */
    if (surf->colour_source == BRT_SURFACE) {
        sr = BR_RED(surf->colour) / 255.0f;
        sg = BR_GRN(surf->colour) / 255.0f;
        sb = BR_BLU(surf->colour) / 255.0f;
    } else {
        sr = 0.0f;
        sg = 1.0f;
        sb = 1.0f;
    }
    sa = surf->opacity;
    lighting = surf->lighting != 0;
    prelit = surf->prelighting != 0;

    /* the primitive */
    colour_mask = (prim->flags & PRIMF_COLOUR_WRITE) != 0;
    if (gs.colour_mask != colour_mask) {
        GLboolean c = colour_mask ? GL_TRUE : GL_FALSE;
        glColorMask(c, c, c, c);
        gs.colour_mask = colour_mask;
    }
    textured = prim->colour_map != NULL && use_colour_map(prim->colour_map, prim);
    keyed = textured && (prim->flags & PRIMF_COLOUR_KEY) != 0;
    blend_on = (prim->flags & PRIMF_BLEND) || (prim->colour_map != NULL && prim->colour_map->blended);
    alpha = blend_on ? prim->alpha_val / 255.0f : 1.0f;
    (void)sa;

    cap(GL_TEXTURE_2D, textured, &gs.texture_on);
    cap(GL_ALPHA_TEST, keyed, &gs.alpha_test);
    if (textured) {
        texture_env(keyed, alpha);
    }
    cap(GL_BLEND, blend_on, &gs.blend_on);
    if (blend_on) {
        GLenum src, dst;
        switch (prim->blend_mode) {
        case BRT_BLEND_SUMMED:
            src = GL_SRC_ALPHA;
            dst = GL_ONE;
            break;
        case BRT_BLEND_PREMULTIPLIED:
            src = GL_ONE;
            dst = GL_ONE_MINUS_SRC_ALPHA;
            break;
        case BRT_BLEND_STANDARD:
        case BRT_BLEND_DIMMED:
        default:
            src = GL_SRC_ALPHA;
            dst = GL_ONE_MINUS_SRC_ALPHA;
            break;
        }
        if (gs.blend_src != src || gs.blend_dst != dst) {
            glBlendFunc(src, dst);
            gs.blend_src = src;
            gs.blend_dst = dst;
        }
    }

    /*
     * The shader's 3dfx fog: 1 - exp(-(80 / fog_max) (z / yon)^2) of the fog
     * colour (GL_EXP2), or, DETHRACE_GL1_FOG=linear, fog_min to fog_max
     */
    fog_on = cfg.fog && prim->fog_enabled && prim->fog_max > 0.0f && scene_yon > 0.0f;
    cap(GL_FOG, fog_on, &gs.fog_on);
    if (fog_on) {
        GLfloat fc[4] = { BR_RED(prim->fog_colour) / 255.0f, BR_GRN(prim->fog_colour) / 255.0f, BR_BLU(prim->fog_colour) / 255.0f, 1.0f };

        if (cfg.fog == 2) {
            if (gs.fog_density != prim->fog_min || gs.fog_end != prim->fog_max) {
                glFogf(GL_FOG_START, prim->fog_min);
                glFogf(GL_FOG_END, prim->fog_max);
                gs.fog_density = prim->fog_min;
                gs.fog_end = prim->fog_max;
            }
        } else {
            GLfloat density = sqrtf(80.0f / prim->fog_max) / scene_yon;
            if (gs.fog_density != density) {
                glFogf(GL_FOG_DENSITY, density);
                gs.fog_density = density;
            }
        }
        if (gs.fog_colour[0] != fc[0] || gs.fog_colour[1] != fc[1] || gs.fog_colour[2] != fc[2]) {
            glFogfv(GL_FOG_COLOR, fc);
            memcpy(gs.fog_colour, fc, sizeof(gs.fog_colour));
        }
    }
    depth_state(state, MASK_STATE_PRIMITIVE | MASK_STATE_SURFACE);

    if (cfg.debug > 0) {
        static char seen[64][160];
        static int nseen;
        char line[160];
        int i;

        snprintf(line, sizeof(line), "fog %d %.1f..%.1f %06x yon %.1f light %d prelit %d src %d col %06x ka %.2f map %d key %d blend %d a %.2f uv %d",
            prim->fog_enabled, prim->fog_min, prim->fog_max, (unsigned)prim->fog_colour & 0xffffff, scene_yon, lighting, prelit,
            surf->colour_source == BRT_SURFACE, (unsigned)surf->colour & 0xffffff, surf->ka, textured, keyed, blend_on, alpha, uv_source);
        for (i = 0; i < nseen && strcmp(seen[i], line) != 0; i++) {
        }
        if (i == nseen && nseen < cfg.debug && nseen < 64) {
            strcpy(seen[nseen++], line);
            BrLogPrintf("GLREND: gl1 state %s\n", line);
        }
    }

    /*
     * The colour of the fragment before the texel (see the table at the top):
     * a constant, or the model's vertex colours
     */
    if (lighting && prelit && g->vertex_colours != NULL) {
        if (textured && have_bgra_arrays) {
            /* br_colour is 0xAARRGGBB: B, G, R, A in memory; the alpha comes from the texture environment */
            glColorPointer(GL_BGRA, GL_UNSIGNED_BYTE, 0, g->vertex_colours);
        } else {
            br_uint_8* c = grow(&scratch_colour, &scratch_colour_size, (size_t)g->nvertices * 4);
            float mr = textured ? 1.0f : sr, mg = textured ? 1.0f : sg, mb = textured ? 1.0f : sb;
            int i;
            for (i = 0; i < g->nvertices; i++) {
                br_colour vc = g->vertex_colours[i];
                c[i * 4 + 0] = (br_uint_8)(BR_RED(vc) * mr + 0.5f);
                c[i * 4 + 1] = (br_uint_8)(BR_GRN(vc) * mg + 0.5f);
                c[i * 4 + 2] = (br_uint_8)(BR_BLU(vc) * mb + 0.5f);
                c[i * 4 + 3] = (br_uint_8)(alpha * 255.0f + 0.5f);
            }
            glColorPointer(4, GL_UNSIGNED_BYTE, 0, c);
        }
        client(GL_COLOR_ARRAY, 1, &gs.colour_array);
    } else {
        float r, gg, b;
        client(GL_COLOR_ARRAY, 0, &gs.colour_array);
        if (textured) {
            if (lighting) {
                r = sr * surf->ka;
                gg = sg * surf->ka;
                b = sb * surf->ka;
            } else {
                r = gg = b = 1.0f;
            }
        } else {
            /* the texel is the surface colour */
            if (lighting) {
                r = sr * sr * surf->ka;
                gg = sg * sg * surf->ka;
                b = sb * sb * surf->ka;
            } else {
                r = sr;
                gg = sg;
                b = sb;
            }
        }
        glColor4f(clamp01(r), clamp01(gg), clamp01(b), alpha);
    }

    /* texture coordinates */
    if (textured) {
        if (uv_source != 0) {
            uvs = environment_uvs(g, cache, uv_source == 1, &surf->map_transform);
            texture_matrix(&(br_matrix23) { { { 1.0f, 0.0f }, { 0.0f, 1.0f }, { 0.0f, 0.0f } } });
            stats.env_groups++;
        } else {
            uvs = g->map;
            texture_matrix(&surf->map_transform);
        }
        glTexCoordPointer(2, GL_FLOAT, 0, uvs);
        client(GL_TEXTURE_COORD_ARRAY, 1, &gs.texcoord_array);
    } else {
        client(GL_TEXTURE_COORD_ARRAY, 0, &gs.texcoord_array);
    }

    glVertexPointer(3, GL_FLOAT, 0, g->position);
    glDrawElements(GL_TRIANGLES, (GLsizei)g->nfaces * 3, GL_UNSIGNED_SHORT, g->vertex_numbers);

    stats.draws++;
    stats.triangles += g->nfaces;
    renderer->scene_stats.face_group_count++;
    renderer->scene_stats.triangles_rendered_count += g->nfaces;
    renderer->scene_stats.triangles_drawn_count += g->nfaces;
    renderer->scene_stats.vertices_rendered_count += g->nfaces * 3;
    GL_CHECK_ERROR();
}

/*
 * The scene: user clip planes (in BRender's screen space in the shader; here in
 * eye space, the model-view being the identity when they are given) and the
 * yon distance for the fog.
 */
static int planes_on;

static void overlay_owed_before_3d(void);

void GL1_SceneBegin(br_renderer* self) {
    state_cache* cache = &self->state.cache;
    int i, n = 0;

    if (!gs.valid) {
        reset_state();
    }
    /* 2D still owed from a flush left for later (DETHRACE_GL1_ONEFLUSH): under this */
    overlay_owed_before_3d();
    scene_yon = cache->scene.yon_z;
    for (i = 0; i < (int)cache->scene.num_clip_planes && i < 6; i++) {
        const br_vector4* c = &cache->scene.clip_planes[i];
        const br_matrix4* pbr = &self->state.current->matrix.view_to_screen;
        GLdouble e[4];
        int k;

        /* d = pos x MV x Pbr . c: the plane in eye space is Pbr c */
        for (k = 0; k < 4; k++) {
            e[k] = pbr->m[k][0] * c->v[0] + pbr->m[k][1] * c->v[1] + pbr->m[k][2] * c->v[2] + pbr->m[k][3] * c->v[3];
        }
        if (n == 0) {
            matrix_mode(GL_MODELVIEW);
            glLoadIdentity();
            gs.modelview_valid = 0;
        }
        glClipPlane(GL_CLIP_PLANE0 + n, e);
        glEnable(GL_CLIP_PLANE0 + n);
        n++;
    }
    for (i = n; i < planes_on; i++) {
        glDisable(GL_CLIP_PLANE0 + i);
    }
    planes_on = n;
}

void GL1_SceneEnd(br_renderer* self) {
    (void)self;
    /* masks back on: the next frame's glClear() and the depth clears go by them */
    if (gs.depth_mask != 1) {
        glDepthMask(GL_TRUE);
        gs.depth_mask = 1;
    }
    if (gs.colour_mask != 1) {
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        gs.colour_mask = 1;
    }
}


/*
 * The locked back buffer (2D: the HUD, menus, text), RGB 565 with purple where
 * nothing was drawn, over the 3D picture as the GL3 path's full-screen quad.
 * Here in tiles of 64 x 64, each a texture of its own: a tile is converted
 * (purple to alpha 0) and defined anew only when its pixels changed since the
 * frame before, in one glTexImage2D (Pinedra's fast upload: a power of two,
 * RGBA, no mipmaps, never sub-imaged), and drawn only when something is on it,
 * with the alpha test. A race's HUD changes a few tiles a frame.
 */
#define TILE 64
#define TILES_MAX 512
#define PURPLE 0xF81Fu

static struct {
    GLuint tex[TILES_MAX];
    br_uint_8 drawn[TILES_MAX];   /* something not purple on it now */
    br_uint_8 defined[TILES_MAX]; /* its texture holds the pixels in prev */
    int nx, ny, w, h;
    br_uint_16* prev;           /* the pixels as last uploaded */
    GLfloat verts[TILES_MAX * 8];
    GLfloat tcs[TILES_MAX * 8];
} ov;

static void overlay_forget_back(br_device_pixelmap* back);

void GL1_FreeOverlay(br_device_pixelmap* back) {
    overlay_forget_back(back);
    if (ov.nx != 0) {
        glDeleteTextures(ov.nx * ov.ny, ov.tex);
        gs.texture = (GLuint)-1;
        free(ov.prev);
        memset(&ov, 0, sizeof(ov));
    }
}

static int pot(int v) {
    int p = 1;
    while (p < v) {
        p <<= 1;
    }
    return p;
}

static int overlay_setup(int w, int h) {
    int tx, ty, i;

    if (ov.nx != 0 && ov.w == w && ov.h == h) {
        return 1;
    }
    GL1_FreeOverlay(NULL);
    ov.nx = (w + TILE - 1) / TILE;
    ov.ny = (h + TILE - 1) / TILE;
    if (ov.nx * ov.ny > TILES_MAX) {
        ov.nx = ov.ny = 0;
        return 0;
    }
    ov.w = w;
    ov.h = h;
    ov.prev = malloc((size_t)w * h * 2);
    /* nothing uploaded yet: "previous" pixels that match no frame's */
    memset(ov.prev, 0xa5, (size_t)w * h * 2);
    glGenTextures(ov.nx * ov.ny, ov.tex);
    for (ty = 0; ty < ov.ny; ty++) {
        for (tx = 0; tx < ov.nx; tx++) {
            int x0 = tx * TILE, y0 = ty * TILE;
            int tw = w - x0 < TILE ? w - x0 : TILE, th = h - y0 < TILE ? h - y0 : TILE;
            float u1 = (float)tw / pot(tw), v1 = (float)th / pot(th);
            GLfloat* v;
            GLfloat* t;

            i = ty * ov.nx + tx;
            v = ov.verts + i * 8;
            t = ov.tcs + i * 8;
            v[0] = (float)x0;      v[1] = (float)y0;      t[0] = 0.0f; t[1] = 0.0f;
            v[2] = (float)x0;      v[3] = (float)(y0 + th); t[2] = 0.0f; t[3] = v1;
            v[4] = (float)(x0 + tw); v[5] = (float)(y0 + th); t[4] = u1; t[5] = v1;
            v[6] = (float)(x0 + tw); v[7] = (float)y0;      t[6] = u1; t[7] = 0.0f;
            /* the filters before the first image (the fast upload) */
            bind_texture(ov.tex[i]);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            ov.drawn[i] = 0;
            ov.defined[i] = 0;
        }
    }
    return 1;
}

static br_uint_64 gl1_micros(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (br_uint_64)t.tv_sec * 1000000u + (br_uint_64)t.tv_nsec / 1000u;
}

static void overlay_stats(void) {
    stats.frames++;
    if (cfg.stats > 0 && stats.frames % (br_uint_32)cfg.stats == 0) {
        BrLogPrintf("GLREND: gl1 %u frames: %.1f draws, %.0f triangles, %.1f uploads, %.1f overlay tiles drawn, %.1f defined (%.2f ms), %.1f env groups a flush\n",
            cfg.stats, stats.draws / (double)cfg.stats, stats.triangles / (double)cfg.stats, stats.uploads / (double)cfg.stats,
            stats.overlay_rows / (double)cfg.stats, stats.overlay_defined / (double)cfg.stats, stats.overlay_us / 1000.0 / cfg.stats, stats.env_groups / (double)cfg.stats);
        BrLogPrintf("GLREND: gl1 overlay: %.2f bands read a flush, %u flushes deferred, %u deferred ones drawn before a 3D draw\n",
            stats.bands_read / (double)cfg.stats, stats.deferred, stats.fallbacks);
        stats.draws = stats.triangles = stats.uploads = stats.overlay_rows = stats.overlay_defined = stats.env_groups = 0;
        stats.bands_read = stats.deferred = stats.fallbacks = 0;
        stats.overlay_us = 0;
    }
}

/*
 * Rows of pixels: anything but purple on them / anything different. The
 * locked buffer is read once a flush, row after row (NEON on the MiSTer).
 */
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
#include <arm_neon.h>
static br_uint_32 fold16(uint16x8_t v) {
    uint32x4_t w = vreinterpretq_u32_u16(v);
    uint32x2_t r = vorr_u32(vget_low_u32(w), vget_high_u32(w));
    return vget_lane_u32(r, 0) | vget_lane_u32(r, 1);
}

static br_uint_32 span_not_purple(const br_uint_16* p, int n) {
    uint16x8_t k = vdupq_n_u16(PURPLE), acc = vdupq_n_u16(0);
    br_uint_32 r;
    int x = 0;

    for (; x + 8 <= n; x += 8) {
        acc = vorrq_u16(acc, veorq_u16(vld1q_u16(p + x), k));
    }
    r = fold16(acc);
    for (; x < n; x++) {
        r |= (br_uint_32)(p[x] ^ PURPLE);
    }
    return r;
}

static br_uint_32 span_differs(const br_uint_16* a, const br_uint_16* b, int n) {
    uint16x8_t acc = vdupq_n_u16(0);
    br_uint_32 r;
    int x = 0;

    for (; x + 8 <= n; x += 8) {
        acc = vorrq_u16(acc, veorq_u16(vld1q_u16(a + x), vld1q_u16(b + x)));
    }
    r = fold16(acc);
    for (; x < n; x++) {
        r |= (br_uint_32)(a[x] ^ b[x]);
    }
    return r;
}
#else
static br_uint_32 span_not_purple(const br_uint_16* p, int n) {
    br_uint_32 acc = 0;
    int x;

    for (x = 0; x < n; x++) {
        acc |= (br_uint_32)(p[x] ^ PURPLE);
    }
    return acc;
}

static br_uint_32 span_differs(const br_uint_16* a, const br_uint_16* b, int n) {
    return memcmp(a, b, (size_t)n * 2) != 0;
}
#endif

/*
 * The tile-wise scan (the default; DETHRACE_GL1_SCAN=0: the one above, row by
 * row). The SS1's profile of the overlay (b0a3ac32): span_not_purple 52 %,
 * span_differs 38 %, both waiting on memory and on folding a NEON register
 * into a core register at every 64 pixels (a Cortex-A9 stall). Here a band's
 * rows are read once with an accumulator for each tile, folded once a band,
 * the rows two ahead asked for (pld); the tiles with something on them are
 * compared with their last upload 8 rows at a time, the copy's next rows
 * asked for ahead. Same answers, fewer stalls.
 */
#define SCAN_TILES_MAX 16

static void prefetch_span(const br_uint_16* p, int n) {
    const char* c = (const char*)p;
    int b;

    for (b = 0; b < n * 2; b += 32) {
        __builtin_prefetch(c + b);
    }
}

#if defined(__ARM_NEON) || defined(__ARM_NEON__)
/* on[tx] != 0: something not purple on tile tx (tx0 <= tx < tx1) of the band at row y0, th rows */
static void scan_band_on(const br_uint_16* px, int stride, int y0, int th, int w, int tx0, int tx1, br_uint_32* on) {
    const uint16x8_t k = vdupq_n_u16(PURPLE);
    uint16x8_t acc[SCAN_TILES_MAX];
    br_uint_32 tail[SCAN_TILES_MAX];
    int x0 = tx0 * TILE, x1 = tx1 * TILE < w ? tx1 * TILE : w;
    int tx, y;

    for (tx = tx0; tx < tx1; tx++) {
        acc[tx - tx0] = vdupq_n_u16(0);
        tail[tx - tx0] = 0;
    }
    for (y = 0; y < th; y++) {
        const br_uint_16* row = px + (size_t)(y0 + y) * stride;

        if (y + 2 < th) {
            prefetch_span(row + 2 * (size_t)stride + x0, x1 - x0);
        }
        for (tx = tx0; tx < tx1; tx++) {
            const br_uint_16* p = row + tx * TILE;
            int tw = w - tx * TILE < TILE ? w - tx * TILE : TILE;
            uint16x8_t a = acc[tx - tx0];

            if (tw == TILE) {
                uint16x8_t a0 = vorrq_u16(veorq_u16(vld1q_u16(p), k), veorq_u16(vld1q_u16(p + 8), k));
                uint16x8_t a1 = vorrq_u16(veorq_u16(vld1q_u16(p + 16), k), veorq_u16(vld1q_u16(p + 24), k));
                uint16x8_t a2 = vorrq_u16(veorq_u16(vld1q_u16(p + 32), k), veorq_u16(vld1q_u16(p + 40), k));
                uint16x8_t a3 = vorrq_u16(veorq_u16(vld1q_u16(p + 48), k), veorq_u16(vld1q_u16(p + 56), k));
                a = vorrq_u16(a, vorrq_u16(vorrq_u16(a0, a1), vorrq_u16(a2, a3)));
            } else {
                int x = 0;
                for (; x + 8 <= tw; x += 8) {
                    a = vorrq_u16(a, veorq_u16(vld1q_u16(p + x), k));
                }
                for (; x < tw; x++) {
                    tail[tx - tx0] |= (br_uint_32)(p[x] ^ PURPLE);
                }
            }
            acc[tx - tx0] = a;
        }
    }
    for (tx = tx0; tx < tx1; tx++) {
        on[tx] = fold16(acc[tx - tx0]) | tail[tx - tx0];
    }
}

/* the tile's pixels at a (stride as) against its copy at b (stride bs): 1 if any differs */
static int tile_differs(const br_uint_16* a, int as, const br_uint_16* b, int bs, int tw, int th) {
    int y, r;

    if (tw != TILE) {
        for (y = 0; y < th; y++) {
            if (span_differs(a + (size_t)y * as, b + (size_t)y * bs, tw) != 0) {
                return 1;
            }
        }
        return 0;
    }
    for (y = 0; y < th; y += 8) {
        int ye = y + 8 < th ? y + 8 : th;
        uint16x8_t acc = vdupq_n_u16(0);

        for (r = y; r < ye; r++) {
            const br_uint_16* pa = a + (size_t)r * as;
            const br_uint_16* pb = b + (size_t)r * bs;

            if (r + 8 < th) {
                prefetch_span(pb + 8 * (size_t)bs, TILE);
            }
            acc = vorrq_u16(acc, vorrq_u16(
                vorrq_u16(vorrq_u16(veorq_u16(vld1q_u16(pa), vld1q_u16(pb)), veorq_u16(vld1q_u16(pa + 8), vld1q_u16(pb + 8))),
                    vorrq_u16(veorq_u16(vld1q_u16(pa + 16), vld1q_u16(pb + 16)), veorq_u16(vld1q_u16(pa + 24), vld1q_u16(pb + 24)))),
                vorrq_u16(vorrq_u16(veorq_u16(vld1q_u16(pa + 32), vld1q_u16(pb + 32)), veorq_u16(vld1q_u16(pa + 40), vld1q_u16(pb + 40))),
                    vorrq_u16(veorq_u16(vld1q_u16(pa + 48), vld1q_u16(pb + 48)), veorq_u16(vld1q_u16(pa + 56), vld1q_u16(pb + 56))))));
        }
        if (fold16(acc) != 0) {
            return 1;
        }
    }
    return 0;
}
#else
static void scan_band_on(const br_uint_16* px, int stride, int y0, int th, int w, int tx0, int tx1, br_uint_32* on) {
    const br_uint_64 k = 0xF81FF81FF81FF81Full;
    br_uint_64 acc[SCAN_TILES_MAX];
    int x0 = tx0 * TILE, x1 = tx1 * TILE < w ? tx1 * TILE : w;
    int tx, y, x;

    for (tx = tx0; tx < tx1; tx++) {
        acc[tx - tx0] = 0;
    }
    for (y = 0; y < th; y++) {
        const br_uint_16* row = px + (size_t)(y0 + y) * stride;

        if (y + 2 < th) {
            prefetch_span(row + 2 * (size_t)stride + x0, x1 - x0);
        }
        for (tx = tx0; tx < tx1; tx++) {
            const br_uint_16* p = row + tx * TILE;
            int tw = w - tx * TILE < TILE ? w - tx * TILE : TILE;
            br_uint_64 a = acc[tx - tx0], v;

            for (x = 0; x + 4 <= tw; x += 4) {
                memcpy(&v, p + x, 8);
                a |= v ^ k;
            }
            for (; x < tw; x++) {
                a |= (br_uint_64)(p[x] ^ PURPLE);
            }
            acc[tx - tx0] = a;
        }
    }
    for (tx = tx0; tx < tx1; tx++) {
        on[tx] = acc[tx - tx0] != 0;
    }
}

static int tile_differs(const br_uint_16* a, int as, const br_uint_16* b, int bs, int tw, int th) {
    int y;

    for (y = 0; y < th; y++) {
        if (memcmp(a + (size_t)y * as, b + (size_t)y * bs, (size_t)tw * 2) != 0) {
            return 1;
        }
    }
    return 0;
}
#endif

/*
 * Which bands of tiles (TILE rows) the game wrote since the last flush: after a
 * flush the buffer is all purple and read-only; the game's first write into a
 * band faults, the handler makes the band writable and notes it, and the next
 * flush reads only the bands noted (the rest are purple). Reading the whole
 * 640 x 480 buffer took the SS1 about 3 ms a flush, twice a frame (the game
 * flushes before the pratcam and at the swap); a race writes 3 to 5 of its 8
 * bands a flush. A fault for each page written cost more than reading it all
 * (some 100 pages a frame, about 30 us each). DETHRACE_GL1_TRACK=0: read it all.
 */
#define TRACK_BANDS_MAX 64

static struct {
    br_uint_8* base;
    size_t size, page, band_bytes;
    int on, armed, bands;
    volatile br_uint_8 written[TRACK_BANDS_MAX];
    int w, h, stride;
    struct sigaction old;
} wt;

/* band b's bytes, widened to whole pages: [*lo, *hi) */
static void wt_band_pages(int b, size_t* lo, size_t* hi) {
    *lo = (size_t)b * wt.band_bytes / wt.page * wt.page;
    *hi = ((size_t)(b + 1) * wt.band_bytes + wt.page - 1) / wt.page * wt.page;
    if (*hi > wt.size) {
        *hi = wt.size;
    }
}

static void wt_handler(int sig, siginfo_t* si, void* ctx) {
    br_uint_8* a = (br_uint_8*)si->si_addr;

    (void)sig;
    (void)ctx;
    if (wt.armed && a >= wt.base && a < wt.base + wt.size) {
        int b = (int)((size_t)(a - wt.base) / wt.band_bytes);
        size_t lo, hi, i;

        if (b >= wt.bands) {
            b = wt.bands - 1;
        }
        wt_band_pages(b, &lo, &hi);
        mprotect(wt.base + lo, hi - lo, PROT_READ | PROT_WRITE);
        /* the bands on those pages: all writable now */
        for (i = lo / wt.band_bytes; i < (size_t)wt.bands && i * wt.band_bytes < hi; i++) {
            wt.written[i] = 1;
        }
        return;
    }
    /* not ours: the handler before ours takes the fault when it comes again */
    sigaction(SIGSEGV, &wt.old, NULL);
}

static void overlay_remember_back(br_device_pixelmap* back);

void* GL1_AllocLocked(br_device_pixelmap* self) {
    size_t size = (size_t)self->pm_height * self->pm_row_bytes;
    const char* env = getenv("DETHRACE_GL1_TRACK");
    struct sigaction sa;
    void* p;

    overlay_remember_back(self);
    wt.w = self->pm_width;
    wt.h = self->pm_height;
    wt.stride = self->pm_row_bytes / 2;
    wt.page = (size_t)sysconf(_SC_PAGESIZE);
    if (env != NULL && atoi(env) == 0) {
        return BrMemAllocate(size, BR_MEMORY_PIXELS);
    }
    wt.size = (size + wt.page - 1) / wt.page * wt.page;
    wt.band_bytes = (size_t)TILE * self->pm_row_bytes;
    wt.bands = (self->pm_height + TILE - 1) / TILE;
    if (wt.bands > TRACK_BANDS_MAX) {
        return BrMemAllocate(size, BR_MEMORY_PIXELS);
    }
    p = mmap(NULL, wt.size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) {
        return BrMemAllocate(size, BR_MEMORY_PIXELS);
    }
    memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = wt_handler;
    sa.sa_flags = SA_SIGINFO | SA_RESTART;
    sigemptyset(&sa.sa_mask);
    if (sigaction(SIGSEGV, &sa, &wt.old) != 0) {
        munmap(p, wt.size);
        return BrMemAllocate(size, BR_MEMORY_PIXELS);
    }
    wt.base = p;
    wt.on = 1;
    BrLogPrintf("GLREND: gl1 writes to the locked buffer tracked in %d bands\n", wt.bands);
    return p;
}

/*
 * A band of tiles (TILE rows): which tiles have anything on them (one pass
 * along the rows), then for those whether their pixels are the ones their
 * texture holds: state 0 the same, 1 nothing on it (the texture and the copy
 * stay, for when the same comes back: the game flushes twice a frame, the
 * second time with nothing drawn), 2 new, copied over. Tiles tx0 to tx1 - 1.
 */
static void band_states(const br_uint_16* px, int stride, int ty, int w, int h, int tx0, int tx1, br_uint_8* state) {
    br_uint_32 on[TILES_MAX / 4];
    int y0 = ty * TILE, th = h - y0 < TILE ? h - y0 : TILE;
    int tx, y;
    int tilewise = cfg.scan && tx1 - tx0 <= SCAN_TILES_MAX;

    if (tilewise) {
        scan_band_on(px, stride, y0, th, w, tx0, tx1, on);
    } else {
        for (tx = tx0; tx < tx1; tx++) {
            on[tx] = 0;
        }
        for (y = 0; y < th; y++) {
            const br_uint_16* row = px + (size_t)(y0 + y) * stride;
            for (tx = tx0; tx < tx1; tx++) {
                int x0 = tx * TILE, tw = w - x0 < TILE ? w - x0 : TILE;
                on[tx] |= span_not_purple(row + x0, tw);
            }
        }
    }
    stats.bands_read++;
    for (tx = tx0; tx < tx1; tx++) {
        int x0 = tx * TILE, tw = w - x0 < TILE ? w - x0 : TILE;

        if (on[tx] == 0) {
            state[tx] = 1;
            continue;
        }
        if (tilewise) {
            y = tile_differs(px + (size_t)y0 * stride + x0, stride, ov.prev + (size_t)y0 * ov.w + x0, ov.w, tw, th) ? 0 : th;
        } else {
            for (y = 0; y < th; y++) {
                if (span_differs(px + (size_t)(y0 + y) * stride + x0, ov.prev + (size_t)(y0 + y) * ov.w + x0, tw) != 0) {
                    break;
                }
            }
        }
        if (y == th) {
            state[tx] = 0;
            continue;
        }
        for (y = 0; y < th; y++) {
            memcpy(ov.prev + (size_t)(y0 + y) * ov.w + x0, px + (size_t)(y0 + y) * stride + x0, (size_t)tw * 2);
        }
        state[tx] = 2;
    }
}

/* converts the tile (purple: alpha 0), defines its texture anew; 0 when it is all purple */
static int tile_define(GLuint tex, const br_uint_16* px, int stride, int x0, int y0, int tw, int th) {
    int pw = pot(tw), ph = pot(th), x, y, any = 0;
    br_uint_32* out = grow(&scratch_texels, &scratch_texels_size, (size_t)pw * ph * 4);

    for (y = 0; y < th; y++) {
        const br_uint_16* src = px + (size_t)(y0 + y) * stride + x0;
        br_uint_32* dst = out + (size_t)y * pw;
        for (x = 0; x < tw; x++) {
            br_uint_32 c = src[x];
            if (c == PURPLE) {
                dst[x] = 0;
            } else {
                br_uint_32 r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
                dst[x] = (r << 3 | r >> 2) | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2) << 16 | 0xff000000u;
                any = 1;
            }
        }
        for (; x < pw; x++) {
            dst[x] = 0;
        }
    }
    if (!any) {
        return 0;
    }
    for (; y < ph; y++) {
        memset(out + (size_t)y * pw, 0, (size_t)pw * 4);
    }
    bind_texture(tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, pw, ph, 0, GL_RGBA, GL_UNSIGNED_BYTE, out);
    stats.overlay_defined++;
    return 1;
}

/*
 * One flush a frame (DETHRACE_GL1_ONEFLUSH, the default). In a race the game
 * flushes before the pratcam (graphics.c: the pratcam, a 3D model since the
 * 3dfx patch, is drawn over the 2D under it) and at the swap; between them it
 * draws 3D quads over the 2D (the pratcam; DeviouslyDimRectangle, a headup's
 * dimmed background) and the 2D that goes over those (the pratcam's frame, the
 * headups, the instruments). The bands it writes before (the damage screen,
 * the cockpit) and after the first flush are mostly the same ones, read twice.
 *
 * Here the first flush is left owed (GL1_OVERLAY_DEFER, from the game through
 * mister.c): the bands written so far are noted ("owed bands", the only ones
 * that can hold the 2D from before) and made read-only, so that a write after
 * it shows (wt.written). Before each of those 3D quads the game gives its
 * rectangle (GL1_OVERLAY_UNDER) and the tiles of owed bands under it are
 * flushed, as the first flush would have drawn them: a band not written since
 * holds only the 2D from before. Everything else goes with the swap's flush,
 * which reads each band once. The 2D is opaque (alpha test), so the picture is
 * the same pixel for pixel. If an owed band under a quad was written since, or
 * a 3D draw comes without a rectangle, all that is owed is flushed before it
 * (the old picture unless what was drawn since lies under that quad), counted
 * in the stats line; the benchmark races have none.
 */
static struct {
    br_device_pixelmap* back; /* the back buffer (the tracked one) */
    int owed;                 /* the flush before the pratcam left for later */
    int under_done;           /* the next 3D draw's tiles are flushed (its rectangle came) */
    br_uint_8 owed_band[TRACK_BANDS_MAX]; /* written before that flush: still to be read */
    br_uint_8 streak[TRACK_BANDS_MAX];    /* flushes in a row the band was written with something on it */
} of;

/*
 * One pass over the bands written: tiles tx0..tx1 - 1 of bands ty0..ty1 - 1
 * read, defined anew where they changed, drawn where something is on them and
 * made purple again. *set: the overlay's GL state is set.
 */
static void overlay_pass(br_device_pixelmap* screen, br_uint_16* px, int stride, int w, int h,
    int tx0, int tx1, int ty0, int ty1, int* set, br_uint_8* band_drawn) {
    int tx, ty;
    int vx, vy;
    float mx, my;

    for (ty = ty0; ty < ty1; ty++) {
        br_uint_8 state[TILES_MAX / 4];

        if (wt.armed && px == (br_uint_16*)wt.base && ty < wt.bands && !wt.written[ty] && !of.owed_band[ty]) {
            /* not written since the last flush: all purple, nothing on it to draw */
            continue;
        }
        band_states(px, stride, ty, w, h, tx0, tx1, state);
        for (tx = tx0; tx < tx1; tx++) {
            int i = ty * ov.nx + tx;
            int x0 = tx * TILE, y0 = ty * TILE;
            int tw = w - x0 < TILE ? w - x0 : TILE, th = h - y0 < TILE ? h - y0 : TILE;
            int y;

            switch (state[tx]) {
            case 0:
                /* as the texture has it (it was drawn the last time it had anything) */
                ov.drawn[i] = ov.defined[i];
                break;
            case 1:
                ov.drawn[i] = 0;
                break;
            default:
                ov.drawn[i] = ov.defined[i] = (br_uint_8)tile_define(ov.tex[i], px, stride, x0, y0, tw, th);
                break;
            }
            if (!ov.drawn[i]) {
                continue;
            }
            if (band_drawn != NULL) {
                band_drawn[ty] = 1;
            }
            if (!*set) {
                /* the window, orthographic, no depth, fog, blend or planes */
                *set = 1;
                DevicePixelmapGLGetViewport(screen, &vx, &vy, &mx, &my);
                glViewport(vx, vy, (GLsizei)(screen->pm_width * mx), (GLsizei)(screen->pm_height * my));
                matrix_mode(GL_PROJECTION);
                glLoadIdentity();
                glOrtho(0.0, w, h, 0.0, -1.0, 1.0);
                gs.projection_valid = 0;
                matrix_mode(GL_MODELVIEW);
                glLoadIdentity();
                gs.modelview_valid = 0;
                if (!gs.tex_matrix_identity) {
                    matrix_mode(GL_TEXTURE);
                    glLoadIdentity();
                    matrix_mode(GL_MODELVIEW);
                    gs.tex_matrix_identity = 1;
                }
                while (planes_on > 0) {
                    planes_on--;
                    glDisable(GL_CLIP_PLANE0 + planes_on);
                }
                cap(GL_DEPTH_TEST, 0, &gs.depth_test);
                cap(GL_BLEND, 0, &gs.blend_on);
                cap(GL_FOG, 0, &gs.fog_on);
                cap(GL_TEXTURE_2D, 1, &gs.texture_on);
                cap(GL_ALPHA_TEST, 1, &gs.alpha_test);
                texture_env(1, 1.0f);
                if (gs.colour_mask != 1) {
                    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
                    gs.colour_mask = 1;
                }
                client(GL_COLOR_ARRAY, 0, &gs.colour_array);
                client(GL_TEXTURE_COORD_ARRAY, 1, &gs.texcoord_array);
                glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
                /* all the tiles' quads in one pair of arrays, set once */
                glVertexPointer(2, GL_FLOAT, 0, ov.verts);
                glTexCoordPointer(2, GL_FLOAT, 0, ov.tcs);
            }
            bind_texture(ov.tex[i]);
            glDrawArrays(GL_TRIANGLE_FAN, i * 4, 4);
            stats.overlay_rows++;
            /* purple again for the next frame */
            for (y = 0; y < th; y++) {
                _MemFill_A((char*)(px + (size_t)(y0 + y) * stride + x0), 0, tw, 2, PURPLE);
            }
        }
    }
}

/* bands made read-only in runs (one mprotect() for each run with DETHRACE_GL1_BATCH); 0 if one failed */
static int protect_bands(const br_uint_8* which) {
    int b, ok = 1, run = -1;

    for (b = 0; b <= wt.bands; b++) {
        int protect = b < wt.bands && which[b];

        if (protect && cfg.batch) {
            if (run < 0) {
                run = b;
            }
            continue;
        }
        if (run >= 0) {
            size_t lo, hi, lo2, hi2;
            wt_band_pages(run, &lo, &hi2);
            wt_band_pages(b - 1, &lo2, &hi);
            ok &= mprotect(wt.base + lo, hi - lo, PROT_READ) == 0;
            run = -1;
        }
        if (protect) {
            size_t lo, hi;
            wt_band_pages(b, &lo, &hi);
            ok &= mprotect(wt.base + lo, hi - lo, PROT_READ) == 0;
        }
    }
    return ok;
}

static void overlay_flush(br_device_pixelmap* screen, br_device_pixelmap* back) {
    br_uint_16* px = back->asBack.lockedPixels;
    int w = back->pm_width, h = back->pm_height;
    int stride = back->pm_row_bytes / 2;
    int set = 0;
    br_uint_8 band_drawn[TRACK_BANDS_MAX];
    br_uint_64 t0;

    t0 = gl1_micros();
    if (px != NULL && px == (br_uint_16*)wt.base) {
        /* the whole buffer, whichever pixelmap on it is flushed */
        w = wt.w;
        h = wt.h;
        stride = wt.stride;
    }
    if (px == NULL || !overlay_setup(w, h)) {
        overlay_stats();
        return;
    }
    memset(band_drawn, 0, sizeof(band_drawn));
    overlay_pass(screen, px, stride, w, h, 0, ov.nx, 0, ov.ny, &set, band_drawn);
    of.owed = 0;
    of.under_done = 0;
    memset(of.owed_band, 0, sizeof(of.owed_band));
    if (wt.on && px == (br_uint_16*)wt.base) {
        /*
         * All purple again: read-only until the game writes (the bands written
         * are writable now). With DETHRACE_GL1_BATCH (the default) in one
         * mprotect() for each run of bands; with two flushes a frame
         * (DETHRACE_GL1_ONEFLUSH=0) a band written with something on it at 4
         * flushes in a row also stays writable (read at every flush without
         * the fault) until a flush finds nothing on it.
         */
        br_uint_8 protect[TRACK_BANDS_MAX];
        int b, ok;

        for (b = 0; b < wt.bands; b++) {
            protect[b] = !wt.armed || wt.written[b];
            if (cfg.batch && !cfg.oneflush && wt.armed) {
                of.streak[b] = wt.written[b] && band_drawn[b] ? (br_uint_8)(of.streak[b] < 255 ? of.streak[b] + 1 : 255) : 0;
                if (of.streak[b] >= 4) {
                    /* hot: stays writable, read at the next flush */
                    protect[b] = 0;
                    continue;
                }
            }
            wt.written[b] = 0;
        }
        ok = protect_bands(protect);
        wt.armed = ok;
        if (!ok) {
            /* read it all at every flush from now on */
            mprotect(wt.base, wt.size, PROT_READ | PROT_WRITE);
            wt.on = 0;
        }
    }
    stats.overlay_us += gl1_micros() - t0;
    overlay_stats();
    GL_CHECK_ERROR();
}

void GL1_DrawOverlay(br_device_pixelmap* screen, br_device_pixelmap* back) {
    overlay_flush(screen, back);
}

/* all that is owed, before a 3D draw it may lie under (the viewport as it was) */
static void overlay_owed_all(void) {
    GLint vp[4];

    glGetIntegerv(GL_VIEWPORT, vp);
    overlay_flush(of.back->screen, of.back);
    stats.fallbacks++;
    glViewport(vp[0], vp[1], vp[2], vp[3]);
}

/*
 * From the game (mister.c sets gPD_overlay_hook): GL1_OVERLAY_DEFER, the flush
 * before the pratcam, returns 1 when it is left owed (the game then doesn't
 * flush); GL1_OVERLAY_UNDER (x, y, w, h), before a 3D quad is drawn over the 2D
 * (the pratcam, a dimmed rectangle): the owed tiles under it flushed.
 */
int GL1_OverlayHook(int op, int x, int y, int w, int h) {
    br_uint_16* px;

    if (!cfg.oneflush || of.back == NULL || (px = of.back->asBack.lockedPixels) == NULL) {
        return 0;
    }
    if (op == GL1_OVERLAY_DEFER) {
        br_uint_8 protect[TRACK_BANDS_MAX];
        int b;

        if (of.owed) {
            return 1;
        }
        if (!wt.on || !wt.armed || px != (br_uint_16*)wt.base) {
            /* which bands hold the 2D so far is known only with the write tracking */
            return 0;
        }
        for (b = 0; b < wt.bands; b++) {
            of.owed_band[b] = protect[b] = wt.written[b];
            wt.written[b] = 0;
        }
        if (!protect_bands(protect)) {
            /* as GL1_DrawOverlay would: read it all from now on */
            mprotect(wt.base, wt.size, PROT_READ | PROT_WRITE);
            wt.on = wt.armed = 0;
            for (b = 0; b < wt.bands; b++) {
                wt.written[b] = 1;
            }
        }
        of.owed = 1;
        of.under_done = 0;
        stats.deferred++;
        /* counted as the flush it stands for (the stats are a flush's) */
        overlay_stats();
        return 1;
    }
    if (op == GL1_OVERLAY_UNDER && of.owed) {
        /* the tiles under the rectangle (a pixel more all round) */
        int tx0 = (x - 1) / TILE, tx1 = (x + w + 1) / TILE + 1;
        int ty0 = (y - 1) / TILE, ty1 = (y + h + 1) / TILE + 1;
        int ty, mixed = 0, set = 0;
        br_uint_64 t0 = gl1_micros();

        tx0 = tx0 < 0 ? 0 : tx0;
        ty0 = ty0 < 0 ? 0 : ty0;
        tx1 = tx1 > ov.nx ? ov.nx : tx1;
        ty1 = ty1 > ov.ny ? ov.ny : ty1;
        for (ty = ty0; ty < ty1; ty++) {
            mixed |= of.owed_band[ty] && wt.written[ty];
        }
        if (mixed || !wt.on) {
            /* written since: what is from before is not known apart */
            overlay_owed_all();
            return 1;
        }
        for (ty = ty0; ty < ty1 && tx0 < tx1; ty++) {
            if (of.owed_band[ty]) {
                overlay_pass(of.back->screen, px, wt.stride, wt.w, wt.h, tx0, tx1, ty, ty + 1, &set, NULL);
            }
        }
        if (set) {
            /* the 3D draw sets its own viewport after this (renderer.c) */
            gs.projection_valid = 0;
        }
        stats.overlay_us += gl1_micros() - t0;
        of.under_done = 1;
        return 1;
    }
    return 0;
}

/* a 3D draw is starting: if 2D is owed and the game gave no rectangle for it, all of it first */
static void overlay_owed_before_3d(void) {
    if (!of.owed) {
        return;
    }
    if (of.under_done) {
        of.under_done = 0;
        return;
    }
    overlay_owed_all();
}

/* the back buffer the hook flushes (GL1_AllocLocked) */
static void overlay_remember_back(br_device_pixelmap* back) {
    of.back = back;
    of.owed = 0;
    of.under_done = 0;
    memset(of.owed_band, 0, sizeof(of.owed_band));
}

static void overlay_forget_back(br_device_pixelmap* back) {
    if (back != NULL && back == of.back) {
        overlay_remember_back(NULL);
    }
}
