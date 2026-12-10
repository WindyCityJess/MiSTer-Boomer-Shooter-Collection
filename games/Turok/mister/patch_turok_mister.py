"""turok-port on the MiSTer (2026-11-29): the MiSTer backend wired into the port. Idempotent.

  port/fast3d/gfx_soft.cpp/.h, gfx_mister.cpp/.h   copied in from this folder (the software rasterizer and
                                                   the hybrid-core window manager)
  port/src/turok_gfx.c                             GFX_USE_MISTER: TUROK_WM gfx_mister, TUROK_RAPI gfx_soft_api
  port/src/audio.c                                 the SDL audio sink also under GFX_USE_MISTER
usage: patch_turok_mister.py <turok-port tree>"""
import os, shutil, sys

root = sys.argv[1]
here = os.path.dirname(os.path.abspath(__file__))

def edit(rel, pairs):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read(); n = 0
    for old, new, count in pairs:
        if new in s and (count != 'all' or old not in s): continue
        if count == 'all':
            assert old in s, (rel, old[:60])
            s = s.replace(old, new); n += 1
        else:
            assert s.count(old) == 1, (rel, old[:70], s.count(old))
            s = s.replace(old, new); n += 1
    if n: open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched' if n else 'already')

for f in ('gfx_soft.cpp', 'gfx_soft.h', 'gfx_mister.cpp', 'gfx_mister.h'):
    src = os.path.join(here, f); dst = os.path.join(root, 'port', 'fast3d', f)
    if not os.path.exists(dst) or open(src, 'rb').read() != open(dst, 'rb').read():
        shutil.copyfile(src, dst); print('port/fast3d/' + f, 'copied')
    else:
        print('port/fast3d/' + f, 'same')

edit('port/src/turok_gfx.c', [
    ('#elif defined(GFX_USE_EGL)\n',
     '#elif defined(GFX_USE_MISTER)\n'
     '#include "gfx_mister.h"      /* MiSTer hybrid core: the hybrid SDL2 window surface + its joystick */\n'
     '#include "gfx_soft.h"        /* the software rasterizer (no GPU on the MiSTer) */\n'
     '#define TUROK_WM         gfx_mister\n'
     '#define TUROK_RAPI       gfx_soft_api\n'
     '#define TUROK_SAVEPNG(p) gfx_soft_save_ppm(p)\n'
     '#elif defined(GFX_USE_EGL)\n', 1),
])
edit('port/src/audio.c', [
    ('#if defined(GFX_USE_SDL2)\n', '#if defined(GFX_USE_SDL2) || defined(GFX_USE_MISTER)\n', 'all'),
])

# The pad's A and B in the menus only (2026-12-02): gfx_mister.cpp asserts the raw N64 A / B while a menu is
# up or the game is not in play, and backs out with g_turok_menu_cancel as the 3DS does. The 3DS-only menu
# predicate and the two menu-cancel consumers become port-wide (the PC SDL2 backend never sets the flag).
edit('src/PR/tengine/tengine.c', [
    ('#ifdef PLATFORM_3DS\n/* 3DS: is any pause/options/load menu on screen?',
     '#ifdef PLATFORM_PORT\n/* 3DS and MiSTer: is any pause/options/load menu on screen?', 1),
    ('''	return (pApp->m_Pause.m_Mode != PAUSE_NULL) || pApp->m_bOptions || pApp->m_bLoad;
}
#endif
''', '''	return (pApp->m_Pause.m_Mode != PAUSE_NULL) || pApp->m_bOptions || pApp->m_bLoad;
}
/* MiSTer (gfx_mister.cpp): whether the pad's A / B are the menu's confirm / back now: a menu is up, or the
 * game is not in play (title, gamepak, game over, credits...). In play they would be Turok's next / previous
 * weapon (tcontrol.c SelectWeaponNext / Prev), which the pad's bound actions cover. */
int turokMenuInputWanted(void)
{
	CEngineApp *pApp = GetApp();
	if (!pApp) return 1;
	return turokMenuActive() || pApp->m_Mode != MODE_GAME;
}
#endif
''', 1),
])
edit('src/PR/tengine/pause.c', [
    ('#ifdef PLATFORM_3DS\n		/* 3DS: B (cancel) from the in-game pause menu backs out = resume the game.',
     '#ifdef PLATFORM_PORT\n		/* 3DS and MiSTer: B (cancel) from the in-game pause menu backs out = resume the game.', 1),
])
edit('src/PR/tengine/options.c', [
    ('#ifdef PLATFORM_3DS\n		/* 3DS: B (cancel) backs out of the options screen',
     '#ifdef PLATFORM_PORT\n		/* 3DS and MiSTer: B (cancel) backs out of the options screen', 1),
])

# No "quit game" in the pause menu on the MiSTer (Jess, 2026-12-02: no End Game / Quit in a running game's menu;
# leaving is the OSD's Reset or another core): the PC port's item, under PLATFORM_PORT, is left out when the
# build defines TUROK_MISTER (tools/build_mister.sh, GAME_D). The enum, the text and the case go together.
edit('src/PR/tengine/pause.h', [
    ('#ifdef PLATFORM_PORT\n	PAUSE_QUIT,',
     '#if defined(PLATFORM_PORT) && !defined(TUROK_MISTER) /* MiSTer: no quit item (WindyCityJess, 2026-12-02) */\n	PAUSE_QUIT,', 1),
])
edit('src/PR/tengine/pause.c', [
    ('#ifdef PLATFORM_PORT\nstatic char	text_quit[]',
     '#if defined(PLATFORM_PORT) && !defined(TUROK_MISTER)\nstatic char	text_quit[]', 1),
    ('#ifdef PLATFORM_PORT\n	text_quit,\n#endif',
     '#if defined(PLATFORM_PORT) && !defined(TUROK_MISTER)\n	text_quit,\n#endif', 1),
    ('#ifdef PLATFORM_PORT\n				case PAUSE_QUIT:',
     '#if defined(PLATFORM_PORT) && !defined(TUROK_MISTER)\n				case PAUSE_QUIT:', 1),
])

# The RGBA16 texture import eight texels a step in NEON (2026-12-05; the perf goal). In play Turok imports ~224
# textures a frame (the cart cache relocates them, the content check re-uploads), and the byte-wise loop was the
# hottest spot of the whole game (11 percent of the CPU in the sampled level-1 start). 5-to-8-bit by (v << 3) | (v >> 2),
# within one of v * 255 / 31.
edit('port/fast3d/gfx_pc.cpp', [
    ('#include "gfx_pc.h"\n', '#include "gfx_pc.h"\n#if defined(__ARM_NEON) || defined(__ARM_NEON__)\n#include <arm_neon.h>   /* the RGBA16 import (MiSTer, 2026-12-05) */\n#endif\n', 1),
    ('''    uint8_t *dest = tex_upload_buffer;
    for (uint32_t i = 0; i < size_bytes / 2; i++, dest += 4) {
        const uint16_t col16 = (addr[2 * i] << 8) | addr[2 * i + 1];
        const uint8_t a = col16 & 1;
        const uint8_t r = col16 >> 11;
        const uint8_t g = (col16 >> 6) & 0x1f;
        const uint8_t b = (col16 >> 1) & 0x1f;
        dest[0] = SCALE_5_8(r);
        dest[1] = SCALE_5_8(g);
        dest[2] = SCALE_5_8(b);
        dest[3] = a ? 255 : 0;
    }
''', '''    uint8_t *dest = tex_upload_buffer;
    uint32_t i = 0;
    const uint32_t n16 = size_bytes / 2;
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
    /* eight texels a step (MiSTer, 2026-12-05): the words to host order, the fields by shifts, 5 to 8 bits by
     * (v << 3) | (v >> 2), the four planes interleaved by the store */
    const uint16x8_t m5 = vdupq_n_u16(31), m1 = vdupq_n_u16(1);
    for (; i + 8 <= n16; i += 8, dest += 32) {
        const uint16x8_t col = vreinterpretq_u16_u8(vrev16q_u8(vld1q_u8(addr + 2 * i)));
        const uint16x8_t r5 = vshrq_n_u16(col, 11), g5 = vandq_u16(vshrq_n_u16(col, 6), m5), b5 = vandq_u16(vshrq_n_u16(col, 1), m5);
        uint8x8x4_t px;
        px.val[0] = vmovn_u16(vorrq_u16(vshlq_n_u16(r5, 3), vshrq_n_u16(r5, 2)));
        px.val[1] = vmovn_u16(vorrq_u16(vshlq_n_u16(g5, 3), vshrq_n_u16(g5, 2)));
        px.val[2] = vmovn_u16(vorrq_u16(vshlq_n_u16(b5, 3), vshrq_n_u16(b5, 2)));
        px.val[3] = vmovn_u16(vmulq_n_u16(vandq_u16(col, m1), 255));
        vst4_u8(dest, px);
    }
#endif
    for (; i < n16; i++, dest += 4) {
        const uint16_t col16 = (addr[2 * i] << 8) | addr[2 * i + 1];
        const uint8_t a = col16 & 1;
        const uint8_t r = col16 >> 11;
        const uint8_t g = (col16 >> 6) & 0x1f;
        const uint8_t b = (col16 >> 1) & 0x1f;
        dest[0] = SCALE_5_8(r);
        dest[1] = SCALE_5_8(g);
        dest[2] = SCALE_5_8(b);
        dest[3] = a ? 255 : 0;
    }
''', 1),
])

# The texture cache keyed by the texture's content signature instead of its address (2026-12-05). Turok's cart cache
# streams textures through reused addresses, so an address-keyed entry is found stale (the content check) and the
# texture imported again: 224 imports a frame standing at the level-1 start, with their uploads and cold caches.
# With the signature as the key the same content is the same entry whatever its address. An entry freed by address
# (gfx_texture_cache_delete) is no longer found that way and ages out through the LRU instead; the content check
# stays and still catches a hash collision's wrong content.
edit('port/fast3d/gfx_pc.cpp', [
    ('''    const uint32_t content_sig = tex_content_sig(orig_addr, loaded_texture.size_bytes);
#else
    const uint32_t content_sig = 0;
#endif
    if (gfx_texture_cache_lookup(i, key, content_sig)) {''', '''    const uint32_t content_sig = tex_content_sig(orig_addr, loaded_texture.size_bytes);
    if (content_sig) key.texture_addr = (const uint8_t *)(uintptr_t)content_sig;   /* keyed by its content (MiSTer, 2026-12-05) */
#else
    const uint32_t content_sig = 0;
#endif
    if (gfx_texture_cache_lookup(i, key, content_sig)) {''', 1),
])

# The per-vertex float divisions of gfx_sp_tri1 as multiplications (2026-12-05; the perf goal). The Cortex-A9's VFP
# divides in ~15-30 cycles without pipelining, and every vertex of every triangle (12,000 a frame at the level-1
# start) divided its texture coordinates by the texture size and the shift, and its colours and fog by 255: the
# sampled hot lines of the interpreter. The reciprocals once per triangle (and a table for the shifts); the values
# differ by at most an ulp.
edit('port/fast3d/gfx_pc.cpp', [
    ('''    struct GfxClipParameters clip_parameters = gfx_rapi->get_clip_parameters();

    for (int i = 0; i < 3; i++) {
        float z = v_arr[i]->z, w = v_arr[i]->w;''', '''    struct GfxClipParameters clip_parameters = gfx_rapi->get_clip_parameters();

    /* the texture sizes' reciprocals once per triangle (MiSTer, 2026-12-05: no per-vertex divisions) */
    float inv_tw[2] = { 0.f, 0.f }, inv_th[2] = { 0.f, 0.f };
    for (int t = 0; t < 2; t++) {
        if (used_textures[t]) { inv_tw[t] = 1.0f / tex_width[t]; inv_th[t] = 1.0f / tex_height[t]; }
    }
    static const float k_shift_inv[11] = { 1.f, 1.f / 2, 1.f / 4, 1.f / 8, 1.f / 16, 1.f / 32, 1.f / 64, 1.f / 128,
                                           1.f / 256, 1.f / 512, 1.f / 1024 };
    const float k_inv255 = 1.0f / 255.0f;

    for (int i = 0; i < 3; i++) {
        float z = v_arr[i]->z, w = v_arr[i]->w;''', 1),
    ('''                if (shifts <= 10) {
                    u /= 1 << shifts;''', '''                if (shifts <= 10) {
                    u *= k_shift_inv[shifts];''', 1),
    ('''                if (shiftt <= 10) {
                    v /= 1 << shiftt;''', '''                if (shiftt <= 10) {
                    v *= k_shift_inv[shiftt];''', 1),
    ('''            buf_vbo[buf_vbo_len++] = u / tex_width[t];
            buf_vbo[buf_vbo_len++] = v / tex_height[t];''', '''            buf_vbo[buf_vbo_len++] = u * inv_tw[t];
            buf_vbo[buf_vbo_len++] = v * inv_th[t];''', 1),
    ('''                buf_vbo[buf_vbo_len++] = (tex_width2[t] - 0.5f) / tex_width[t];''',
     '''                buf_vbo[buf_vbo_len++] = (tex_width2[t] - 0.5f) * inv_tw[t];''', 1),
    ('''                buf_vbo[buf_vbo_len++] = (tex_height2[t] - 0.5f) / tex_height[t];''',
     '''                buf_vbo[buf_vbo_len++] = (tex_height2[t] - 0.5f) * inv_th[t];''', 1),
    ('''            buf_vbo[buf_vbo_len++] = rdp.fog_color.r / 255.0f;
            buf_vbo[buf_vbo_len++] = rdp.fog_color.g / 255.0f;
            buf_vbo[buf_vbo_len++] = rdp.fog_color.b / 255.0f;
            buf_vbo[buf_vbo_len++] = v_arr[i]->fog / 255.0f; // fog factor''', '''            buf_vbo[buf_vbo_len++] = rdp.fog_color.r * k_inv255;
            buf_vbo[buf_vbo_len++] = rdp.fog_color.g * k_inv255;
            buf_vbo[buf_vbo_len++] = rdp.fog_color.b * k_inv255;
            buf_vbo[buf_vbo_len++] = v_arr[i]->fog * k_inv255; // fog factor''', 1),
    ('''                if (k == 0) {
                    buf_vbo[buf_vbo_len++] = color->r / 255.0f;
                    buf_vbo[buf_vbo_len++] = color->g / 255.0f;
                    buf_vbo[buf_vbo_len++] = color->b / 255.0f;
                } else {
                    buf_vbo[buf_vbo_len++] = color->a / 255.0f;
                }''', '''                if (k == 0) {
                    buf_vbo[buf_vbo_len++] = color->r * k_inv255;
                    buf_vbo[buf_vbo_len++] = color->g * k_inv255;
                    buf_vbo[buf_vbo_len++] = color->b * k_inv255;
                } else {
                    buf_vbo[buf_vbo_len++] = color->a * k_inv255;
                }''', 1),
])

# Each loaded vertex's floats emitted once per run of triangle commands (2026-12-09; the Pinedra build's level-1 profile:
# gfx_sp_tri1's vertex loop the interpreter's hottest lines). A G_TRI1 / G_TRI2 / G_TRI4 changes no state, and a
# vertex is used by ~2.7 triangles, so its texture coordinates, fog and colour inputs come out the same each time:
# they are kept per loaded vertex and copied while no other command has run since (an epoch bumped by every other
# command, by gfx_sp_reset and by the rectangles and lines, which do not use the cache). The culling's x / w and y / w
# the same way. The same floats, computed by the same code, in the same order: both builds' output is unchanged
# (mister/f3dtest.cpp checks it).
edit('port/fast3d/gfx_pc.cpp', [
    ('''static size_t buf_vbo_num_tris;
''', '''static size_t buf_vbo_num_tris;
/* the emitted floats of each loaded vertex, for the triangles of a run of triangle commands (MiSTer, 2026-12-09) */
static uint32_t f3d_vtx_epoch = 1;        /* bumped by every command that is not a triangle command */
static bool f3d_vtx_cache_on = false;     /* inside a G_TRI1, G_TRI2 or G_TRI4 */
static struct F3dVtxCache { uint32_t epoch, len; float f[64]; } f3d_vtx_cache[MAX_VERTICES];
static struct F3dCullCache { uint32_t epoch; float xw, yw; } f3d_cull_cache[MAX_VERTICES];
static inline void f3d_vtx_epoch_bump(void) {
    if (++f3d_vtx_epoch == 0) {           /* wrapped: no entry may match by chance */
        for (int k = 0; k < MAX_VERTICES; k++) f3d_vtx_cache[k].epoch = f3d_cull_cache[k].epoch = 0;
        f3d_vtx_epoch = 1;
    }
}
''', 1),
    ('''static void gfx_sp_reset() {
''', '''static void gfx_sp_reset() {
    f3d_vtx_cache_on = false;
    f3d_vtx_epoch_bump();
''', 1),
    ('''        uint32_t opcode = cmd->words.w0 >> 24;
''', '''        uint32_t opcode = cmd->words.w0 >> 24;
        /* the vertex cache: on for the triangle commands, any other command starts a new epoch (MiSTer, 2026-12-09) */
        f3d_vtx_cache_on = opcode == (uint8_t)G_TRI1 || opcode == (uint8_t)G_TRI2 || opcode == (uint8_t)G_TRI4;
        if (!f3d_vtx_cache_on) f3d_vtx_epoch_bump();
''', 1),
    ('''        float dx1 = v1->x / (v1->w) - v2->x / (v2->w);
        float dy1 = v1->y / (v1->w) - v2->y / (v2->w);
        float dx2 = v3->x / (v3->w) - v2->x / (v2->w);
        float dy2 = v3->y / (v3->w) - v2->y / (v2->w);''', '''        /* x / w and y / w once per vertex and epoch (MiSTer, 2026-12-09): the same quotients */
        float q[3][2];
        const uint8_t qi[3] = { vtx1_idx, vtx2_idx, vtx3_idx };
        for (int k = 0; k < 3; k++) {
            const struct LoadedVertex* qv = k == 0 ? v1 : (k == 1 ? v2 : v3);
            if (f3d_vtx_cache_on && !is_rect && qi[k] < MAX_VERTICES) {
                F3dCullCache &cc = f3d_cull_cache[qi[k]];
                if (cc.epoch != f3d_vtx_epoch) { cc.xw = qv->x / (qv->w); cc.yw = qv->y / (qv->w); cc.epoch = f3d_vtx_epoch; }
                q[k][0] = cc.xw; q[k][1] = cc.yw;
            } else {
                q[k][0] = qv->x / (qv->w); q[k][1] = qv->y / (qv->w);
            }
        }
        float dx1 = q[0][0] - q[1][0];
        float dy1 = q[0][1] - q[1][1];
        float dx2 = q[2][0] - q[1][0];
        float dy2 = q[2][1] - q[1][1];''', 1),
    ('''        float z = v_arr[i]->z, w = v_arr[i]->w;
        if (clip_parameters.z_is_from_0_to_1) {''', '''        float z = v_arr[i]->z, w = v_arr[i]->w;
        const uint8_t f3d_vi = i == 0 ? vtx1_idx : (i == 1 ? vtx2_idx : vtx3_idx);
        const bool f3d_cache = f3d_vtx_cache_on && !is_rect && f3d_vi < MAX_VERTICES;
        const size_t f3d_start = buf_vbo_len;
        if (f3d_cache && f3d_vtx_cache[f3d_vi].epoch == f3d_vtx_epoch) {
            /* emitted before in this run of triangle commands: the same floats (MiSTer, 2026-12-09) */
            const F3dVtxCache &c = f3d_vtx_cache[f3d_vi];
            for (uint32_t k = 0; k < c.len; k++) buf_vbo[buf_vbo_len + k] = c.f[k];
            buf_vbo_len += c.len;
            continue;
        }
        if (clip_parameters.z_is_from_0_to_1) {''', 1),
    ('''        }
    }

    if (++buf_vbo_num_tris == MAX_BUFFERED) {''', '''        }
        if (f3d_cache && buf_vbo_len - f3d_start <= 64) {
            F3dVtxCache &c = f3d_vtx_cache[f3d_vi];
            c.len = (uint32_t)(buf_vbo_len - f3d_start);
            for (uint32_t k = 0; k < c.len; k++) c.f[k] = buf_vbo[f3d_start + k];
            c.epoch = f3d_vtx_epoch;
        }
    }
    /* this triangle's state work kept for the next of the run (the preamble skip below; MiSTer, 2026-12-09) */
    if (!f3d_pre_hit && f3d_vtx_cache_on && !is_rect) {
        f3d_pre.epoch = f3d_vtx_epoch; f3d_pre.comb = comb; f3d_pre.tm = tm;
        for (int i = 0; i < 2; i++) {
            f3d_pre.tex_width[i] = tex_width[i]; f3d_pre.tex_height[i] = tex_height[i];
            f3d_pre.tex_width2[i] = tex_width2[i]; f3d_pre.tex_height2[i] = tex_height2[i];
            f3d_pre.used_textures[i] = used_textures[i];
        }
        f3d_pre.num_inputs = num_inputs;
    }

    if (++buf_vbo_num_tris == MAX_BUFFERED) {''', 1),
])

# The triangle's state work once per run of triangle commands (2026-12-09, with the vertex cache above): the combiner
# lookup, the texture loop (tile sizes, clamp bits, an integer division a texture), the shader's inputs. Within a run
# of G_TRI1 / G_TRI2 / G_TRI4 no state changes, so the first triangle's results are the next ones' (its changes of
# GL state, texture imports and flushes happen on the first triangle, as before).
edit('port/fast3d/gfx_pc.cpp', [
    ('''static void gfx_sp_tri1(uint8_t vtx1_idx, uint8_t vtx2_idx, uint8_t vtx3_idx, bool is_rect) {
''', '''/* the first triangle's state work of a run of triangle commands, for the next ones (MiSTer, 2026-12-09) */
static struct F3dPre {
    uint32_t epoch;
    ColorCombiner *comb;
    uint32_t tm, tex_width[2], tex_height[2], tex_width2[2], tex_height2[2];
    uint8_t num_inputs;
    bool used_textures[2];
} f3d_pre;

static void gfx_sp_tri1(uint8_t vtx1_idx, uint8_t vtx2_idx, uint8_t vtx3_idx, bool is_rect) {
''', 1),
    ('''    bool depth_test = ((rsp.geometry_mode & G_ZBUFFER)''', '''    /* the state work below is the run's first triangle's (MiSTer, 2026-12-09) */
    const bool f3d_pre_hit = f3d_vtx_cache_on && !is_rect && f3d_pre.epoch == f3d_vtx_epoch;
    bool depth_test = ((rsp.geometry_mode & G_ZBUFFER)''', 1),
    ('''    ColorCombiner* comb = gfx_lookup_or_create_color_combiner(key);
''', '''    ColorCombiner* comb = f3d_pre_hit ? f3d_pre.comb : gfx_lookup_or_create_color_combiner(key);
''', 1),
    ('''    for (int i = 0; i < 2; i++) {
        // TODO: fix this; for now just ignore smaller mips
        const uint32_t tile = rdp.first_tile_index + gfx_lod_tile_offset(i);
        if (comb->used_textures[i]) {''', '''    for (int i = 0; i < 2 && !f3d_pre_hit; i++) {
        // TODO: fix this; for now just ignore smaller mips
        const uint32_t tile = rdp.first_tile_index + gfx_lod_tile_offset(i);
        if (comb->used_textures[i]) {''', 1),
    ('''    struct ShaderProgram* prg = comb->prg[tm];
''', '''    if (f3d_pre_hit) {
        tm = f3d_pre.tm;
        for (int i = 0; i < 2; i++) {
            tex_width[i] = f3d_pre.tex_width[i]; tex_height[i] = f3d_pre.tex_height[i];
            tex_width2[i] = f3d_pre.tex_width2[i]; tex_height2[i] = f3d_pre.tex_height2[i];
        }
    }
    struct ShaderProgram* prg = comb->prg[tm];
''', 1),
    ('''    gfx_rapi->shader_get_info(prg, &num_inputs, used_textures);
''', '''    if (f3d_pre_hit) { num_inputs = f3d_pre.num_inputs; used_textures[0] = f3d_pre.used_textures[0]; used_textures[1] = f3d_pre.used_textures[1]; }
    else gfx_rapi->shader_get_info(prg, &num_inputs, used_textures);
''', 1),
])
