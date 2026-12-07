/* xnengine 2D: IMG images, CFA animations, FNT fonts (docs/formats/img-cfa.md, fnt.md) and the DOS HUD
 * (docs/game-logic/damage-hud.md: PANEL0 at y 160, the bars, the weapon counts in FONT0004, the compass, the
 * crosshair, the gun in hand above the panel). */
#include "xn.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <math.h>

static unsigned u16(const uint8_t *b) { return b[0] | (b[1] << 8); }
static unsigned u32(const uint8_t *b) { return b[0] | (b[1] << 8) | (b[2] << 16) | ((unsigned)b[3] << 24); }

/* ------------------------------------------------------------------ IMG */
#define MAX_IMG 128
static struct { char name[16]; img_t *im; } s_img[MAX_IMG];
static int s_nimg;

img_t *img_get(const char *name) {
    int i; uint32_t n; uint8_t *b; img_t *im = NULL;
    for (i = 0; i < s_nimg; i++) if (!strcasecmp(s_img[i].name, name)) return s_img[i].im;
    b = archive_read("MDMDIMGS.BSA", name, &n);
    if (!b) b = file_read(name, &n);
    if (b && n >= 12) {
        int w = (int)u16(b + 4), h = (int)u16(b + 6);
        if (w > 0 && h > 0 && 12 + (uint32_t)w * h <= n) {
            im = calloc(1, sizeof *im);
            im->x = (int)u16(b); im->y = (int)u16(b + 2); im->w = w; im->h = h;
            im->px = malloc((size_t)w * h); memcpy(im->px, b + 12, (size_t)w * h);
        }
    }
    free(b);
    if (s_nimg < MAX_IMG) { snprintf(s_img[s_nimg].name, sizeof s_img[s_nimg].name, "%s", name); s_img[s_nimg++].im = im; }
    return im;
}

/* ------------------------------------------------------------------ CFA (the 16-bit layout of the 320 x 200 art) */
#define MAX_CFA 64
static struct { char name[16]; cfa_t *c; } s_cfa[MAX_CFA];
static int s_ncfa;

cfa_t *cfa_get(const char *name) {
    int i; uint32_t n; uint8_t *b; cfa_t *c = NULL;
    for (i = 0; i < s_ncfa; i++) if (!strcasecmp(s_cfa[i].name, name)) return s_cfa[i].c;
    b = archive_read("MDMDIMGS.BSA", name, &n);
    if (b && n >= 14) {
        int w = (int)u16(b), h = (int)u16(b + 2), nf = b[11], k;
        if (w > 0 && h > 0 && nf > 0 && 12 + nf * 2 <= (int)n) {
            c = calloc(1, sizeof *c);
            c->w = w; c->h = h; c->x = (int)u16(b + 6); c->y = (int)u16(b + 8);
            c->px = calloc(nf, sizeof *c->px);
            for (k = 0; k < nf; k++) {
                uint32_t off = u16(b + 12 + k * 2), end = k + 1 < nf ? u16(b + 12 + (k + 1) * 2) : n, o = 0;
                uint8_t *dst = calloc((size_t)w * h, 1);
                const uint8_t *s = b + off;
                if (off >= n || end > n || end < off) { free(dst); break; }
                while (s < b + end && o < (uint32_t)(w * h)) {
                    int ch = *s++;
                    if (ch < 0x80) { int cnt = ch + 1; while (cnt-- && o < (uint32_t)(w * h) && s < b + end) dst[o++] = *s++; }
                    else { int cnt = ch - 0x7F; uint8_t v = s < b + end ? *s++ : 0; while (cnt-- && o < (uint32_t)(w * h)) dst[o++] = v; }
                }
                c->px[c->frames++] = dst;
            }
        }
    }
    free(b);
    if (s_ncfa < MAX_CFA) { snprintf(s_cfa[s_ncfa].name, sizeof s_cfa[s_ncfa].name, "%s", name); s_cfa[s_ncfa++].c = c; }
    return c;
}

/* ------------------------------------------------------------------ FNT */
static uint8_t *s_font[12];
static uint32_t s_fontn[12];

static const uint8_t *font(int f) {
    if (f < 0 || f > 11) return NULL;
    if (!s_font[f]) { char nm[16]; snprintf(nm, sizeof nm, "FONT%04d.FNT", f); s_font[f] = file_read(nm, &s_fontn[f]); }
    return s_font[f];
}

int font_height(int f) { const uint8_t *b = font(f); return b ? (int)u16(b + 2) : 8; }

/* the advance of one character */
static int glyph_w(const uint8_t *b, int ch) {
    int i;
    if (ch == ' ' || ch < 0x21 || ch > 0x110) return (int)u16(b) + 1;
    i = ch - 0x21;
    if (u16(b + 6 + i * 4) == 0 && ch >= 'a' && ch <= 'z') i = ch - 32 - 0x21;   /* an empty lower case: its capital */
    return (int)u16(b + 6 + i * 4) + 1;
}

int text_width(int f, const char *s) {
    const uint8_t *b = font(f); int w = 0;
    if (!b) return 0;
    for (; *s; s++) w += glyph_w(b, (unsigned char)*s);
    return w;
}

void draw_text(int f, int x, int y, int colour, const char *s) {
    const uint8_t *b = font(f); int lh;
    if (!b) return;
    lh = (int)u16(b + 2);
    for (; *s; s++) {
        int ch = (unsigned char)*s, i, gw, gx, gy;
        uint32_t off;
        if (ch == ' ' || ch < 0x21 || ch > 0x110) { x += (int)u16(b) + 1; continue; }
        i = ch - 0x21;
        if (u16(b + 6 + i * 4) == 0 && ch >= 'a' && ch <= 'z') i = ch - 32 - 0x21;
        off = u16(b + 4 + i * 4); gw = (int)u16(b + 6 + i * 4);
        for (gy = 0; gy < lh; gy++) {
            unsigned word;
            if (off + gy * 2 + 2 > s_fontn[f]) break;
            word = u16(b + off + gy * 2);
            for (gx = 0; gx < gw && gx < 16; gx++)
                if ((word >> (15 - gx)) & 1) {
                    int px = x + gx, py = y + gy;
                    if (px >= 0 && px < SCR_W && py >= 0 && py < SCR_H) g_fb[py * SCR_W + px] = (uint8_t)colour;
                }
        }
        x += gw + 1;
    }
}

/* ------------------------------------------------------------------ blits */
void blit(const uint8_t *px, int w, int h, int x, int y, int trans) {
    int yy, xx;
    for (yy = 0; yy < h; yy++) {
        int sy = y + yy;
        if (sy < 0 || sy >= SCR_H) continue;
        for (xx = 0; xx < w; xx++) {
            int sx = x + xx; uint8_t c = px[yy * w + xx];
            if (sx < 0 || sx >= SCR_W || (trans && c == 0)) continue;
            g_fb[sy * SCR_W + sx] = c;
        }
    }
}

void blit_part(const img_t *im, int sx0, int sw, int x, int y, int trans) {
    int yy, xx;
    for (yy = 0; yy < im->h; yy++) {
        int sy = y + yy;
        if (sy < 0 || sy >= SCR_H) continue;
        for (xx = 0; xx < sw; xx++) {
            int sx = x + xx, u = sx0 + xx; uint8_t c;
            if (sx < 0 || sx >= SCR_W) continue;
            u %= im->w; if (u < 0) u += im->w;
            c = im->px[yy * im->w + u];
            if (trans && c == 0) continue;
            g_fb[sy * SCR_W + sx] = c;
        }
    }
}

void fill_rect(int x, int y, int w, int h, int c) {
    int yy, xx;
    for (yy = y; yy < y + h; yy++) for (xx = x; xx < x + w; xx++)
        if (xx >= 0 && xx < SCR_W && yy >= 0 && yy < SCR_H) g_fb[yy * SCR_W + xx] = (uint8_t)c;
}

/* ------------------------------------------------------------------ the HUD */
void hud_draw(const hud_t *h) {
    img_t *panel = img_get("PANEL0.IMG"), *bar = img_get("PANELBAR.IMG"), *aim = img_get(h->vehicle ? "CROSHAIR.IMG" : "MDMAIM.IMG"), *comp = img_get("COMPASS.IMG");
    char num[16];
    /* the gun: frame `frame` of WEAPONnn.CFA, its left at the record's view x, its foot 14 below the view */
    if (h->gun >= 0 && h->gun_visible) {
        char nm[16]; cfa_t *c;
        snprintf(nm, sizeof nm, "WEAPON%02d.CFA", h->gun);
        c = cfa_get(nm);
        if (c && c->frames > 0) {
            int f = h->gun_frame < c->frames ? h->gun_frame : 0;
            blit(c->px[f], c->w, c->h, h->gun_x, 160 + 14 - c->h + h->gun_dip, 1);
        }
    }
    if (aim && h->crosshair) blit(aim->px, aim->w, aim->h, 160 - aim->w / 2, 80 - aim->h / 2, 1);
    if (!h->panel) return;
    if (panel) blit(panel->px, panel->w, panel->h, panel->x, 160, 0);
    if (bar) {
        int wh = (int)(bar->w * h->health + 0.5f), wa = (int)(bar->w * h->armour + 0.5f), yy, xx;
        if (wh > bar->w) wh = bar->w;
        if (wa > bar->w) wa = bar->w;
        for (yy = 0; yy < bar->h; yy++) for (xx = 0; xx < bar->w; xx++) {
            if (xx < wh) g_fb[(185 + yy) * SCR_W + 172 + xx] = bar->px[yy * bar->w + xx];
            if (xx < wa) g_fb[(169 + yy) * SCR_W + 172 + xx] = bar->px[yy * bar->w + xx];
        }
    }
    /* the weapons: icon and count */
    if (h->gun >= 0) {
        char nm[16]; img_t *ic;
        snprintf(nm, sizeof nm, "WEAPON%02d.IMG", h->gun);
        ic = img_get(nm);
        if (ic) blit(ic->px, ic->w, ic->h, 50 + (84 - ic->w) / 2 - 12, 180 + (18 - ic->h) / 2, 1);
        if (h->count >= 0) { snprintf(num, sizeof num, "%d", h->count); draw_text(4, 128 - text_width(4, num), 191, 0xB7, num); }
    }
    if (h->thrown >= 0) {
        char nm[16]; img_t *ic;
        snprintf(nm, sizeof nm, "WEAPON%02d.IMG", h->thrown);
        ic = img_get(nm);
        if (ic) blit(ic->px, ic->w, ic->h, 3 + (40 - ic->w) / 2 - 6, 180 + (18 - ic->h) / 2, 1);
        if (h->thrown_count >= 0) { snprintf(num, sizeof num, "%d", h->thrown_count); draw_text(4, 38 - text_width(4, num), 191, 0xB7, num); }
    }
    /* the compass: a 37-pixel window on the ribbon, 148 pixels a turn, north at column 17 */
    if (comp) {
        int ang = ((int)(h->bearing * 2048.f / (2.f * (float)M_PI)) & 0x7FF);
        int scroll = (ang * -148 + 1024) >> 11;
        blit_part(comp, 17 - 18 - scroll, 37, 96, 163, 0);
    }
    /* the message box: up to 4 lines at (219, 164) */
    {
        int i, y = 164, lh = font_height(4) + 1;
        for (i = 0; i < 4; i++) if (h->msg[i][0]) { draw_text(4, 219, y, 0xB7, h->msg[i]); y += lh; }
    }
}
