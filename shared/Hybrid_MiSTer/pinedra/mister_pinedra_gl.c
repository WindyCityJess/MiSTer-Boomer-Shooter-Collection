// SPDX-License-Identifier: GPL-2.0-or-later
// Part of Hybrid_MiSTer (hps/LICENSE).
//
// The GL helper of the library on the Pinedra GPU core (hps/mister_pinedra.h,
// docs/PINEDRA.md): what the hybrid core draws itself (hybrid_host.sv), drawn
// with OpenGL 1.x by the program, which calls it between its frames:
//   MH_PndOverlay()    over a game's frame, before its swap: the FPS counter,
//                      the info box's text (MH_OSDInfo()), a message or list
//   MH_PndDrawScreen() the purple screen with the message or list, in the
//                      place of a frame (before the game's first)
// One texture of 128 x 64 (the library's 8x8 font, hps/mister_font.h, and a
// block of solid texels for the panels), made at the first call; every call
// is one draw of triangles from client arrays, with the state the program had
// saved and put back. Compiled only into a Pinedra build of a GL game (it
// needs the runtime's libGL.so.1): pinedra/build_probe.sh shows how.

#include "mister_hybrid.h"
#include "mister_pinedra.h"
#include "mister_font.h"

#include <GL/gl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifndef GL_TEXTURE0
#define GL_TEXTURE0 0x84C0
#define GL_TEXTURE1 0x84C1
#endif

#define ATLAS_W 128
#define ATLAS_H 64
#define SOLID 95 // the glyph slot of the solid block
#define MAX_QUADS 640

static GLuint atlas;
static float vx[MAX_QUADS * 12], vt[MAX_QUADS * 12];
static GLubyte vc[MAX_QUADS * 24];
static int quads;

// the frames a second: calls of MH_PndOverlay() in the last whole second
static int fps_count, fps_shown;
static struct timespec fps_since;

void MH_PndOverlayReset(void) {
    atlas = 0;
}

static void atlas_make(void) {
    static GLubyte px[ATLAS_H][ATLAS_W][4];
    int g, x, y;

    memset(px, 0, sizeof(px));
    for (g = 0; g < 96; g++) {
        int ox = (g % 16) * 8, oy = (g / 16) * 8;

        for (y = 0; y < 8; y++) {
            for (x = 0; x < 8; x++) {
                int on = g == SOLID ? 1 : (mh_font[g][y] >> x) & 1;

                px[oy + y][ox + x][0] = px[oy + y][ox + x][1] = px[oy + y][ox + x][2] = 255;
                px[oy + y][ox + x][3] = on ? 255 : 0;
            }
        }
    }
    glGenTextures(1, &atlas);
    glBindTexture(GL_TEXTURE_2D, atlas);
    // the filters before the image: the driver's one-pass upload (sdk docs/09-emulators.md)
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, ATLAS_W, ATLAS_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
}

// A quad of glyph slot `g` (scaled to w x h) at x, y in color rgba
static void quad(float x, float y, float w, float h, int g, uint32_t rgba) {
    float u0 = (float)((g % 16) * 8) / ATLAS_W, v0 = (float)((g / 16) * 8) / ATLAS_H;
    float u1 = u0 + 8.0f / ATLAS_W, v1 = v0 + 8.0f / ATLAS_H;
    float* p = vx + quads * 12;
    float* t = vt + quads * 12;
    GLubyte* c = vc + quads * 24;
    const float px[6] = { x, x + w, x + w, x, x + w, x };
    const float py[6] = { y, y, y + h, y, y + h, y + h };
    const float pu[6] = { u0, u1, u1, u0, u1, u0 };
    const float pv[6] = { v0, v0, v1, v0, v1, v1 };
    int i;

    if (quads >= MAX_QUADS) {
        return;
    }
    if (g == SOLID) {
        // the middle of the block: no edge texel
        u0 = u1 = ((g % 16) * 8 + 4.0f) / ATLAS_W;
        v0 = v1 = ((g / 16) * 8 + 4.0f) / ATLAS_H;
    }
    for (i = 0; i < 6; i++) {
        p[2 * i] = px[i];
        p[2 * i + 1] = py[i];
        t[2 * i] = g == SOLID ? u0 : pu[i];
        t[2 * i + 1] = g == SOLID ? v0 : pv[i];
        c[4 * i] = (GLubyte)(rgba >> 24);
        c[4 * i + 1] = (GLubyte)(rgba >> 16);
        c[4 * i + 2] = (GLubyte)(rgba >> 8);
        c[4 * i + 3] = (GLubyte)rgba;
    }
    quads++;
}

static void text(float x, float y, float s, const char* str, int n, uint32_t rgba) {
    int i;

    for (i = 0; i < n && str[i]; i++) {
        unsigned char ch = (unsigned char)str[i];

        if (ch > 32 && ch <= 126) {
            quad(x + i * 8 * s, y, 8 * s, 8 * s, ch - 32, rgba);
        }
    }
}

// The state saved, set for 2D drawing in window pixels, the quads drawn, the
// state put back
static void flush(int width, int height) {
    if (quads == 0) {
        return;
    }
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glPushClientAttrib(GL_CLIENT_ALL_ATTRIB_BITS);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, width, height, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glActiveTexture(GL_TEXTURE1);
    glDisable(GL_TEXTURE_2D);
    glActiveTexture(GL_TEXTURE0);
    glMatrixMode(GL_TEXTURE);
    glPushMatrix();
    glLoadIdentity();

    glViewport(0, 0, width, height);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glDisable(GL_TEXTURE_GEN_S);
    glDisable(GL_TEXTURE_GEN_T);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glShadeModel(GL_FLAT);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_TEXTURE_2D);
    if (atlas == 0) {
        atlas_make();
    }
    glBindTexture(GL_TEXTURE_2D, atlas);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);

    glClientActiveTexture(GL_TEXTURE1);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glClientActiveTexture(GL_TEXTURE0);
    glDisableClientState(GL_NORMAL_ARRAY);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glVertexPointer(2, GL_FLOAT, 0, vx);
    glTexCoordPointer(2, GL_FLOAT, 0, vt);
    glColorPointer(4, GL_UNSIGNED_BYTE, 0, vc);
    glDrawArrays(GL_TRIANGLES, 0, quads * 6);
    quads = 0;

    glMatrixMode(GL_TEXTURE);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glPopClientAttrib();
    glPopAttrib();
}

// A window of 480 lines draws the font at 8 pixels, larger ones a whole
// multiple of that
static float unit(int height) {
    int s = height / 480;

    return s < 1 ? 1.0f : (float)s;
}

// The message's 4 lines (71 characters), a list's line on the pink bar
static void message_rows(const mh_pnd_screen* st, float cx, float y, float s) {
    float w = 71 * 8 * s, x = cx - w / 2;
    int l;

    for (l = 0; l < 4; l++) {
        float ly = y + l * 12 * s;

        if (st->list && l == st->selected) {
            quad(x - 4 * s, ly - 2 * s, w + 8 * s, 12 * s, SOLID, 0xE040A0FFu);
        }
        text(x, ly, s, st->lines[l], 71, 0xFFFFFFFFu);
    }
}

void MH_PndOverlay(int width, int height) {
    mh_pnd_screen st;
    struct timespec now;
    float s = unit(height);

    static int forced = -2; // MISTER_HYBRID_FPS=0|1: the counter off or on whatever the OSD says, as in the hybrid build

    if (!MH_PndScreen(&st)) {
        return;
    }
    if (forced == -2) {
        forced = getenv("MISTER_HYBRID_FPS") ? atoi(getenv("MISTER_HYBRID_FPS")) != 0 : -1;
    }
    if (forced >= 0) {
        st.fps_on = forced;
    }
    clock_gettime(CLOCK_MONOTONIC, &now);
    fps_count++;
    if (now.tv_sec != fps_since.tv_sec) {
        fps_shown = now.tv_sec == fps_since.tv_sec + 1 ? fps_count : 0;
        fps_count = 0;
        fps_since = now;
    }
    if (st.fps_on) {
        char n[8];

        snprintf(n, sizeof(n), "%d", fps_shown);
        quad(2 * s, 2 * s, (strlen(n) * 8 + 4) * s, 12 * s, SOLID, 0x00000099u);
        text(4 * s, 4 * s, s, n, 8, 0xFFFF00FFu);
    }
    if (st.toast[0]) {
        // Main_MiSTer's info box: lines of up to 30 characters in the middle
        char lines[4][32];
        int n = 0, k = 0, i, wide = 0;

        memset(lines, 0, sizeof(lines));
        for (i = 0; st.toast[i] && n < 4; i++) {
            if (st.toast[i] == '\n' || k == 30) {
                n++;
                k = 0;
                if (st.toast[i] == '\n') {
                    continue;
                }
            }
            if (n < 4) {
                lines[n][k++] = st.toast[i];
            }
        }
        n = n < 4 ? n + 1 : 4;
        for (i = 0; i < n; i++) {
            int len = (int)strlen(lines[i]);
            wide = len > wide ? len : wide;
        }
        {
            float w = (wide * 8 + 16) * s, h = (n * 12 + 12) * s;
            float x = (width - w) / 2, y = (height - h) / 2;

            quad(x, y, w, h, SOLID, 0x202020E0u);
            for (i = 0; i < n; i++) {
                text(x + 8 * s, y + (8 + i * 12) * s, s, lines[i], 30, 0xFFFFFFFFu);
            }
        }
    }
    if (st.message) {
        float h = 4 * 12 * s + 12 * s, y = height - h - 24 * s;

        quad(0, y, (float)width, h, SOLID, 0x7F30A0E8u);
        message_rows(&st, width / 2.0f, y + 8 * s, s);
    }
    flush(width, height);
}

void MH_PndDrawScreen(int width, int height) {
    mh_pnd_screen st;
    float s = unit(height), cx = width / 2.0f;
    static const char title[] = "MiSTer";
    static const char sub[] = "Hybrid Core Framework on the Pinedra GPU";

    MH_PndScreen(&st);
    // the hybrid core's background (WALL_BG of hybrid_host.sv)
    glClearColor(0x7F / 255.0f, 0x30 / 255.0f, 0xA0 / 255.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    text(cx - (sizeof(title) - 1) * 8 * 4 * s / 2, height * 0.30f, 4 * s, title, 16, 0xFFFFFFFFu);
    text(cx - (sizeof(sub) - 1) * 8 * s / 2, height * 0.30f + 40 * s, s, sub, 64, 0xFFFFFFC0u);
    if (st.message) {
        message_rows(&st, cx, height * 0.62f, s);
    }
    flush(width, height);
}
