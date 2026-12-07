/* softtest.cpp — the software rasterizer (gfx_soft.cpp) on the PC, without the game: known triangles
 * through the GfxRenderingAPI, written as a PPM to look at. MiSTer port, 2026-11-29.
 *   softtest out.ppm
 * Draws: a checker-textured quad (TEXEL0 * shade, alpha), a flat colour triangle in front of it, a
 * half-transparent blended quad, a fogged quad, and a decal over the first quad. */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <vector>
#include <PR/gbi.h>
#include "gfx_rendering_api.h"
#include "gfx_cc.h"
#include "gfx_soft.h"

static uint64_t cc_id(int c0, int c1, int c2, int c3, int a0, int a1, int a2, int a3) {
    uint64_t id = 0;
    const int rgb[4] = { c0, c1, c2, c3 }, alpha[4] = { a0, a1, a2, a3 };
    for (int k = 0; k < 4; k++) { id |= (uint64_t)rgb[k] << (k * 4); id |= (uint64_t)alpha[k] << (16 + k * 4); }
    return id;
}

static void quad(std::vector<float> &v, float x0, float y0, float x1, float y1, float z, const float *extra, int nextra, bool tex) {
    /* two triangles, clip space with w = 1; texture coordinates 0..1 (repeat twice) */
    const float pos[6][4] = { {x0,y0,z,1},{x1,y0,z,1},{x1,y1,z,1}, {x0,y0,z,1},{x1,y1,z,1},{x0,y1,z,1} };
    const float uv[6][2] = { {0,0},{2,0},{2,2}, {0,0},{2,2},{0,2} };
    for (int i = 0; i < 6; i++) {
        for (int k = 0; k < 4; k++) v.push_back(pos[i][k]);
        if (tex) { v.push_back(uv[i][0]); v.push_back(uv[i][1]); }
        for (int k = 0; k < nextra; k++) v.push_back(extra[k]);
    }
}

int main(int argc, char **argv) {
    const char *out = argc > 1 ? argv[1] : "softtest.ppm";
    struct GfxRenderingAPI *r = &gfx_soft_api;
    r->init();
    r->update_framebuffer_parameters(0, 320, 240, 1, false, true, true, true);
    r->start_frame();
    r->start_draw_to_framebuffer(0, 1.f);
    r->clear_framebuffer(true, true);
    r->set_viewport(0, 0, 320, 240);
    r->set_scissor(0, 0, 320, 240);
    r->set_depth_range(0.f, 1.f);
    r->set_texture_filter(FILTER_LINEAR);

    /* a 8x8 checker texture, with an alpha hole in one square */
    uint8_t tex[8 * 8 * 4];
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
        uint8_t *p = &tex[(y * 8 + x) * 4];
        const bool on = ((x ^ y) & 1) != 0;
        p[0] = on ? 255 : 40; p[1] = on ? 200 : 40; p[2] = on ? 60 : 200; p[3] = (x == 2 && y == 2) ? 0 : 255;
    }
    uint32_t t = r->new_texture();
    r->select_texture(0, t, true);
    r->upload_texture(tex, 8, 8, false);
    r->set_sampler_parameters(0, true, G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMIRROR | G_TX_WRAP, false);

    /* shader A: TEXEL0 * INPUT1 (rgb and alpha), with alpha, texture edge (alpha test) */
    const uint64_t idA = cc_id(SHADER_TEXEL0, SHADER_0, SHADER_INPUT_1, SHADER_0, SHADER_TEXEL0, SHADER_0, SHADER_INPUT_1, SHADER_0);
    struct ShaderProgram *pA = r->create_and_load_new_shader(idA, SHADER_OPT_ALPHA | SHADER_OPT_TEXTURE_EDGE);
    r->set_depth_mode(true, true, true, false, ZMODE_OPA);
    r->set_use_alpha(false, false);
    {
        std::vector<float> v;
        const float shade[4] = { 1.f, 1.f, 1.f, 1.f };
        quad(v, -0.9f, -0.9f, 0.3f, 0.3f, 0.5f, shade, 4, true);
        r->load_shader(pA);
        r->draw_triangles(v.data(), v.size(), 2);
    }
    /* shader B: flat INPUT1 colour, no alpha: a red triangle in front (z smaller) */
    const uint64_t idB = cc_id(SHADER_0, SHADER_0, SHADER_0, SHADER_INPUT_1, SHADER_0, SHADER_0, SHADER_0, SHADER_INPUT_1);
    struct ShaderProgram *pB = r->create_and_load_new_shader(idB, 0);
    {
        float v[] = { -0.5f,-0.6f, 0.0f, 1.f, 1.f,0.1f,0.1f,
                       0.4f,-0.2f, 0.0f, 1.f, 1.f,0.1f,0.1f,
                      -0.2f, 0.5f, 0.0f, 1.f, 1.f,0.9f,0.1f };
        r->load_shader(pB);
        r->draw_triangles(v, sizeof(v) / sizeof(float), 1);
    }
    /* shader C: INPUT1 with alpha, blended: a half-transparent blue quad over the right side */
    const uint64_t idC = cc_id(SHADER_0, SHADER_0, SHADER_0, SHADER_INPUT_1, SHADER_0, SHADER_0, SHADER_0, SHADER_INPUT_1);
    struct ShaderProgram *pC = r->create_and_load_new_shader(idC, SHADER_OPT_ALPHA);
    r->set_use_alpha(true, false);
    r->set_depth_mode(true, false, true, false, ZMODE_XLU);
    {
        std::vector<float> v;
        const float c[4] = { 0.2f, 0.4f, 1.f, 0.5f };
        quad(v, 0.1f, -0.7f, 0.95f, 0.7f, 0.2f, c, 4, false);
        r->load_shader(pC);
        r->draw_triangles(v.data(), v.size(), 2);
    }
    /* shader D: textured + fog (the fog floats follow the texture coordinates): a quad in the top-left */
    const uint64_t idD = cc_id(SHADER_TEXEL0, SHADER_0, SHADER_INPUT_1, SHADER_0, SHADER_0, SHADER_0, SHADER_0, SHADER_INPUT_1);
    struct ShaderProgram *pD = r->create_and_load_new_shader(idD, SHADER_OPT_ALPHA | SHADER_OPT_FOG);
    r->set_use_alpha(false, false);
    r->set_depth_mode(true, true, true, false, ZMODE_OPA);
    {
        std::vector<float> v;
        const float extra[8] = { 0.6f, 0.6f, 0.7f, 0.6f,  1.f, 1.f, 1.f, 1.f };   /* fog rgb + factor, then input1 */
        quad(v, -0.95f, 0.4f, -0.3f, 0.95f, 0.8f, extra, 8, true);
        r->load_shader(pD);
        r->draw_triangles(v.data(), v.size(), 2);
    }
    /* a decal (ZMODE_DEC) at the same depth as quad A, green: must show over it */
    r->set_depth_mode(true, true, true, false, ZMODE_DEC);
    {
        float v[] = { -0.8f,-0.8f, 0.5f, 1.f, 0.1f,1.f,0.1f,
                      -0.4f,-0.8f, 0.5f, 1.f, 0.1f,1.f,0.1f,
                      -0.8f,-0.4f, 0.5f, 1.f, 0.1f,1.f,0.1f };
        r->load_shader(pB);
        r->draw_triangles(v, sizeof(v) / sizeof(float), 1);
    }
    /* perspective: a textured quad receding into the distance (w varies), top right */
    r->set_depth_mode(true, true, true, false, ZMODE_OPA);
    {
        float v[] = {
            0.3f, 0.4f, 0.0f, 1.f,  0.f, 0.f,  1.f,1.f,1.f,1.f,
            0.9f, 0.4f, 0.0f, 1.f,  4.f, 0.f,  1.f,1.f,1.f,1.f,
            2.7f, 2.8f, 2.7f, 3.f,  4.f, 4.f,  1.f,1.f,1.f,1.f,
            0.3f, 0.4f, 0.0f, 1.f,  0.f, 0.f,  1.f,1.f,1.f,1.f,
            2.7f, 2.8f, 2.7f, 3.f,  4.f, 4.f,  1.f,1.f,1.f,1.f,
            0.9f, 2.8f, 2.7f, 3.f,  0.f, 4.f,  1.f,1.f,1.f,1.f,
        };
        /* the far vertices' positions are clip space (already multiplied by w = 3); the attributes are not */
        r->load_shader(pA);
        r->draw_triangles(v, sizeof(v) / sizeof(float), 2);
    }
    r->end_frame();
    unsigned tris, pixels, uploads;
    r->start_frame();
    gfx_soft_stats(&tris, &pixels, &uploads);
    printf("softtest: %u triangles, %u pixels, %u uploads\n", tris, pixels, uploads);
    return gfx_soft_save_ppm(out);
}
