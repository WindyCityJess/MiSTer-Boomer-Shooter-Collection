// Rock'n Shaolin on the MiSTer: the view, the HUD, the palette tints, the overhead map and the
// messages (View.java, Quotes.java, Ken Silverman's drawoverheadmap). (WindyCityJess, written with AI assistance)
#include "lsp.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

int cfg_hudsize = 65536;
int cfg_showexit = 0;
int cfg_showmessages = 1;
int followmode, followx, followy, followvel, followsvel, followa;
float followang;
int screenpeek = 0;

static int nPalDiff, nPalDelay, rtint, gtint, btint;

// Build's fog: 15 is the game's clear view, 13, 11, 9 the darkening of a hurt player
void lsp_setvisibility(int v)
{
    if (v < 1) v = 1;
    visibility = 512 * 15 / v;
    parallaxvisibility = 512;
}

void MarkSectorSeen(int sect)
{
    int startwall, endwall, j;
    if (sect < 0 || sect >= numsectors) return;
    if (((1 << (sect & 7)) & show2dsector[sect >> 3]) == 0) {
        show2dsector[sect >> 3] |= (unsigned char)(1 << (sect & 7));
        startwall = sector[sect].wallptr;
        endwall = startwall + sector[sect].wallnum;
        for (j = startwall; j < endwall; j++) show2dwall[j >> 3] |= (unsigned char)(1 << (j & 7));
    }
}

static void analyzesprites(int snum)
{
    int i, k, dax = gPlayer[snum].x, day = gPlayer[snum].y, n = spritesortcnt;

    for (i = 0; i < n; i++) {
        spritetype *tspr = &tsprite[i];
        short owner = tspr->owner;
        int dx = tspr->x - dax, dy = tspr->y - day;
        if (owner < 0) continue;
        k = getangle(dx, dy);
        k = (((tspr->ang + 3072 + 128 - k) & 2047) >> 8) & 7;
        switch (tspr->picnum) {
        case 275: case 339:
            if (k <= 4) { tspr->picnum += (k + 3) & 4; tspr->cstat &= ~4; }
            else { tspr->picnum += ((8 - k + 3) & 4); tspr->cstat |= 4; }
            break;
        case BLUEDUDE: case GREENDUDE: case REDDUDE: case PURPLEDUDE: case YELLOWDUDE:
            if (sprite[owner].statnum == CHASE || sprite[owner].statnum == GUARD) {
                if (k <= 4) { tspr->picnum += 4 * k; tspr->cstat &= ~4; }
                else { tspr->picnum += 4 * (8 - k); tspr->cstat |= 4; }
            }
            if (spritesortcnt < MAXSPRITESONSCREEN - 2 && sprite[owner].sectnum >= 0) {   // a shadow on the floor
                int fz = sector[sprite[owner].sectnum].floorz;
                if (fz > gPlayer[snum].z) {
                    spritetype *sh = &tsprite[spritesortcnt];
                    int camangle;
                    *sh = *tspr;
                    camangle = getangle(dax - sh->x, day - sh->y);
                    sh->x -= mulscale16(sintable[(camangle + 512) & 2047], 100);
                    sh->y += mulscale16(sintable[(camangle + 1024) & 2047], 100);
                    sh->z = fz + 1;
                    sh->statnum = 99;
                    sh->yrepeat = (unsigned char)(tspr->yrepeat >> 3);
                    if (sh->yrepeat < 4) sh->yrepeat = 4;
                    sh->shade = 127;
                    sh->cstat |= 2;
                    spritesortcnt++;
                }
            }
            break;
        }
    }
}

void drawscreen(int snum, int smoothratio)
{
    lspplayer_t *pl = &gPlayer[snum];
    int cposx = pl->x, cposy = pl->y, cposz = pl->z, czoom = pl->zoom, cz, fz, i;
    float choriz = pl->horiz + pl->nBobbing, cang = pl->ang;
    short csect = pl->sectnum;

    if (csect < 0) return;
    if (!lsp_menu_isopen()) {
        float da = lsp_clampangle(cang - pl->oang + 1024) - 1024;
        cposx = pl->ox + mulscale16(cposx - pl->ox, smoothratio);
        cposy = pl->oy + mulscale16(cposy - pl->oy, smoothratio);
        cposz = pl->oz + mulscale16(cposz - pl->oz, smoothratio);
        choriz = pl->ohoriz + ((choriz - pl->ohoriz) * smoothratio) / 65536.0f;
        cang = lsp_clampangle(pl->oang + (da * smoothratio) / 65536.0f);
        czoom = pl->ozoom + mulscale16(czoom - pl->ozoom, smoothratio);
    }
    getzsofslope(csect, cposx, cposy, &cz, &fz);
    if (cposz < cz + (4 << 8)) cposz = cz + (4 << 8);
    if (cposz > fz - (4 << 8)) cposz = fz - (4 << 8);
    if (pl->gViewMode != kView2DIcon) {
        drawrooms(cposx, cposy, cposz, (short)cang, (int)choriz, csect);
        analyzesprites(snum);
        drawmasks();
        // the camera of this frame, for the projected crosshair (drawweapons; WindyCityJess, 2026-12-04)
        gCamX = cposx; gCamY = cposy; gCamZ = cposz; gCamAng = (short)cang; gCamHoriz = (int)choriz; gCamSect = csect;
        for (i = 0; i < numsectors; i++)
            if (gotsector[i >> 3] & (1 << (i & 7))) MarkSectorSeen(i);
    }
    if (pl->gViewMode != kView3D) {
        if (followmode) { cposx = followx; cposy = followy; cang = (float)followa; }
        if (pl->gViewMode == kView2DIcon) {
            clearview(0);
            drawmapview(cposx, cposy, czoom, (short)cang);
        }
        drawoverheadmap(cposx, cposy, czoom, (short)cang);
        {   // the level's kills on the map (QOL.txt live stats; the end-of-level screen has them per enemy kind;
            // WindyCityJess, written with AI assistance, 2026-12-16)
            extern int nEnemyKills, nEnemyMax;
            extern void lsp_text(int x, int y, const char *s, int col, int shade, int shadow);
            char buf[40];
            sprintf(buf, "kills %d of %d", nEnemyKills, nEnemyMax);
            lsp_text(8, 12, buf, 4, 0, 1);
        }
    }
}

// ---- text: the engine's 8x8 font at the HUD's scale ----
static int hudscale(int v) { return scale(v, ydim, 200); }

void lsp_text(int x, int y, const char *s, int col, int shade, int shadow)
{
    int sx = scale(x, xdim, 320), sy = hudscale(y);
    if (shadow) printext256(sx + 1, sy + 1, 0, -1, s, 0);
    printext256(sx, sy, (short)col, -1, s, 0);
    (void)shade;
}

int lsp_textwidth(const char *s) { return (int)strlen(s) * 8; }

void lsp_textcenter(int y, const char *s, int col, int shadow)
{
    lsp_text(160 - lsp_textwidth(s) / 2, y, s, col, 0, shadow);
}

// ---- the HUD (View.java drawbar) ----
static void gauge(int x, int y, int tile, int value, int max)
{
    int w = tilesizx[tile], len = max > 0 ? value * w / (2 * max) : 0, sx = scale(x, xdim, 320);
    if (len <= 0) return;
    rotatesprite(x << 16, y << 16, 65536, 0, (short)tile, 0, 0, 2 | 8 | 16, 0, 0, sx + scale(len, xdim, 320) - 1, ydim - 1);
}

void drawbar(int x, int y, int sc, int snum)
{
    lspplayer_t *pl = &gPlayer[snum];
    char buf[32];
    int i, ix;

    (void)sc;
    rotatesprite((x - 6) << 16, (y + 4) << 16, 65536, 0, 611, 64, 0, 1 | 2 | 8 | 16 | 32, 0, 0,
                 scale(x + 230, xdim, 320), hudscale(y + 45));
    y += 10;
    if (pl->nWeapon > 6) {
        lsp_text(x, y, "mana:  ", 197, 0, 1);
        gauge(x + 7 * 8, y, 641, pl->nMana, MAXMANNA);
    } else {
        lsp_text(x, y, "ammo:  ", 120, 0, 1);
        gauge(x + 7 * 8, y, 640, pl->nAmmo[pl->nLastChoosedWeapon & 15], MAXAMMO);
    }
    y += 10;
    lsp_text(x, y, "health:", 175, 0, 1);
    gauge(x + 8 * 8, y, 641, pl->nHealth, MAXHEALTH);
    y += 10;
    ix = x;
    for (i = 1; i < 13; i++) {
        int icon = getIcon(i);
        if (icon <= 0) continue;
        rotatesprite((ix + 1) << 16, (y + 1) << 16, 65536, 0, (short)icon, 48, 0, 2 | 8 | 16, 0, 0, xdim - 1, ydim - 1);
        if (pl->nAmmo[i] != 0) rotatesprite(ix << 16, y << 16, 65536, 0, (short)icon, 0, 0, 2 | 8 | 16, 0, 0, xdim - 1, ydim - 1);
        if (pl->nWeapon == i) {   // the chosen weapon: a bar under it
            int sx = scale(ix, xdim, 320), sy = hudscale(y + 14);
            drawline256(sx << 12, sy << 12, (sx + scale(16, xdim, 320)) << 12, sy << 12, 175);
        }
        ix += 19;
    }
    sprintf(buf, "%d", pl->nHealth);
    (void)buf;
}

void viewDrawStats(int x, int y, int zoom)
{
    char buf[48];
    int sec = (totalmoves / 30) % 60, minutes = (totalmoves / (30 * 60)) % 60, hours = (totalmoves / (30 * 3600)) % 60;
    (void)zoom;
    if (gPlayer[screenpeek].gViewMode == kView3D) return;
    y -= 20;
    sprintf(buf, "k: %d / %d", nEnemyKills, nEnemyMax);
    lsp_text(x, y, buf, 4, 0, 1);
    sprintf(buf, "t: %02d:%02d:%02d", hours, minutes, sec);
    lsp_text(x, y + 8, buf, 4, 0, 1);
}

// ---- the palette tints: a flash when hurt, picking things up ----
static void applytint(void)
{
    int m = rtint > gtint ? rtint : gtint;
    if (btint > m) m = btint;
    if (m > 63) m = 63;
    if (m <= 0) { setpalettefade(0, 0, 0, 0); return; }
    setpalettefade((unsigned char)lsp_clamp(rtint * 4, 0, 255), (unsigned char)lsp_clamp(gtint * 4, 0, 255),
                   (unsigned char)lsp_clamp(btint * 4, 0, 255), (unsigned char)m);
}

void TintPalette(int r, int g, int b)
{
    int nDiff;
    r = lsp_clamp(r, 0, 63); g = lsp_clamp(g, 0, 63); b = lsp_clamp(b, 0, 63);
    if (g != 0 && gtint > 64) return;
    gtint += g;
    if (r != 0 && rtint > 64) return;
    rtint += r;
    if (b != 0 && btint > 64) return;
    btint += b;
    nDiff = r;
    if (nDiff <= g) nDiff = g;
    if (nDiff <= b) nDiff = b;
    nPalDiff += nDiff;
    nPalDelay = 0;
    applytint();
}

void GrabPalette(void)
{
    nPalDiff = nPalDelay = 0;
    rtint = gtint = btint = 0;
    setpalettefade(0, 0, 0, 0);
}

void FixPalette(void)
{
    if (nPalDiff == 0) return;
    if (nPalDelay-- > 0) return;
    nPalDelay = 1;
    nPalDiff -= 3; if (nPalDiff < 0) nPalDiff = 0;
    rtint -= 3; if (rtint < 0) rtint = 0;
    gtint -= 3; if (gtint < 0) gtint = 0;
    btint -= 3; if (btint < 0) btint = 0;
    applytint();
}

// ---- the overhead map (Ken Silverman's, with the Java port's colours) ----
void drawoverheadmap(int cposx, int cposy, int czoom, short cang)
{
    int i, j, k, x1, y1, x2, y2, x3, y3, ox, oy, startwall, endwall, xvect, yvect, xvect2, yvect2;
    unsigned char col;
    walltype *wal, *wal2;
    int pspr = gPlayer[screenpeek].nSprite;

    xvect = sintable[(-cang) & 2047] * czoom;
    yvect = sintable[(1536 - cang) & 2047] * czoom;
    xvect2 = mulscale16(xvect, yxaspect);
    yvect2 = mulscale16(yvect, yxaspect);

    for (i = 0; i < numsectors; i++) {
        if (!(show2dsector[i >> 3] & (1 << (i & 7)))) continue;
        startwall = sector[i].wallptr;
        endwall = sector[i].wallptr + sector[i].wallnum;
        for (j = startwall, wal = &wall[startwall]; j < endwall; j++, wal++) {
            k = wal->nextwall;
            if (k >= 0) {
                if ((show2dwall[j >> 3] & (1 << (j & 7))) == 0) continue;
                if (k > j && (show2dwall[k >> 3] & (1 << (k & 7)))) continue;
                col = 175;   // a red wall: another sector behind it
            } else {
                col = 4;     // white
                if (sector[i].lotag == 97 || sector[i].lotag == 98 || sector[i].lotag == 99) {
                    if (!cfg_showexit) continue;
                    col = 120;
                    if (sector[i].lotag == 99) col = (unsigned char)(col + (totalclock & 10));
                }
            }
            ox = wal->x - cposx; oy = wal->y - cposy;
            x1 = dmulscale16(ox, xvect, -oy, yvect) + (xdim << 11);
            y1 = dmulscale16(oy, xvect2, ox, yvect2) + (ydim << 11);
            wal2 = &wall[wal->point2];
            ox = wal2->x - cposx; oy = wal2->y - cposy;
            x2 = dmulscale16(ox, xvect, -oy, yvect) + (xdim << 11);
            y2 = dmulscale16(oy, xvect2, ox, yvect2) + (ydim << 11);
            drawline256(x1, y1, x2, y2, col);
        }
    }
    // the player: an arrow
    if (pspr >= 0) {
        spritetype *spr = &sprite[pspr];
        ox = spr->x - cposx; oy = spr->y - cposy;
        x1 = dmulscale16(ox, xvect, -oy, yvect);
        y1 = dmulscale16(oy, xvect2, ox, yvect2);
        ox = (sintable[(spr->ang + 512) & 2047] >> 7);
        oy = (sintable[(spr->ang) & 2047] >> 7);
        x2 = dmulscale16(ox, xvect, -oy, yvect);
        y2 = dmulscale16(oy, xvect, ox, yvect);
        x3 = mulscale16(x2, yxaspect);
        y3 = mulscale16(y2, yxaspect);
        col = 31;
        drawline256(x1 - x2 + (xdim << 11), y1 - y3 + (ydim << 11), x1 + x2 + (xdim << 11), y1 + y3 + (ydim << 11), col);
        drawline256(x1 - y2 + (xdim << 11), y1 + x3 + (ydim << 11), x1 + x2 + (xdim << 11), y1 + y3 + (ydim << 11), col);
        drawline256(x1 + y2 + (xdim << 11), y1 - x3 + (ydim << 11), x1 + x2 + (xdim << 11), y1 + y3 + (ydim << 11), col);
    }
}

// ---- messages (Quotes.java) ----
#define kMaxQuotes 16
#define showQuotes 4
#define quoteTime 500
static struct { char text[80]; int time; } quotes[kMaxQuotes];
static int numQuotes, hideQuotes, totalQuotes;

void resetQuotes(void)
{
    numQuotes = totalQuotes = hideQuotes = 0;
}

void viewSetMessage(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(quotes[totalQuotes].text, sizeof quotes[0].text, fmt, ap);
    va_end(ap);
    buildprintf("%s\n", quotes[totalQuotes].text);
    quotes[totalQuotes].time = 4 * quoteTime + lockclock;
    totalQuotes = (totalQuotes + 1) % kMaxQuotes;
    numQuotes++;
    if (numQuotes > showQuotes) {
        hideQuotes = (hideQuotes + 1) % kMaxQuotes;
        numQuotes = showQuotes;
    }
}

void viewDisplayMessage(void)
{
    int i, y = 10;
    if (!cfg_showmessages || lsp_menu_isopen()) return;
    for (i = 0; i < numQuotes; i++) {
        int q = (i + hideQuotes) % kMaxQuotes;
        if (lockclock < quotes[q].time) {
            lsp_text(10, y, quotes[q].text, 4, 0, 1);
            y += 11;
        } else {
            numQuotes--;
            hideQuotes = (hideQuotes + 1) % kMaxQuotes;
            i--;
        }
    }
}
