/*
 * glrend's fixed-function path (BRENDER_GL1): OpenGL 1.3/1.4 without shaders,
 * framebuffer objects or buffer objects, for the Pinedra GPU core on the MiSTer
 * (its driver is OpenGL 1.4) and, to test it, Mesa with a compatibility context
 * on a PC. Modeled on the same path of Dethrace's glrend
 * (games/Carmageddon/dethrace/dethrace/lib/BRender-v1.3.2/drivers/glrend/gl1rend.c),
 * fitted to this tree: the shared code (drivers/commonrend) fills the shader's
 * uniform block (shader_data_model) as for the shader build, and this file
 * turns that block into fixed-function state.
 *
 * | brender.vert/frag.glsl                       | here                                          |
 * |----------------------------------------------|-----------------------------------------------|
 * | texel x vertex colour (lit or prelit)        | GL_COMBINE RGB = texture x primary colour     |
 * | lit, no lights: base x ka                    | primary = base x ka (a constant)              |
 * | lit, lights (they are compiled out)          | primary = the surface colour                  |
 * | prelit: the vertex colours                   | a colour array                                |
 * | no colour map: the surface colour as texel   | no texture, the colour worked out here        |
 * | colour key: black texels discarded           | black converted to alpha 0, alpha test > 0    |
 * | texture alpha (ARGB 4444) x alpha            | GL_COMBINE alpha = constant x texture         |
 * | linear fog, fog_min .. fog_max in view z     | GL_LINEAR fog                                 |
 * | environment maps (per pixel)                 | per vertex on the CPU (as softrend)           |
 * | clip planes in BRender's screen space        | glClipPlane in eye space                      |
 * | cull by the material, front faces clockwise  | glCullFace, glFrontFace                       |
 * | depth offset (gScreenZOffset)                | glPolygonOffset                               |
 * | blended groups after the opaque ones, sorted | the same queue, with the state kept per draw  |
 * | back buffers: FBOs at a render scale         | the window's back buffer, one to one          |
 * | CPU pixels: a 565 overlay, magenta = nothing | tiles of 64 x 64 drawn on, RGBA textures      |
 *
 * Not here: depth clamp (GL 3.2: the sky's far band), BRender's built-in font
 * text on a device pixelmap, wireframe, copies from one back buffer to another.
 * State is cached to keep the calls into Pinedra's driver few.
 * WindyCityJess, 2026-12-29.
 */
#include "brassert.h"
#include "drv.h"
#include "commonrend.h"
#include "brgl_display.h"
#include "transparency.h"
#include "core/v1db/custsupt.h"

#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#define OVERLAY_KEY BR_COLOUR_565(31, 0, 31)

/*
 * The stand-ins for glad (gl1/glad/glad.h)
 */
struct gladGLversionStruct GLVersion;

typedef void (*gl1_generate_mipmap_fn)(GLenum target);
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
 * What video.c gives the driver besides its shaders
 */
HVIDEO VIDEO_Open(HVIDEO hVideo, const char* vertShader, const char* fragShader) {
    (void)vertShader;
    (void)fragShader;
    if (hVideo == NULL) {
        return NULL;
    }
    memset(hVideo, 0, sizeof(*hVideo));
    return hVideo;
}

void VIDEO_Close(HVIDEO hVideo) {
    (void)hVideo;
}

br_error VIDEOI_BrPixelmapGetTypeDetails(br_uint_8 pmType, GLint* internalFormat, GLenum* format, GLenum* type,
    GLsizeiptr* elemBytes, br_boolean* blended) {
    br_boolean is_blended = BR_FALSE;

    /* every texture goes up as RGBA 8888 here (GL1_UpdateTexture); what matters is the size of an element */
    *internalFormat = GL_RGBA;
    *format = GL_RGBA;
    *type = GL_UNSIGNED_BYTE;
    switch (pmType) {
    case BR_PMT_RGB_555:
    case BR_PMT_RGB_565:
    case BR_PMT_BGR_555:
    case BR_PMT_DEPTH_16:
        *elemBytes = 2;
        break;
    case BR_PMT_RGBA_4444:
    case BR_PMT_ARGB_4444:
        *elemBytes = 2;
        is_blended = BR_TRUE;
        break;
    case BR_PMT_INDEX_8:
    case BR_PMT_RGBX_888:
        *elemBytes = 4;
        break;
    case BR_PMT_RGBA_8888:
        *elemBytes = 4;
        is_blended = BR_TRUE;
        break;
    case BR_PMT_RGB_888:
        *elemBytes = 3;
        break;
    case BR_PMT_RGB_332:
    case BR_PMT_DEPTH_8:
        *elemBytes = 1;
        break;
    default:
        BR_FATAL1("GLREND: Unsupported BRender texture format %d.", pmType);
        return BRE_FAIL;
    }
    if (blended != NULL) {
        *blended = is_blended;
    }
    return BRE_OK;
}

void VIDEOI_BrRectToGL(const br_pixelmap* pm, br_rectangle* r) {
    br_rectangle out;

    PixelmapRectangleClip(&out, r, (br_pixelmap*)pm);
    *r = out;
    r->y = pm->height - r->h - r->y;
}

void VIDEOI_BrRectToUVs(const br_pixelmap* pm, const br_rectangle* r, float* x0, float* y0, float* x1, float* y1) {
    *x0 = (float)r->x / (float)pm->width;
    *y0 = (float)r->y / (float)pm->height;
    *x1 = (float)(r->x + r->w) / (float)pm->width;
    *y1 = (float)(r->y + r->h) / (float)pm->height;
}

br_matrix4* VIDEOI_D3DtoGLProjection(br_matrix4* m) {
    m->m[0][2] = -m->m[0][2];
    m->m[1][2] = -m->m[1][2];
    m->m[2][2] = -m->m[2][2];
    m->m[3][2] = -m->m[3][2];
    return m;
}

/* the batches of small opaque groups (batch_add): how many states at once, and the size of one */
#define BATCH_SLOTS 256
#define BATCH_VERTICES 1024
#define BATCH_INDICES 4096

/*
 * Settings from the environment (read once)
 */
static struct {
    int mipmaps; /* C2_GL1_MIPMAPS=0: level 0 only */
    int filter;  /* C2_GL1_FILTER=nearest|linear: overrides the game's choice */
    int fog;     /* C2_GL1_FOG=0: none */
    int stats;   /* C2_GL1_STATS=n: a line every n frames */
    int queue;   /* C2_GL1_SORT=0: blended groups drawn where they come */
    int direct;        /* C2_GL1_DIRECT=0: a whole-screen picture goes through the overlay like any other 2D */
    int batch;         /* C2_GL1_BATCH=n: groups up to n vertices are drawn together; 0 (as it comes): every group its own draw */
    int skip_same;     /* C2_GL1_SAME=0: a map marked updated is sent again even with the same picture */
    int dynamic_nomip; /* C2_GL1_DYNMIP=1: a map that keeps changing gets mipmaps at every upload */
} cfg;

static struct {
    br_uint_32 frames, draws, triangles, uploads, same, queued, env_groups, batched;
    br_uint_32 batch_draws, batch_projections, batch_ordered; /* batches sent; sent early for a new projection, for a draw that has its place */
    br_uint_32 flushes, tiles_drawn, tiles_defined, bands_read, direct;
} stats;

/*
 * What the GL state is known to be. -1: not known.
 */
static struct {
    GLuint texture;
    int texture_on;
    int blend_on;
    GLenum blend_src, blend_dst;
    int alpha_test;
    int fog_on;
    GLfloat fog_start, fog_end;
    GLfloat fog_colour[3];
    int depth_test;
    int depth_mask;
    GLenum depth_func;
    int colour_mask;
    int alpha_modulate;
    GLfloat env_alpha;
    int colour_array;
    int texcoord_array;
    int tex_matrix_identity;
    int cull;
    GLenum front;
    GLfloat z_offset;
    int z_offset_on;
    GLfloat projection[16];
    GLfloat modelview[16];
    int projection_valid;
    int modelview_valid;
    GLenum matrix_mode;
} gs;

static int planes_on;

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

/* the texture environment: RGB texture x primary; alpha the constant, x the texel's where it has one or is keyed */
static void texture_env(int modulate, GLfloat alpha) {
    if (gs.alpha_modulate != modulate) {
        glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_ALPHA, modulate ? GL_MODULATE : GL_REPLACE);
        gs.alpha_modulate = modulate;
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

static void depth_mask(int on) {
    if (gs.depth_mask != on) {
        glDepthMask(on ? GL_TRUE : GL_FALSE);
        gs.depth_mask = on;
    }
}

static void reset_state(void) {
    memset(&gs, 0, sizeof(gs));
    gs.texture = (GLuint)-1;
    gs.texture_on = -1;
    gs.blend_on = -1;
    gs.alpha_test = -1;
    gs.fog_on = -1;
    gs.fog_start = -1.0f;
    gs.fog_colour[0] = -1.0f;
    gs.depth_test = -1;
    gs.depth_mask = -1;
    gs.colour_mask = -1;
    gs.alpha_modulate = -1;
    gs.env_alpha = -1.0f;
    gs.colour_array = -1;
    gs.texcoord_array = -1;
    gs.cull = -1;
    gs.z_offset_on = -1;
    gs.z_offset = 1e30f;
}

void GL1_Begin(br_device_pixelmap* screen) {
    const char* env;

    (void)screen;
    env = getenv("C2_GL1_MIPMAPS");
    cfg.mipmaps = env == NULL || atoi(env) != 0;
    env = getenv("C2_GL1_FILTER");
    cfg.filter = env == NULL ? 0 : (strcmp(env, "nearest") == 0 ? 1 : strcmp(env, "linear") == 0 ? 2 : 0);
    env = getenv("C2_GL1_FOG");
    cfg.fog = env == NULL || atoi(env) != 0;
    env = getenv("C2_GL1_STATS");
    cfg.stats = env != NULL ? atoi(env) : 0;
    env = getenv("C2_GL1_SORT");
    cfg.queue = env == NULL || atoi(env) != 0;
    env = getenv("C2_GL1_DIRECT");
    cfg.direct = env == NULL || atoi(env) != 0;
    env = getenv("C2_GL1_BATCH");
    /* off unless asked for: measured on the SS1 in one and the same scene it saved a third to two thirds of the
     * draws and no time (17.5 to 18.1 ms a frame one by one, 18.1 to 18.4 together at 2,000 triangles; 51.7 either
     * way at 13,000 with 1,517 against 518 draws) */
    cfg.batch = env == NULL ? 0 : atoi(env);
    if (cfg.batch > BATCH_VERTICES) {
        cfg.batch = BATCH_VERTICES;
    }
    env = getenv("C2_GL1_SAME");
    cfg.skip_same = env == NULL || atoi(env) != 0;
    env = getenv("C2_GL1_DYNMIP");
    cfg.dynamic_nomip = env == NULL || atoi(env) == 0;

    BrLogPrintf("GLREND: fixed-function path (GL 1.x): mipmaps %s, glGenerateMipmap %s\n", cfg.mipmaps ? "on" : "off",
        p_glGenerateMipmap ? "yes" : "no (GL_GENERATE_MIPMAP)");

    glDisable(GL_LIGHTING);
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    glShadeModel(GL_SMOOTH);
    glAlphaFunc(GL_GREATER, 0.0f);
    glFogi(GL_FOG_MODE, GL_LINEAR);
    glHint(GL_FOG_HINT, GL_NICEST);
    glCullFace(GL_BACK);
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
 * Textures. Everything goes up as RGBA 8888, converted on the CPU: 8-bit maps
 * with the palette, when they are first drawn and whenever the palette changed
 * since; 565 and ARGB 4444 when BRender hands them over. Maps without an alpha
 * of their own get alpha 0 where they are black, for the colour key.
 */
/* a hash of the texels, four bytes at a time (FNV-1a over words: fast, and a miss only costs an upload) */
static br_uint_32 texel_hash(const br_uint_8* rgba, size_t n_pixels) {
    const br_uint_32* p = (const br_uint_32*)rgba;
    br_uint_32 h = 2166136261u;
    size_t i;

    for (i = 0; i < n_pixels; i++) {
        h = (h ^ p[i]) * 16777619u;
    }
    return h;
}

static void upload_rgba(br_buffer_stored* buf, const br_uint_8* rgba, int w, int h) {
    int mipmaps = cfg.mipmaps;

    /* Streamlined after the first measurements on the SS1 (2026-12-29: two uploads of about 60 KB every frame of a
     * race, each with its mipmaps made by the driver):
     * - the same picture as the texture already holds is not sent again (the game marks its maps updated every
     *   frame, changed or not). C2_GL1_SAME=0: always sent.
     * - a map that has changed more than a few times is one the game animates: it goes up without mipmaps, which
     *   the driver would make anew each time. C2_GL1_DYNMIP=1: with them. */
    if (cfg.skip_same || cfg.dynamic_nomip) {
        br_uint_32 hash = texel_hash(rgba, (size_t)w * h);

        if (cfg.skip_same && buf->gl_tex != 0 && buf->gl1_uploads != 0 && buf->gl1_hash == hash && buf->gl1_w == w && buf->gl1_h == h) {
            stats.same++;
            return;
        }
        buf->gl1_hash = hash;
        buf->gl1_w = (br_uint_16)w;
        buf->gl1_h = (br_uint_16)h;
    }
    buf->gl1_uploads++;
    if (cfg.dynamic_nomip && buf->gl1_uploads > 4) {
        mipmaps = 0;
    }
    if (cfg.stats > 0 && buf->gl1_uploads == 40) {
        BrLogPrintf("GLREND: gl1: a map that keeps changing: '%s' %dx%d\n",
            buf->source != NULL && buf->source->identifier != NULL ? buf->source->identifier : "?", w, h);
    }
    if (buf->gl_tex == 0) {
        glGenTextures(1, &buf->gl_tex);
    }
    bind_texture(buf->gl_tex);
    /* filters before the image: Pinedra's one-pass upload wants one without mipmaps set first */
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    if (p_glGenerateMipmap == NULL) {
        glTexParameteri(GL_TEXTURE_2D, GL_GENERATE_MIPMAP, mipmaps ? GL_TRUE : GL_FALSE);
    }
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    if (mipmaps && p_glGenerateMipmap != NULL) {
        p_glGenerateMipmap(GL_TEXTURE_2D);
    }
    buf->gl1_mipmaps = mipmaps;
    buf->gl1_min_filter = GL_LINEAR;
    buf->gl1_mag_filter = GL_LINEAR;
    stats.uploads++;
}

static void upload_indexed(br_buffer_stored* buf) {
    br_pixelmap* pm = buf->source;
    const br_uint_32* palette = buf->palette_pointer != NULL ? (const br_uint_32*)buf->palette_pointer->entries : NULL;
    br_uint_32 lut[256];
    br_uint_8* out;
    int x, y, w = pm->width, h = pm->height;

    /* a pixelmap's own palette goes before the device's (the cutscenes' frames; v1model.c of the shader build) */
    if (pm->map != NULL && pm->map->pixels != NULL && pm->map->type == BR_PMT_RGBX_888 && pm->map->width * pm->map->height >= 256) {
        palette = (const br_uint_32*)pm->map->pixels;
    }
    if (palette == NULL) {
        return;
    }
    for (x = 0; x < 256; x++) {
        br_colour c = palette[x];
        br_uint_32 rgb = (br_uint_32)BR_RED(c) | (br_uint_32)BR_GRN(c) << 8 | (br_uint_32)BR_BLU(c) << 16;
        lut[x] = rgb | (rgb != 0 ? 0xff000000u : 0u);
    }
    out = grow(&scratch_texels, &scratch_texels_size, (size_t)w * h * 4);
    for (y = 0; y < h; y++) {
        const br_uint_8* src = (const br_uint_8*)pm->pixels + (size_t)(pm->base_y + y) * pm->row_bytes + pm->base_x;
        br_uint_32* dst = (br_uint_32*)(out + (size_t)y * w * 4);
        for (x = 0; x < w; x++) {
            dst[x] = lut[src[x]];
        }
    }
    upload_rgba(buf, out, w, h);
}

/* sbuffer.c's updateMemory(): a memory pixelmap becomes (or changes) a texture */
br_error GL1_UpdateTexture(br_buffer_stored* buf, br_pixelmap* pm) {
    br_uint_8* out;
    int x, y, w = pm->width, h = pm->height;

    if ((pm->flags & BR_PMF_NO_ACCESS) || pm->pixels == NULL) {
        return BRE_FAIL;
    }
    buf->source = pm;
    buf->source_flags = pm->flags;
    buf->blended = BR_FALSE;
    buf->gl1_alpha = 0;
    buf->paletted_source_dirty = BR_FALSE;
    if (pm->type == BR_PMT_INDEX_8) {
        /* converted when it is drawn, with the palette of then */
        if (buf->gl_tex == 0) {
            glGenTextures(1, &buf->gl_tex);
        }
        buf->paletted_source_dirty = BR_TRUE;
        buf->palette_pointer = ObjectDevice(buf)->clut;
        return BRE_OK;
    }
    out = grow(&scratch_texels, &scratch_texels_size, (size_t)w * h * 4);
    if (pm->type == BR_PMT_RGB_565) {
        for (y = 0; y < h; y++) {
            const br_uint_16* src = (const br_uint_16*)((const br_uint_8*)pm->pixels + (size_t)(pm->base_y + y) * pm->row_bytes) + pm->base_x;
            br_uint_32* dst = (br_uint_32*)(out + (size_t)y * w * 4);
            for (x = 0; x < w; x++) {
                br_uint_32 c = src[x];
                br_uint_32 r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
                br_uint_32 rgb = (r << 3 | r >> 2) | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2) << 16;
                dst[x] = rgb | (c != 0 ? 0xff000000u : 0u);
            }
        }
    } else if (pm->type == BR_PMT_RGBA_4444) {
        /* ARGB 4444, the alpha in the top nibble (as the 3dfx path has it) */
        br_boolean has_alpha = BR_FALSE;

        for (y = 0; y < h; y++) {
            const br_uint_16* src = (const br_uint_16*)((const br_uint_8*)pm->pixels + (size_t)(pm->base_y + y) * pm->row_bytes) + pm->base_x;
            br_uint_8* dst = out + (size_t)y * w * 4;
            for (x = 0; x < w; x++) {
                br_uint_16 c = src[x];
                dst[x * 4 + 0] = (br_uint_8)(((c >> 8) & 0xf) * 17);
                dst[x * 4 + 1] = (br_uint_8)(((c >> 4) & 0xf) * 17);
                dst[x * 4 + 2] = (br_uint_8)((c & 0xf) * 17);
                dst[x * 4 + 3] = (br_uint_8)(((c >> 12) & 0xf) * 17);
                if ((c >> 12) != 15) {
                    has_alpha = BR_TRUE;
                }
            }
        }
        /* fully opaque ones still belong to the opaque pass */
        buf->blended = has_alpha;
        buf->gl1_alpha = 1;
    } else {
        static int reported;
        if (reported++ < 4) {
            BrWarning("glrend: gl1: no conversion for pixelmap '%s' of type %d", pm->identifier ? pm->identifier : "?", pm->type);
        }
        return BRE_FAIL;
    }
    upload_rgba(buf, out, w, h);
    GL_CHECK_ERROR();
    return BRE_OK;
}

/* a texture of BRender's is deleted: the binding the cache remembers is gone with it */
void GL1_TextureDeleted(GLuint tex) {
    if (gs.texture == tex) {
        gs.texture = (GLuint)-1;
    }
}

static void filters_of(const state_primitive* prim, int mipmaps, GLint* min_filter, GLint* mag_filter) {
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
static GLuint use_colour_map(br_buffer_stored* buf, const state_primitive* prim) {
    GLint min_filter, mag_filter;

    if (buf->source == NULL || buf->source->pixels == NULL) {
        return 0;
    }
    if (buf->paletted_source_dirty == BR_TRUE
        || (buf->palette_pointer != NULL && buf->palette_revision != buf->palette_pointer->revision)) {
        upload_indexed(buf);
        buf->paletted_source_dirty = BR_FALSE;
        if (buf->palette_pointer != NULL) {
            buf->palette_revision = buf->palette_pointer->revision;
        }
    }
    if (buf->gl_tex == 0) {
        return 0;
    }
    bind_texture(buf->gl_tex);
    filters_of(prim, buf->gl1_mipmaps, &min_filter, &mag_filter);
    if (buf->gl1_min_filter != min_filter) {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, min_filter);
        buf->gl1_min_filter = min_filter;
    }
    if (buf->gl1_mag_filter != mag_filter) {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, mag_filter);
        buf->gl1_mag_filter = mag_filter;
    }
    return buf->gl_tex;
}

/*
 * Geometry: the shader build copies a model's vertices into buffer objects when
 * BRender prepares it, and draws from those later (deferred groups, and the
 * game changes and frees its models in between). Here the copy stays in memory:
 * each group's vertices, colours and 16-bit indices, drawn with client arrays.
 */
void GL1_GeometryBuild(br_geometry_stored* self, const struct v11model* model, size_t total_vertices, size_t total_faces) {
    size_t bytes = sizeof(gl1_group) * model->ngroups + total_vertices * (sizeof(fmt_vertex) + sizeof(br_colour))
        + total_faces * 3 * sizeof(br_uint_16);
    br_uint_8* mem = BrResAllocate(self, bytes > 0 ? bytes : 1, BR_MEMORY_OBJECT_DATA);
    fmt_vertex* vertices;
    br_colour* colours;
    br_uint_16* indices;
    br_uint_16 i, f;

    self->gl1_groups = (gl1_group*)mem;
    vertices = (fmt_vertex*)(self->gl1_groups + model->ngroups);
    colours = (br_colour*)(vertices + total_vertices);
    indices = (br_uint_16*)(colours + total_vertices);
    for (i = 0; i < model->ngroups; ++i) {
        const struct v11group* gp = model->groups + i;
        gl1_group* g = self->gl1_groups + i;

        g->vertices = vertices;
        g->colours = gp->vertex_colours != NULL ? colours : NULL;
        g->indices = indices;
        g->nvertices = gp->nvertices;
        memcpy(vertices, gp->vertices, sizeof(fmt_vertex) * gp->nvertices);
        if (gp->vertex_colours != NULL) {
            memcpy(colours, gp->vertex_colours, sizeof(br_colour) * gp->nvertices);
        }
        for (f = 0; f < gp->nfaces; ++f) {
            const v11face* fp = gp->faces + f;

            /* a face that indexes outside its group: a degenerate triangle (as the shader build's build_ibo) */
            if (fp->vertices[0] >= gp->nvertices || fp->vertices[1] >= gp->nvertices || fp->vertices[2] >= gp->nvertices) {
                indices[0] = indices[1] = indices[2] = 0;
            } else {
                indices[0] = fp->vertices[0];
                indices[1] = fp->vertices[1];
                indices[2] = fp->vertices[2];
            }
            indices += 3;
        }
        self->groups[i].count = (GLsizei)gp->nfaces * 3;
        self->groups[i].offset = g;
        self->groups[i].group = model->groups + i;
        vertices += gp->nvertices;
        colours += gp->nvertices;
    }
}

/*
 * One draw: everything the fixed-function pipeline has to be set to, and the
 * arrays. Worked out when the group comes; drawn at once, or kept (with copies
 * of the arrays) for the sorted pass of the blended groups.
 */
typedef struct gl1_draw {
    GLfloat projection[16], modelview[16];
    GLuint texture; /* 0: none */
    int alpha_test, alpha_modulate;
    GLfloat alpha;
    int blend;
    GLenum blend_src, blend_dst;
    int fog;
    GLfloat fog_start, fog_end, fog_colour[3];
    int depth_test; /* -1: as it is */
    int depth_write;
    GLenum depth_func;
    int cull;
    GLenum front;
    GLfloat z_offset;
    int colour_write;
    GLfloat colour[4];
    int tex_identity;
    GLfloat tex_matrix[16];
    /* the arrays */
    const GLfloat* positions;
    const GLfloat* uvs;
    GLsizei vertex_stride, uv_stride, colour_stride;
    const br_uint_8* colours; /* RGBA, or NULL: the constant colour */
    const br_uint_16* indices;
    GLsizei count;
} gl1_draw;

static void execute(const gl1_draw* d) {
    load_matrix(GL_PROJECTION, d->projection, gs.projection, &gs.projection_valid);
    load_matrix(GL_MODELVIEW, d->modelview, gs.modelview, &gs.modelview_valid);

    if (gs.colour_mask != d->colour_write) {
        GLboolean c = d->colour_write ? GL_TRUE : GL_FALSE;
        glColorMask(c, c, c, c);
        gs.colour_mask = d->colour_write;
    }
    cap(GL_TEXTURE_2D, d->texture != 0, &gs.texture_on);
    if (d->texture != 0) {
        bind_texture(d->texture);
        texture_env(d->alpha_modulate, d->alpha);
        if (d->tex_identity) {
            if (!gs.tex_matrix_identity) {
                matrix_mode(GL_TEXTURE);
                glLoadIdentity();
                gs.tex_matrix_identity = 1;
            }
        } else {
            matrix_mode(GL_TEXTURE);
            glLoadMatrixf(d->tex_matrix);
            gs.tex_matrix_identity = 0;
        }
    }
    cap(GL_ALPHA_TEST, d->alpha_test, &gs.alpha_test);
    cap(GL_BLEND, d->blend, &gs.blend_on);
    if (d->blend && (gs.blend_src != d->blend_src || gs.blend_dst != d->blend_dst)) {
        glBlendFunc(d->blend_src, d->blend_dst);
        gs.blend_src = d->blend_src;
        gs.blend_dst = d->blend_dst;
    }
    cap(GL_FOG, d->fog, &gs.fog_on);
    if (d->fog) {
        if (gs.fog_start != d->fog_start || gs.fog_end != d->fog_end) {
            glFogf(GL_FOG_START, d->fog_start);
            glFogf(GL_FOG_END, d->fog_end);
            gs.fog_start = d->fog_start;
            gs.fog_end = d->fog_end;
        }
        if (memcmp(gs.fog_colour, d->fog_colour, sizeof(gs.fog_colour)) != 0) {
            GLfloat fc[4] = { d->fog_colour[0], d->fog_colour[1], d->fog_colour[2], 1.0f };
            glFogfv(GL_FOG_COLOR, fc);
            memcpy(gs.fog_colour, d->fog_colour, sizeof(gs.fog_colour));
        }
    }
    if (d->depth_test >= 0) {
        cap(GL_DEPTH_TEST, d->depth_test, &gs.depth_test);
    }
    depth_mask(d->depth_write);
    if (gs.depth_func != d->depth_func) {
        glDepthFunc(d->depth_func);
        gs.depth_func = d->depth_func;
    }
    cap(GL_CULL_FACE, d->cull, &gs.cull);
    if (d->cull && gs.front != d->front) {
        glFrontFace(d->front);
        gs.front = d->front;
    }
    cap(GL_POLYGON_OFFSET_FILL, d->z_offset != 0.0f, &gs.z_offset_on);
    if (d->z_offset != 0.0f && gs.z_offset != d->z_offset) {
        glPolygonOffset(0.0f, d->z_offset);
        gs.z_offset = d->z_offset;
    }

    if (d->colours != NULL) {
        glColorPointer(4, GL_UNSIGNED_BYTE, d->colour_stride, d->colours);
        client(GL_COLOR_ARRAY, 1, &gs.colour_array);
    } else {
        client(GL_COLOR_ARRAY, 0, &gs.colour_array);
        glColor4f(d->colour[0], d->colour[1], d->colour[2], d->colour[3]);
    }
    if (d->texture != 0 && d->uvs != NULL) {
        glTexCoordPointer(2, GL_FLOAT, d->uv_stride, d->uvs);
        client(GL_TEXTURE_COORD_ARRAY, 1, &gs.texcoord_array);
    } else {
        client(GL_TEXTURE_COORD_ARRAY, 0, &gs.texcoord_array);
    }
    glVertexPointer(3, GL_FLOAT, d->vertex_stride, d->positions);
    glDrawElements(GL_TRIANGLES, d->count, GL_UNSIGNED_SHORT, d->indices);
    stats.draws++;
    stats.triangles += (br_uint_32)d->count / 3;
}

/*
 * Small opaque groups drawn together. A race is some 500 groups of about eight
 * triangles each, and what costs is the call, not the triangles. A group that
 * is opaque, depth-tested and depth-writing can be drawn in any order, so its
 * vertices are moved into eye space here and added to a batch of the groups
 * with the same state (texture, key, fog, culling); the batches go out with the
 * model-view the identity, before anything that does depend on the order.
 * C2_GL1_BATCH=n switches it on, for groups of up to n vertices (96 was tried). It is off as it comes: it
 * did what it says and the frame took as long (GL1_Begin has the numbers).
 */
typedef struct {
    GLfloat p[3];
    GLfloat uv[2];
    br_uint_8 c[4];
} batch_vertex;

typedef struct {
    int used;
    gl1_draw key;
    batch_vertex* vertices;
    br_uint_16* indices;
    int nvertices, nindices;
} batch_slot;

static batch_slot batch[BATCH_SLOTS];
static int batch_used;
static GLfloat batch_projection[16];

static const GLfloat identity16[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };

static void batch_flush_slot(batch_slot* s) {
    if (s->used && s->nindices > 0) {
        gl1_draw d = s->key;

        memcpy(d.projection, batch_projection, sizeof(d.projection));
        memcpy(d.modelview, identity16, sizeof(d.modelview));
        d.tex_identity = 1;
        d.positions = &s->vertices[0].p[0];
        d.vertex_stride = sizeof(batch_vertex);
        d.uvs = d.texture != 0 ? &s->vertices[0].uv[0] : NULL;
        d.uv_stride = sizeof(batch_vertex);
        d.colours = &s->vertices[0].c[0];
        d.colour_stride = sizeof(batch_vertex);
        d.indices = s->indices;
        d.count = s->nindices;
        execute(&d);
        stats.batch_draws++;
    }
    s->used = 0;
    s->nvertices = 0;
    s->nindices = 0;
}

static void batch_flush_all(void) {
    int i;

    if (batch_used == 0) {
        return;
    }
    for (i = 0; i < BATCH_SLOTS; i++) {
        if (batch[i].used) {
            batch_flush_slot(&batch[i]);
        }
    }
    batch_used = 0;
}

static int batch_same_state(const gl1_draw* a, const gl1_draw* b) {
    if (a->texture != b->texture || a->alpha_test != b->alpha_test || a->cull != b->cull || a->fog != b->fog
        || a->depth_func != b->depth_func || a->z_offset != b->z_offset) {
        return 0;
    }
    if (a->texture != 0 && (a->alpha_modulate != b->alpha_modulate || a->alpha != b->alpha)) {
        return 0;
    }
    if (a->cull && a->front != b->front) {
        return 0;
    }
    if (a->fog && (a->fog_start != b->fog_start || a->fog_end != b->fog_end
            || memcmp(a->fog_colour, b->fog_colour, sizeof(a->fog_colour)) != 0)) {
        return 0;
    }
    return 1;
}

/* can this draw wait and go out in any order among the opaque ones? */
static int batch_takes(const gl1_draw* d, int nvertices) {
    const GLfloat* m = d->modelview;

    if (cfg.batch <= 0 || nvertices > cfg.batch || d->count > BATCH_INDICES) {
        return 0;
    }
    if (d->blend || d->depth_test != 1 || !d->depth_write || !d->colour_write) {
        return 0;
    }
    if (d->depth_func != GL_LESS && d->depth_func != GL_LEQUAL) {
        return 0;
    }
    /* eye space by three rows only: the model-view has to be affine */
    return m[3] == 0.0f && m[7] == 0.0f && m[11] == 0.0f && m[15] == 1.0f;
}

static void batch_add(const gl1_draw* d, int nvertices) {
    const GLfloat* m = d->modelview;
    size_t vstride = d->vertex_stride ? (size_t)d->vertex_stride : 3 * sizeof(GLfloat);
    size_t tstride = d->uv_stride ? (size_t)d->uv_stride : 2 * sizeof(GLfloat);
    batch_slot* s = NULL;
    batch_vertex* v;
    br_uint_16* ix;
    br_uint_8 cc[4];
    int i, base;

    if (batch_used > 0 && memcmp(batch_projection, d->projection, sizeof(batch_projection)) != 0) {
        stats.batch_projections++;
        batch_flush_all();
    }
    if (batch_used == 0) {
        memcpy(batch_projection, d->projection, sizeof(batch_projection));
    }
    for (i = 0; i < BATCH_SLOTS; i++) {
        if (batch[i].used && batch_same_state(&batch[i].key, d)) {
            s = &batch[i];
            break;
        }
    }
    if (s != NULL && (s->nvertices + nvertices > BATCH_VERTICES || s->nindices + d->count > BATCH_INDICES)) {
        batch_flush_slot(s);
        batch_used--;
        s = NULL;
    }
    if (s == NULL) {
        if (batch_used == BATCH_SLOTS) {
            batch_flush_all();
        }
        for (i = 0; i < BATCH_SLOTS; i++) {
            if (!batch[i].used) {
                s = &batch[i];
                break;
            }
        }
        if (s->vertices == NULL) {
            s->vertices = malloc(sizeof(batch_vertex) * BATCH_VERTICES);
            s->indices = malloc(sizeof(br_uint_16) * BATCH_INDICES);
        }
        s->used = 1;
        s->key = *d;
        s->nvertices = 0;
        s->nindices = 0;
        batch_used++;
    }

    cc[0] = (br_uint_8)(d->colour[0] * 255.0f + 0.5f);
    cc[1] = (br_uint_8)(d->colour[1] * 255.0f + 0.5f);
    cc[2] = (br_uint_8)(d->colour[2] * 255.0f + 0.5f);
    cc[3] = (br_uint_8)(d->colour[3] * 255.0f + 0.5f);
    base = s->nvertices;
    v = s->vertices + base;
    for (i = 0; i < nvertices; i++, v++) {
        const GLfloat* p = (const GLfloat*)((const br_uint_8*)d->positions + (size_t)i * vstride);

        v->p[0] = p[0] * m[0] + p[1] * m[4] + p[2] * m[8] + m[12];
        v->p[1] = p[0] * m[1] + p[1] * m[5] + p[2] * m[9] + m[13];
        v->p[2] = p[0] * m[2] + p[1] * m[6] + p[2] * m[10] + m[14];
        if (d->texture != 0 && d->uvs != NULL) {
            const GLfloat* t = (const GLfloat*)((const br_uint_8*)d->uvs + (size_t)i * tstride);

            if (d->tex_identity) {
                v->uv[0] = t[0];
                v->uv[1] = t[1];
            } else {
                v->uv[0] = t[0] * d->tex_matrix[0] + t[1] * d->tex_matrix[4] + d->tex_matrix[12];
                v->uv[1] = t[0] * d->tex_matrix[1] + t[1] * d->tex_matrix[5] + d->tex_matrix[13];
            }
        } else {
            v->uv[0] = v->uv[1] = 0.0f;
        }
        if (d->colours != NULL) {
            memcpy(v->c, d->colours + (size_t)i * (d->colour_stride ? (size_t)d->colour_stride : 4), 4);
        } else {
            memcpy(v->c, cc, 4);
        }
    }
    ix = s->indices + s->nindices;
    for (i = 0; i < d->count; i++) {
        ix[i] = (br_uint_16)(d->indices[i] + base);
    }
    s->nvertices += nvertices;
    s->nindices += d->count;
    stats.batched++;
}

/* the shader's SurfaceMapEnvironment() for each vertex, then the map transform */
static const GLfloat* environment_uvs(const gl1_group* g, const shader_data_model* m, int local, const br_matrix23* mt) {
    GLfloat* uv = grow(&scratch_uv, &scratch_uv_size, sizeof(GLfloat) * 2 * (g->nvertices > 0 ? g->nvertices : 1));
    const br_matrix4* env = &m->environment_matrix;
    const br_vector4* eye_m = &m->eye_m;
    int i;

    for (i = 0; i < g->nvertices; i++) {
        const br_vector3* p = &g->vertices[i].p;
        const br_vector3* nn = &g->vertices[i].n;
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

static float clamp01(float v) {
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

/* the sign of det(mvp): a mirrored view turns every face's winding around (modelrender.c) */
static int reverses_winding(const br_matrix4* m) {
    float a = m->m[0][0], b = m->m[0][1], c = m->m[0][2], d = m->m[0][3];
    float e = m->m[1][0], f = m->m[1][1], g = m->m[1][2], h = m->m[1][3];
    float i = m->m[2][0], j = m->m[2][1], k = m->m[2][2], l = m->m[2][3];
    float n = m->m[3][0], o = m->m[3][1], p = m->m[3][2], q = m->m[3][3];
    float det = (a * f - b * e) * (k * q - l * p) - (a * g - c * e) * (j * q - l * o)
        + (a * h - d * e) * (j * p - k * o) + (b * g - c * f) * (i * q - l * n)
        - (b * h - d * f) * (i * p - k * n) + (c * h - d * g) * (i * o - j * n);
    return det < 0.f;
}

/*
 * The sorted pass: blended groups of a bucket scene wait until the opaque ones
 * are drawn, furthest first (transparency.c of the shader build).
 */
typedef struct gl_transparent_draw {
    struct gl_transparent_draw* next;
    float depth;
    gl1_draw draw;
    /* followed by the positions (3 floats a vertex), the texture coordinates (2), the colours (4 bytes), the indices */
} gl_transparent_draw;

static int wants_queue(const state_stack* state, int blend) {
    if (!cfg.queue || !blend) {
        return 0;
    }
    if (state->hidden.type != BRT_BUCKET_AND_BUFFER && state->hidden.type != BRT_BUCKET_SORT) {
        return 0;
    }
    if (state->output.depth == NULL || state->surface.force_front || state->surface.force_back) {
        return 0;
    }
    return 1;
}

static void queue_draw(br_renderer* renderer, const gl1_draw* d, const gl1_group* g) {
    size_t nv = (size_t)g->nvertices;
    size_t bytes = sizeof(gl_transparent_draw) + nv * (5 * sizeof(GLfloat) + 4) + (size_t)d->count * sizeof(br_uint_16);
    gl_transparent_draw* q = BrResAllocate(renderer, bytes, BR_MEMORY_OBJECT_DATA);
    gl_transparent_draw** link;
    GLfloat* positions;
    GLfloat* uvs;
    br_uint_8* colours;
    br_uint_16* indices;
    float z = 0.0f;
    size_t i;

    if (q == NULL) {
        BrFailure("Out of memory snapshotting transparent geometry");
    }
    q->draw = *d;
    positions = (GLfloat*)(q + 1);
    uvs = positions + nv * 3;
    colours = (br_uint_8*)(uvs + nv * 2);
    indices = (br_uint_16*)(colours + nv * 4);
    for (i = 0; i < nv; i++) {
        const GLfloat* p = (const GLfloat*)((const br_uint_8*)d->positions + i * (d->vertex_stride ? d->vertex_stride : 3 * sizeof(GLfloat)));

        positions[i * 3 + 0] = p[0];
        positions[i * 3 + 1] = p[1];
        positions[i * 3 + 2] = p[2];
        /* view z: the row vector p x model_view, its third column */
        z += p[0] * d->modelview[2] + p[1] * d->modelview[6] + p[2] * d->modelview[10] + d->modelview[14];
        if (d->uvs != NULL) {
            const GLfloat* t = (const GLfloat*)((const br_uint_8*)d->uvs + i * (d->uv_stride ? d->uv_stride : 2 * sizeof(GLfloat)));
            uvs[i * 2 + 0] = t[0];
            uvs[i * 2 + 1] = t[1];
        }
    }
    if (d->colours != NULL) {
        memcpy(colours, d->colours, nv * 4);
    }
    memcpy(indices, d->indices, (size_t)d->count * sizeof(br_uint_16));
    q->draw.positions = positions;
    q->draw.vertex_stride = 0;
    q->draw.uvs = d->uvs != NULL ? uvs : NULL;
    q->draw.uv_stride = 0;
    q->draw.colours = d->colours != NULL ? colours : NULL;
    q->draw.indices = indices;
    /* the opaque depth is complete when these are drawn; sorted alpha must not occlude itself */
    q->draw.depth_write = 0;
    q->depth = nv > 0 ? -z / (float)nv : 0.0f;
    /* back to front, stable, across the groups of different actors */
    link = &renderer->transparent_head;
    while (*link != NULL && (*link)->depth >= q->depth) {
        link = &(*link)->next;
    }
    q->next = *link;
    *link = q;
    stats.queued++;
}

br_boolean GLQueueTransparent(br_renderer* renderer, const struct v11group* group, const shader_data_model* model) {
    (void)renderer;
    (void)group;
    (void)model;
    return BR_FALSE;
}

void GLFlushTransparent(br_renderer* renderer) {
    gl_transparent_draw* q;

    batch_flush_all();
    while ((q = renderer->transparent_head) != NULL) {
        execute(&q->draw);
        renderer->transparent_head = q->next;
        BrResFree(q);
    }
}

void GLFreeTransparent(br_renderer* renderer) {
    while (renderer->transparent_head != NULL) {
        gl_transparent_draw* q = renderer->transparent_head;

        renderer->transparent_head = q->next;
        BrResFree(q);
    }
}

/*
 * A group of a model: modelrender.c has resolved its state into the renderer's
 * current state and filled the matrices of `model`.
 */
void GL1_RenderGroup(br_geometry_stored* self, br_renderer* renderer, const gl_groupinfo* groupinfo, shader_data_model* model) {
    state_stack* state = renderer->state.current;
    const state_surface* surf = &state->surface;
    const state_primitive* prim = &state->prim;
    const gl1_group* g = (const gl1_group*)groupinfo->offset;
    br_buffer_stored* colour_map = NULL;
    br_boolean filter_linear, palette_dirty;
    const br_uint_32* palette_entries;
    uint32_t states = MASK_STATE_PRIMITIVE | MASK_STATE_SURFACE | MASK_STATE_CULL;
    int lit, prelit, num_lights = (int)renderer->state.cache.scene.num_lights;
    float sr, sg, sb;
    gl1_draw d;

    (void)self;
    if (g == NULL || groupinfo->count == 0 || g->nvertices == 0) {
        return;
    }
    BREND_FN(State, FillModel)(state, states, model);
    BREND_FN(State, FillModelTexture)(state, states, model, &colour_map, &filter_linear, &palette_dirty, &palette_entries);
    states = state->valid & states;

    memset(&d, 0, sizeof(d));
    memcpy(d.projection, &model->projection.m[0][0], sizeof(d.projection));
    memcpy(d.modelview, &model->model_view.m[0][0], sizeof(d.modelview));

    /* the primitive: colour map, key, blending */
    d.colour_write = (prim->flags & PRIMF_COLOUR_WRITE) != 0;
    if (colour_map != NULL) {
        d.texture = use_colour_map(colour_map, prim);
    }
    if (d.texture != 0) {
        int keyed = !model->disable_colour_key && !colour_map->gl1_alpha;

        /* the texel's alpha counts where the map has one, or is black for the key */
        d.alpha_modulate = keyed || colour_map->gl1_alpha;
        d.alpha_test = d.alpha_modulate;
    }
    d.alpha = clamp01(model->alpha);
    d.blend = (prim->flags & PRIMF_BLEND) || (colour_map != NULL && colour_map->blended);
    switch (prim->blend_mode) {
    case BRT_BLEND_SUMMED:
        d.blend_src = GL_SRC_ALPHA;
        d.blend_dst = GL_ONE;
        break;
    case BRT_BLEND_PREMULTIPLIED:
        d.blend_src = GL_ONE;
        d.blend_dst = GL_ONE_MINUS_SRC_ALPHA;
        break;
    default:
        d.blend_src = GL_SRC_ALPHA;
        d.blend_dst = GL_ONE_MINUS_SRC_ALPHA;
        break;
    }

    /* fog: linear in view z, fog_min to fog_max (the game's world distances) */
    d.fog = cfg.fog && model->fog_enabled && model->fog_max > model->fog_min;
    d.fog_start = model->fog_min;
    d.fog_end = model->fog_max;
    d.fog_colour[0] = model->fog_colour.v[0];
    d.fog_colour[1] = model->fog_colour.v[1];
    d.fog_colour[2] = model->fog_colour.v[2];

    /* depth (v1model.c's apply_depth_properties) */
    d.depth_test = -1;
    if (!(states & MASK_STATE_OUTPUT) || state->output.depth != NULL) {
        if (states & MASK_STATE_SURFACE) {
            d.depth_test = !(surf->force_front || surf->force_back);
        }
    }
    d.depth_write = (prim->flags & PRIMF_DEPTH_WRITE) != 0;
    switch (prim->depth_test) {
    case BRT_GREATER:
        d.depth_func = GL_GREATER;
        break;
    case BRT_LESS_OR_EQUAL:
        d.depth_func = GL_LEQUAL;
        break;
    case BRT_GREATER_OR_EQUAL:
        d.depth_func = GL_GEQUAL;
        break;
    case BRT_EQUAL:
        d.depth_func = GL_EQUAL;
        break;
    case BRT_NOT_EQUAL:
        d.depth_func = GL_NOTEQUAL;
        break;
    case BRT_NEVER:
        d.depth_func = GL_NEVER;
        break;
    case BRT_ALWAYS:
        d.depth_func = GL_ALWAYS;
        break;
    default:
        d.depth_func = GL_LESS;
        break;
    }

    /* culling: BRender's front faces are clockwise in the window */
    d.cull = state->cull.type != BRT_TWO_SIDED && state->cull.type != BRT_NONE;
    d.front = reverses_winding(&model->mvp) ? GL_CCW : GL_CW;
    d.z_offset = gScreenZOffset;

    /*
     * The colour before the texel (the vertex shader's fragmain): white, the
     * material's ambient share, the surface colour, or the vertex colours
     */
    sr = model->surface_colour.v[0];
    sg = model->surface_colour.v[1];
    sb = model->surface_colour.v[2];
    lit = model->lighting != 0;
    prelit = model->prelit != 0 && g->colours != NULL;
    if (prelit) {
        br_uint_8* c = grow(&scratch_colour, &scratch_colour_size, (size_t)g->nvertices * 4);
        float mr = d.texture ? 1.0f : sr, mg = d.texture ? 1.0f : sg, mb = d.texture ? 1.0f : sb;
        br_uint_8 a = (br_uint_8)(d.alpha * 255.0f + 0.5f);
        int i;

        for (i = 0; i < g->nvertices; i++) {
            br_colour vc = g->colours[i];
            c[i * 4 + 0] = (br_uint_8)(BR_RED(vc) * mr + 0.5f);
            c[i * 4 + 1] = (br_uint_8)(BR_GRN(vc) * mg + 0.5f);
            c[i * 4 + 2] = (br_uint_8)(BR_BLU(vc) * mb + 0.5f);
            c[i * 4 + 3] = a;
        }
        d.colours = c;
    } else {
        float r = 1.0f, gg = 1.0f, b = 1.0f;

        if (model->prelit != 0) {
            /* prelit without vertex colours: the shader reads white */
        } else if (lit) {
            if (num_lights == 0) {
                /* the game's shadows switch the lights off and darken the ground with ka */
                float br_ = d.texture ? 1.0f : sr, bg = d.texture ? 1.0f : sg, bb = d.texture ? 1.0f : sb;
                r = clamp01(br_ * model->ka);
                gg = clamp01(bg * model->ka);
                b = clamp01(bb * model->ka);
            } else {
                r = sr;
                gg = sg;
                b = sb;
            }
        }
        if (!d.texture) {
            /* the texel is the surface colour */
            r *= sr;
            gg *= sg;
            b *= sb;
        }
        d.colour[0] = clamp01(r);
        d.colour[1] = clamp01(gg);
        d.colour[2] = clamp01(b);
        d.colour[3] = d.alpha;
    }

    /* texture coordinates */
    d.tex_identity = 1;
    if (d.texture != 0) {
        if (model->uv_source != 0) {
            d.uvs = environment_uvs(g, model, model->uv_source == 1, &surf->map_transform);
            d.uv_stride = 0;
            stats.env_groups++;
        } else {
            const br_matrix23* mt = &surf->map_transform;

            d.uvs = &g->vertices[0].map.v[0];
            d.uv_stride = sizeof(fmt_vertex);
            if (!is_identity23(mt)) {
                /* the map transform as the texture matrix: (u, v, 0, 1) x M */
                GLfloat tm[16] = {
                    mt->m[0][0], mt->m[0][1], 0.0f, 0.0f,
                    mt->m[1][0], mt->m[1][1], 0.0f, 0.0f,
                    0.0f, 0.0f, 1.0f, 0.0f,
                    mt->m[2][0], mt->m[2][1], 0.0f, 1.0f
                };
                memcpy(d.tex_matrix, tm, sizeof(tm));
                d.tex_identity = 0;
            }
        }
    }
    d.positions = &g->vertices[0].p.v[0];
    d.vertex_stride = sizeof(fmt_vertex);
    d.indices = g->indices;
    d.count = groupinfo->count;

    /* a forced foreground draw stays after the blended groups waiting */
    if (surf->force_front) {
        GLFlushTransparent(renderer);
    }
    if (wants_queue(state, d.blend)) {
        queue_draw(renderer, &d, g);
    } else if (batch_takes(&d, g->nvertices)) {
        batch_add(&d, g->nvertices);
    } else {
        /* an opaque depth-tested draw may go before the waiting batches; anything else comes after them */
        if (d.blend || d.depth_test != 1 || !d.depth_write || !d.colour_write
            || (d.depth_func != GL_LESS && d.depth_func != GL_LEQUAL)) {
            if (batch_used > 0) {
                stats.batch_ordered++;
            }
            batch_flush_all();
        }
        execute(&d);
    }
    GL_CHECK_ERROR();
}

/*
 * The scene: the 2D the game drew before it goes in first; the viewport; the
 * user clip planes (in BRender's screen space in the shader; here in eye space,
 * given with the model-view the identity).
 */
void GL1_SceneBegin(br_renderer* self, br_device_pixelmap* colour_target) {
    state_cache* cache = &self->state.cache;
    int i, n = 0, vx, vy, vw, vh;

    GLBackFlushOverlay(colour_target);
    GLBackViewport(colour_target, &vx, &vy, &vw, &vh);
    glViewport(vx, vy, vw, vh);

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
    GL_CHECK_ERROR();
}

void GL1_SceneEnd(br_renderer* self) {
    int i;

    GLFlushTransparent(self);
    for (i = 0; i < planes_on; i++) {
        glDisable(GL_CLIP_PLANE0 + i);
    }
    planes_on = 0;
    GL_CHECK_ERROR();
}

/*
 * The back buffer (backbuf.c of the shader build). There is one: the window's.
 * Every offscreen pixelmap of the game is it or a part of it; the depth
 * pixelmap is the window's depth buffer.
 *
 * What the CPU writes (the game's 2D: HUD, menus, text, loading screens) goes
 * into a 640x480 RGB 565 overlay that is the key colour where nothing is.
 * Before any GPU work on the buffer (scene begin, fill, double buffer) the
 * overlay is drawn over what is there, the key left out, and reset: so the
 * order the game drew in holds. It is cut into tiles of 64 x 64, each a texture
 * of its own that is defined anew only when its pixels changed since.
 */
#define TILE 64
#define MAX_TILES_X 16
#define MAX_TILES_Y 12

typedef struct {
    GLuint texture;
    int valid;
    br_uint_16 last[TILE * TILE];
} overlay_tile;

static overlay_tile* tiles;

static br_device_pixelmap* root_of(br_device_pixelmap* self) {
    if (self->use_type == BRT_DEPTH && self->asDepth.backbuffer != NULL) {
        self = self->asDepth.backbuffer;
    }
    return self->root != NULL ? self->root : self;
}

int GLBackScale(const br_device_pixelmap* self) {
    (void)self;
    return 1;
}

void GLBackViewport(br_device_pixelmap* self, int* x, int* y, int* w, int* h) {
    br_device_pixelmap* root = root_of(self);

    *x = self->pm_base_x;
    /* (the renderer's base_y == 0 convention for cropped views, as backbuf.c) */
    *y = self->pm_base_y == 0 ? 0 : ((self->sub_pixelmap ? self->parent_height : root->pm_height) - self->pm_base_y - self->pm_height);
    *w = self->pm_width;
    *h = self->pm_height;
}

void GLBackBindTarget(br_device_pixelmap* self) {
    (void)self;
}

/*
 * Which rows of tiles were written since the last flush: the overlay is always
 * mapped and the game writes it without telling (the 3dfx path's locked buffer),
 * so a flush would have to read all 600 KB of it, and the game flushes about 30
 * times a frame in a race. Instead a flushed band (64 rows; with 640 pixels of
 * 16 bits that is 20 pages exactly) is made read-only; the game's first write
 * into it faults, and the handler makes the band writable again and notes it.
 * A flush reads the noted bands only. (Dethrace's gl1rend.c does the same.)
 * C2_GL1_TRACK=0: every flush reads everything.
 */
static struct {
    br_uint_8* base;
    size_t band_bytes;
    int bands;
    volatile br_uint_8 written[MAX_TILES_Y];
    struct sigaction old_action;
    int on;
} track;

static void track_handler(int sig, siginfo_t* si, void* ctx) {
    br_uint_8* addr = (br_uint_8*)si->si_addr;

    if (track.on && addr >= track.base && addr < track.base + track.band_bytes * track.bands) {
        int band = (int)((size_t)(addr - track.base) / track.band_bytes);

        track.written[band] = 1;
        mprotect(track.base + band * track.band_bytes, track.band_bytes, PROT_READ | PROT_WRITE);
        return;
    }
    /* not ours: as it was before */
    if (track.old_action.sa_flags & SA_SIGINFO) {
        if (track.old_action.sa_sigaction != NULL) {
            track.old_action.sa_sigaction(sig, si, ctx);
            return;
        }
    } else if (track.old_action.sa_handler != SIG_DFL && track.old_action.sa_handler != SIG_IGN) {
        track.old_action.sa_handler(sig);
        return;
    }
    signal(sig, SIG_DFL);
    raise(sig);
}

void GLBackEnsureOverlay(br_device_pixelmap* root) {
    const char* env = getenv("C2_GL1_TRACK");
    size_t page = (size_t)sysconf(_SC_PAGESIZE);
    size_t band_bytes = (size_t)root->pm_width * TILE * sizeof(br_uint_16);
    br_uint_16* px;
    int i, n;

    if (root->asBack.lockedPixels != NULL) {
        return;
    }
    n = root->pm_width * root->pm_height;
    if (track.base == NULL && (env == NULL || atoi(env) != 0) && band_bytes % page == 0
        && (root->pm_height + TILE - 1) / TILE <= MAX_TILES_Y) {
        /* the game's back buffer: whole bands, on pages of their own */
        int bands = (root->pm_height + TILE - 1) / TILE;
        void* mem = mmap(NULL, band_bytes * bands, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);

        if (mem != MAP_FAILED) {
            struct sigaction sa;

            track.base = mem;
            track.band_bytes = band_bytes;
            track.bands = bands;
            memset((void*)track.written, 1, sizeof(track.written));
            memset(&sa, 0, sizeof(sa));
            sa.sa_sigaction = track_handler;
            sa.sa_flags = SA_SIGINFO | SA_RESTART;
            sigaction(SIGSEGV, &sa, &track.old_action);
            track.on = 1;
            root->asBack.lockedPixels = mem;
            BrLogPrintf("GLREND: gl1: overlay writes tracked by band (%d bands of %u bytes)\n", bands, (unsigned)band_bytes);
        }
    }
    if (root->asBack.lockedPixels == NULL) {
        root->asBack.lockedPixels = BrMemAllocate(n * sizeof(br_uint_16), BR_MEMORY_PIXELS);
    }
    px = root->asBack.lockedPixels;
    for (i = 0; i < n; i++) {
        px[i] = OVERLAY_KEY;
    }
}

/* 0: every pixel of the row's span is the key */
static br_uint_32 span_not_key(const br_uint_16* p, int n) {
    const br_uint_32 key2 = (br_uint_32)OVERLAY_KEY | (br_uint_32)OVERLAY_KEY << 16;
    br_uint_32 acc = 0;
    int i = 0;

    for (; i + 8 <= n; i += 8) {
        br_uint_32 a, b, c, d;

        memcpy(&a, p + i, 4);
        memcpy(&b, p + i + 2, 4);
        memcpy(&c, p + i + 4, 4);
        memcpy(&d, p + i + 6, 4);
        acc |= (a ^ key2) | (b ^ key2) | (c ^ key2) | (d ^ key2);
    }
    for (; i < n; i++) {
        acc |= (br_uint_32)(p[i] ^ OVERLAY_KEY);
    }
    return acc;
}

static void overlay_state(int w, int h) {
    /* pixels, the top row first */
    GLfloat ortho[16] = {
        2.0f / (GLfloat)w, 0.0f, 0.0f, 0.0f,
        0.0f, -2.0f / (GLfloat)h, 0.0f, 0.0f,
        0.0f, 0.0f, -1.0f, 0.0f,
        -1.0f, 1.0f, 0.0f, 1.0f
    };
    static const GLfloat identity[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
    int i;

    glViewport(0, 0, w, h);
    load_matrix(GL_PROJECTION, ortho, gs.projection, &gs.projection_valid);
    load_matrix(GL_MODELVIEW, identity, gs.modelview, &gs.modelview_valid);
    if (gs.colour_mask != 1) {
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        gs.colour_mask = 1;
    }
    cap(GL_TEXTURE_2D, 1, &gs.texture_on);
    texture_env(1, 1.0f);
    if (!gs.tex_matrix_identity) {
        matrix_mode(GL_TEXTURE);
        glLoadIdentity();
        gs.tex_matrix_identity = 1;
    }
    cap(GL_ALPHA_TEST, 1, &gs.alpha_test);
    cap(GL_BLEND, 0, &gs.blend_on);
    cap(GL_FOG, 0, &gs.fog_on);
    cap(GL_DEPTH_TEST, 0, &gs.depth_test);
    depth_mask(0);
    cap(GL_CULL_FACE, 0, &gs.cull);
    cap(GL_POLYGON_OFFSET_FILL, 0, &gs.z_offset_on);
    client(GL_COLOR_ARRAY, 0, &gs.colour_array);
    client(GL_TEXTURE_COORD_ARRAY, 1, &gs.texcoord_array);
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    for (i = 0; i < planes_on; i++) {
        glDisable(GL_CLIP_PLANE0 + i);
    }
    planes_on = 0;
}

void GLBackFlushOverlay(br_device_pixelmap* self) {
    static const GLfloat uv[8] = { 0, 0, 1, 0, 1, 1, 0, 1 };
    static br_uint_32 rgba[TILE * TILE];
    br_device_pixelmap* root = root_of(self);
    br_uint_16* px;
    int w, h, tx, ty, ntx, nty, state_set = 0;

    batch_flush_all();
    if (root->use_type != BRT_OFFSCREEN || root->asBack.lockedPixels == NULL) {
        return;
    }
    px = root->asBack.lockedPixels;
    w = root->pm_width;
    h = root->pm_height;
    ntx = (w + TILE - 1) / TILE;
    nty = (h + TILE - 1) / TILE;
    if (ntx > MAX_TILES_X || nty > MAX_TILES_Y) {
        return;
    }
    if (tiles == NULL) {
        tiles = calloc(MAX_TILES_X * MAX_TILES_Y, sizeof(*tiles));
    }
    stats.flushes++;
    for (ty = 0; ty < nty; ty++) {
        int y0 = ty * TILE, th = h - y0 < TILE ? h - y0 : TILE;
        int tracked = track.on && (br_uint_8*)px == track.base;

        if (tracked) {
            if (!track.written[ty]) {
                continue;
            }
            stats.bands_read++;
        }

        for (tx = 0; tx < ntx; tx++) {
            int x0 = tx * TILE, tw = w - x0 < TILE ? w - x0 : TILE;
            overlay_tile* t = &tiles[ty * MAX_TILES_X + tx];
            br_uint_32 on = 0;
            int y, x, same;
            GLfloat quad[8];

            for (y = 0; y < th && !on; y++) {
                on = span_not_key(px + (size_t)(y0 + y) * w + x0, tw);
            }
            if (!on) {
                continue;
            }
            /* the same pixels as its texture has? */
            same = t->valid;
            for (y = 0; y < th && same; y++) {
                same = memcmp(t->last + y * TILE, px + (size_t)(y0 + y) * w + x0, tw * sizeof(br_uint_16)) == 0;
            }
            if (!state_set) {
                overlay_state(w, h);
                state_set = 1;
            }
            if (t->texture == 0) {
                glGenTextures(1, &t->texture);
            }
            bind_texture(t->texture);
            if (!same) {
                memset(rgba, 0, sizeof(rgba));
                for (y = 0; y < th; y++) {
                    const br_uint_16* src = px + (size_t)(y0 + y) * w + x0;
                    br_uint_32* dst = rgba + y * TILE;

                    memcpy(t->last + y * TILE, src, tw * sizeof(br_uint_16));
                    for (x = 0; x < tw; x++) {
                        br_uint_32 c = src[x];
                        br_uint_32 r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;

                        dst[x] = c == OVERLAY_KEY ? 0u : ((r << 3 | r >> 2) | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2) << 16 | 0xff000000u);
                    }
                }
                /* filters before the image (Pinedra's one-pass upload) */
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, TILE, TILE, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
                t->valid = 1;
                stats.tiles_defined++;
            }
            quad[0] = (GLfloat)x0;
            quad[1] = (GLfloat)y0;
            quad[2] = (GLfloat)(x0 + TILE);
            quad[3] = (GLfloat)y0;
            quad[4] = (GLfloat)(x0 + TILE);
            quad[5] = (GLfloat)(y0 + TILE);
            quad[6] = (GLfloat)x0;
            quad[7] = (GLfloat)(y0 + TILE);
            glTexCoordPointer(2, GL_FLOAT, 0, uv);
            glVertexPointer(2, GL_FLOAT, 0, quad);
            glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
            stats.tiles_drawn++;
            /* nothing there again */
            for (y = 0; y < th; y++) {
                br_uint_16* row = px + (size_t)(y0 + y) * w + x0;
                for (x = 0; x < tw; x++) {
                    row[x] = OVERLAY_KEY;
                }
            }
        }
        if (tracked) {
            /* the band is all key again: the next write into it is noted */
            track.written[ty] = 0;
            mprotect(track.base + ty * track.band_bytes, track.band_bytes, PROT_READ);
        }
    }
    root->asBack.possiblyDirty = 0;
    GL_CHECK_ERROR();
}

/* a frame is out (devpmglf.c's doubleBuffer) */
void GL1_FrameEnd(void) {
    if (cfg.stats > 0 && ++stats.frames >= (br_uint_32)cfg.stats) {
        static struct timespec last;
        static int batch_ab = -1, batch_set;
        struct timespec now;
        float n = (float)stats.frames, ms = 0.0f;

        /* the time a frame took over these frames, and for a comparison in one and the same scene
         * (C2_GL1_BATCH_AB=1) the drawing together switched off and on from one line to the next */
        clock_gettime(CLOCK_MONOTONIC, &now);
        if (last.tv_sec != 0) {
            ms = (float)((now.tv_sec - last.tv_sec) * 1000.0 + (now.tv_nsec - last.tv_nsec) / 1e6) / n;
        }
        last = now;
        BrLogPrintf("GLREND: gl1: %.2f ms a frame (drawing together %s)\n", ms, cfg.batch > 0 ? "on" : "off");
        if (batch_ab < 0) {
            const char* env = getenv("C2_GL1_BATCH_AB");
            batch_ab = env != NULL && atoi(env) != 0;
            batch_set = cfg.batch;
        }
        if (batch_ab) {
            batch_flush_all();
            cfg.batch = cfg.batch > 0 ? 0 : batch_set;
        }

        BrLogPrintf("GLREND: gl1: a frame: %.1f draws (%.1f groups drawn together in %.1f; sent early: %.1f times for a projection, %.1f for a draw with its place; "
                    "%.1f sorted, %.1f with environment maps), %.0f triangles, %.2f uploads (%.2f the same, not sent); "
                    "overlay: %.1f flushes, %.1f bands read, %.1f tiles drawn, %.2f defined, %.2f whole pictures drawn directly\n",
            stats.draws / n, stats.batched / n, stats.batch_draws / n, stats.batch_projections / n, stats.batch_ordered / n,
            stats.queued / n, stats.env_groups / n, stats.triangles / n, stats.uploads / n, stats.same / n,
            stats.flushes / n, stats.bands_read / n, stats.tiles_drawn / n, stats.tiles_defined / n, stats.direct / n);
        memset(&stats, 0, sizeof(stats));
    }
}

br_error GLBackRectangleFill(br_device_pixelmap* self, br_rectangle* rect, br_uint_32 colour) {
    br_device_pixelmap* root = root_of(self);
    br_rectangle r;

    if (PixelmapRectangleClip(&r, rect, (br_pixelmap*)self) == BR_CLIP_REJECT) {
        return BRE_OK;
    }
    /* keep the order: whatever the CPU drew before this fill goes in first */
    GLBackFlushOverlay(self);

    glEnable(GL_SCISSOR_TEST);
    glScissor(self->pm_base_x + r.x, root->pm_height - (self->pm_base_y + r.y + r.h), r.w, r.h);
    if (self->use_type == BRT_DEPTH) {
        depth_mask(1);
        glClearDepth(1.0);
        glClear(GL_DEPTH_BUFFER_BIT);
    } else {
        float cr, cg, cb;

        if (self->pm_type == BR_PMT_RGB_565) {
            cr = ((colour >> 11) & 0x1f) / 31.f;
            cg = ((colour >> 5) & 0x3f) / 63.f;
            cb = (colour & 0x1f) / 31.f;
        } else {
            cr = BR_RED(colour) / 255.f;
            cg = BR_GRN(colour) / 255.f;
            cb = BR_BLU(colour) / 255.f;
        }
        if (gs.colour_mask != 1) {
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            gs.colour_mask = 1;
        }
        glClearColor(cr, cg, cb, 1.f);
        glClear(GL_COLOR_BUFFER_BIT);
    }
    glDisable(GL_SCISSOR_TEST);
    GL_CHECK_ERROR();
    return BRE_OK;
}

/*
 * A whole-screen 565 picture (the menus copy theirs to the screen every frame) drawn at once, from where it is:
 * through the overlay it was copied in (600 KB, with a fault a band for the write tracking), read for the key,
 * compared, drawn and set back to the key. Here it is compared with the tiles' textures and drawn, nothing else;
 * the tiles and the key are the overlay's own, so the picture is the same. C2_GL1_DIRECT=0: through the overlay.
 */
static int draw_whole_565(br_device_pixelmap* root, const br_uint_8* pixels, size_t row_bytes) {
    static const GLfloat uv[8] = { 0, 0, 1, 0, 1, 1, 0, 1 };
    static br_uint_32 rgba[TILE * TILE];
    int w = root->pm_width, h = root->pm_height;
    int ntx = (w + TILE - 1) / TILE, nty = (h + TILE - 1) / TILE, tx, ty;

    if (ntx > MAX_TILES_X || nty > MAX_TILES_Y) {
        return 0;
    }
    if (tiles == NULL) {
        tiles = calloc(MAX_TILES_X * MAX_TILES_Y, sizeof(*tiles));
    }
    overlay_state(w, h);
    for (ty = 0; ty < nty; ty++) {
        int y0 = ty * TILE, th = h - y0 < TILE ? h - y0 : TILE;

        for (tx = 0; tx < ntx; tx++) {
            int x0 = tx * TILE, tw = w - x0 < TILE ? w - x0 : TILE;
            overlay_tile* t = &tiles[ty * MAX_TILES_X + tx];
            int y, x, same = t->valid;
            GLfloat quad[8];

            for (y = 0; y < th && same; y++) {
                same = memcmp(t->last + y * TILE, pixels + (size_t)(y0 + y) * row_bytes + (size_t)x0 * 2, tw * sizeof(br_uint_16)) == 0;
            }
            if (t->texture == 0) {
                glGenTextures(1, &t->texture);
            }
            bind_texture(t->texture);
            if (!same) {
                memset(rgba, 0, sizeof(rgba));
                for (y = 0; y < th; y++) {
                    br_uint_16* last = t->last + y * TILE;
                    br_uint_32* dst = rgba + y * TILE;

                    memcpy(last, pixels + (size_t)(y0 + y) * row_bytes + (size_t)x0 * 2, tw * sizeof(br_uint_16));
                    for (x = 0; x < tw; x++) {
                        br_uint_32 c = last[x];
                        br_uint_32 r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;

                        dst[x] = c == OVERLAY_KEY ? 0u : ((r << 3 | r >> 2) | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2) << 16 | 0xff000000u);
                    }
                }
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, TILE, TILE, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
                t->valid = 1;
                stats.tiles_defined++;
            }
            quad[0] = (GLfloat)x0;
            quad[1] = (GLfloat)y0;
            quad[2] = (GLfloat)(x0 + TILE);
            quad[3] = (GLfloat)y0;
            quad[4] = (GLfloat)(x0 + TILE);
            quad[5] = (GLfloat)(y0 + TILE);
            quad[6] = (GLfloat)x0;
            quad[7] = (GLfloat)(y0 + TILE);
            glTexCoordPointer(2, GL_FLOAT, 0, uv);
            glVertexPointer(2, GL_FLOAT, 0, quad);
            glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
            stats.tiles_drawn++;
        }
    }
    stats.direct++;
    GL_CHECK_ERROR();
    return 1;
}

/* memory pixelmap -> device: written into the CPU overlay */
br_error GLBackRectangleCopyTo(br_device_pixelmap* self, br_point* p, br_device_pixelmap* src, br_rectangle* sr) {
    br_device_pixelmap* root = root_of(self);
    br_rectangle r;
    br_point dp;
    br_uint_16* dst;
    br_uint_32* map = NULL;
    int x, y;

    if (self->use_type != BRT_OFFSCREEN) {
        return BRE_UNSUPPORTED;
    }
    if (PixelmapRectangleClipTwo(&r, &dp, sr, p, (br_pixelmap*)self, (br_pixelmap*)src) == BR_CLIP_REJECT) {
        return BRE_OK;
    }
    if (src->pm_pixels == NULL) {
        return BRE_FAIL;
    }
    if (cfg.direct && src->pm_type == BR_PMT_RGB_565 && self->pm_base_x + dp.x == 0 && self->pm_base_y + dp.y == 0
        && r.w == root->pm_width && r.h == root->pm_height) {
        /* what the game wrote before this picture goes in first, as the order was */
        GLBackFlushOverlay(self);
        if (draw_whole_565(root, (const br_uint_8*)src->pm_pixels + (size_t)(src->pm_base_y + r.y) * src->pm_row_bytes
                    + (size_t)(src->pm_base_x + r.x) * 2, (size_t)src->pm_row_bytes)) {
            return BRE_OK;
        }
    }
    GLBackEnsureOverlay(root);
    if (src->pm_type == BR_PMT_INDEX_8) {
        if (src->pm_map != NULL) {
            map = src->pm_map->pixels;
        } else if (root->clut != NULL) {
            map = root->clut->entries;
        } else {
            return BRE_FAIL;
        }
    } else if (src->pm_type != BR_PMT_RGB_565) {
        return BRE_UNSUPPORTED;
    }
    for (y = 0; y < r.h; y++) {
        int sy = src->pm_base_y + r.y + y;
        int dy = self->pm_base_y + dp.y + y;

        dst = (br_uint_16*)root->asBack.lockedPixels + dy * root->pm_width + self->pm_base_x + dp.x;
        if (src->pm_type == BR_PMT_RGB_565) {
            const br_uint_16* s16 = (const br_uint_16*)((const br_uint_8*)src->pm_pixels + sy * src->pm_row_bytes) + src->pm_base_x + r.x;
            memcpy(dst, s16, r.w * sizeof(br_uint_16));
        } else {
            const br_uint_8* s8 = (const br_uint_8*)src->pm_pixels + sy * src->pm_row_bytes + src->pm_base_x + r.x;
            for (x = 0; x < r.w; x++) {
                br_uint_32 c = map[s8[x]];
                dst[x] = (br_uint_16)(((BR_RED(c) >> 3) << 11) | ((BR_GRN(c) >> 2) << 5) | (BR_BLU(c) >> 3));
            }
        }
    }
    root->asBack.possiblyDirty = 1;
    return BRE_OK;
}

/* device -> device: there is one back buffer here, and the game makes no such copy (PINEDRA.md) */
br_error GLBackRectangleCopy(br_device_pixelmap* self, br_point* p, br_device_pixelmap* src, br_rectangle* sr) {
    static int reported;

    (void)self;
    (void)p;
    (void)src;
    (void)sr;
    if (!reported) {
        reported = 1;
        BrWarning("glrend: gl1: a copy from one back buffer to another is not done");
    }
    return BRE_OK;
}
