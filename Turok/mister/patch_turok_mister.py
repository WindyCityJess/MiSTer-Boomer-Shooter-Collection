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
