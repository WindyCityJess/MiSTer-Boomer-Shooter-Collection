// Fate on the MiSTer: the screen. The messages of TEXT.DAT (select_item 0x380d8: 46-byte
// lines shown three seconds), the status panel (draw_status_panel 0x1067a: tile 0x82c with
// the counts and the three keys), the weapon in hand (render_gameplay_frame), the small tile
// text (0x385f4: digits and letters from tile 0x7c9). (WindyCityJess, written with AI
// assistance)

#include "fate.h"

static char gTextLines[64][47];
static int gNumTextLines;
static int gMessageIndex = -1, gMessageUntil;
static char gStatusBuffer[80];

void hud_init(void)
{
    int fil = kopen4load("TEXT.DAT", 0);
    gNumTextLines = 0;
    if (fil < 0) { buildprintf("fate: TEXT.DAT not found\n"); return; }
    while (gNumTextLines < 64 && kread(fil, gTextLines[gNumTextLines], 46) == 46) {
        char *p = gTextLines[gNumTextLines] + 45;
        gTextLines[gNumTextLines][46] = 0;
        while (p >= gTextLines[gNumTextLines] && *p == ' ') *p-- = 0;
        gNumTextLines++;
    }
    kclose(fil);
}

// a new game, a loaded one: no message of the game before
void hud_reset(void) { gMessageIndex = -1; gMessageUntil = 0; }

// a message line for three seconds (the same one again does not restart it)
void select_item(int message)
{
    if (message < 0 || message >= gNumTextLines) return;
    if (message != gMessageIndex) gMessageIndex = message;
    gMessageUntil = totalclock + 3 * FATE_TICRATE;
}

// draw_small_tile_text: letters and digits as tiles 0x7c9 + the character (0x7c4 for the
// others)
static void draw_small_text(int x, int y, int shade, const char *s)
{
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        int tile = -1;
        if (c >= 'A' && c <= 'Z') tile = 0x7c9 + c;
        else if (c >= 'a' && c <= 'z') tile = 0x7c9 + (c - 32);
        else if (c >= '0' && c <= '9') tile = 0x7c9 + c;
        else if (c == ' ') { x += 8; continue; }
        else tile = 0x7c4 + c;
        if (tile >= 0 && tile < MAXTILES && tilesizx[tile])
            rotatesprite(x << 16, y << 16, 65536, 0, (short)tile, (signed char)shade, 0, 0x92, gWindowLeft, gWindowTop, gWindowRight, gWindowBottom);
        x += 8;
    }
}

// draw_status_message (0x3462d): the font tiles 0xd8 (the glyph strip, 8 wide, by the
// character's column) and 0x98; the port prints with the engine's font instead
void draw_status_message(int x, int y, int col, const char *text)
{
    printext256(x, y, (short)col, -1, text, 1);
}

static void draw_number(int x, int y, int value, int shade)
{
    char buf[16];
    if (value < 0) value = 0;
    snprintf(buf, sizeof buf, "%d", value);
    draw_small_text(x, y, shade, buf);
}

int gCamX, gCamY, gCamZ, gCamHoriz;
short gCamAng, gCamSect;

// The projected crosshair (WindyCityJess, written with AI assistance, 2026-12-04; Jess: "Give all games a projected
// crosshair"): a small cross where the player's shot would land, traced as fire_player_projectile aims it (the
// angle and the pitch of the view) from the camera of the frame, and projected with the renderer's arithmetic.
static void draw_crosshair(fateplayer_t *pl)
{
    int vx, vy, vz, hitx, hity, hitz, dx, dy, depth, lat, xdimen, ydimen, halfx, xdsc, cosang, sinang, cvr, svr, horizpix, sx, sy, s, eyez;
    short hitsect, hitwall, hitspr, sect;
    if (pl->mode == 2 || pl->health < 0 || gCamSect < 0) return;
    sect = gCamSect;
    updatesector(gCamX, gCamY, &sect);
    if (sect < 0) return;
    eyez = gCamZ + 0x800;
    vx = sintable[(gCamAng + 512) & 2047] >> 5; vy = sintable[gCamAng & 2047] >> 5; vz = (100 - gCamHoriz) << 6;
    hitscan(gCamX, gCamY, eyez, sect, vx, vy, vz, &hitsect, &hitwall, &hitspr, &hitx, &hity, &hitz, 0xffff0030);
    if (hitsect < 0) return;
    xdimen = windowx2 - windowx1 + 1; ydimen = windowy2 - windowy1 + 1; halfx = xdimen >> 1;
    xdsc = scale(xdimen, yxaspect, 320);
    cosang = sintable[(gCamAng + 512) & 2047]; sinang = sintable[gCamAng & 2047];
    cvr = mulscale16(cosang, viewingrange); svr = mulscale16(sinang, viewingrange);
    dx = hitx - gCamX; dy = hity - gCamY;
    depth = dmulscale14(dx, cvr, dy, svr);
    if (depth <= 64) return;
    lat = dmulscale14(dy, cosang, -dx, sinang);
    horizpix = scale(gCamHoriz - 100, xdsc, viewingrange) + (ydimen >> 1);
    sx = windowx1 + halfx + scale(lat, halfx, depth);
    sy = windowy1 + horizpix + (scale(hitz - eyez, xdsc, depth) >> 13);
    if (sx < windowx1 + 16 || sx > windowx2 - 16 || sy < windowy1 + 16 || sy > windowy2 - 16) return;
    s = ydim / 200; if (s < 1) s = 1;
    drawline256((sx - 12 * s) << 12, sy << 12, (sx - 4 * s) << 12, sy << 12, 0x1f);
    drawline256((sx + 4 * s) << 12, sy << 12, (sx + 12 * s) << 12, sy << 12, 0x1f);
    drawline256(sx << 12, (sy - 12 * s) << 12, sx << 12, (sy - 4 * s) << 12, 0x1f);
    drawline256(sx << 12, (sy + 4 * s) << 12, sx << 12, (sy + 12 * s) << 12, 0x1f);
}

void draw_hud(void)
{
    fateplayer_t *pl = &gPlayer[gListener];
    int bottom = ydim - 1, right = xdim - 1, paneltop;

    draw_crosshair(pl);

    // the weapon in hand, swaying with the walk (draw_weapon_overlay)
    if (gWeaponTile && pl->mode != 2) {
        // the frame table's x and y are screen positions (320x200: the ready pistol at 142,144), not
        // offsets from the middle: adding the middle put every weapon below the screen (Jess, 2026-12-04:
        // "no gun sprite is drawn"). The fists' idle frame is tile 0 and is not drawn, as in the demo.
        extern int MiSTer_ViewBobOff(void);   // the OSD's View Bob Off: the weapon stays still (2026-12-16)
        int bob = MiSTer_ViewBobOff() ? 0 : (sintable[(gActorClock << 3) & 2047] * (pl->moved ? 6 : 2)) >> 11;
        int x = gWeaponX - 16 + (bob >> 1), y = gWeaponY + 9 + bob;
        rotatesprite(x << 16, y << 16, 65536, 0, gWeaponTile, (signed char)sector[pl->sect].floorshade, 0, 0x12, 0, 0, right, bottom);
    }
    // the inventory panel (cursor_mode; finv.c), drawn before the status meters as gameplay_frame does
    draw_inventory_panel();
    // the status meters (toggled_mode): panel tile 0x82c at the bottom, the counts
    if (gToggledMode) {
        paneltop = 200 - tilesizy[0x82c];
        rotatesprite(0, paneltop << 16, 65536, 0, 0x82c, 0, 0, 0x82, 0, 0, right, bottom);
        draw_number(27, paneltop + 13, gEffectCount, -1);
        draw_number(27, paneltop + 31, gSelectedWeapon >= 0 ? gItemStock[gSelectedWeapon] : 0, 1);
        draw_number(284, paneltop + 13, gStatusLeft / 10, -1);
        draw_number(284, paneltop + 31, pl->health / 10, 1);
        if (gLeftIcon) rotatesprite(9 << 16, (paneltop + 2) << 16, 65536, 0, 0x82a, 0, 0, 0x82, 0, 0, right, bottom);
        if (gMiddleIcon) rotatesprite(26 << 16, (paneltop + 2) << 16, 65536, 0, 0x829, 0, 0, 0x82, 0, 0, right, bottom);
        if (gRightIcon) rotatesprite(42 << 16, (paneltop + 2) << 16, 65536, 0, 0x82b, 0, 0, 0x82, 0, 0, right, bottom);
    }
    // the board's kill count at the top left (QOL.txt N5, 2026-12-17)
    if (pl->mode != 2) {
        int kills, total;
        fate_kill_count(&kills, &total);
        if (total > 0) {
            snprintf(gStatusBuffer, sizeof gStatusBuffer, "KILLS %d OF %d", kills, total);
            draw_status_message(4, 4, 0x1f, gStatusBuffer);
        }
    }
    // the message of the moment
    if (gMessageIndex >= 0 && totalclock < gMessageUntil) {
        const char *t = gTextLines[gMessageIndex];
        int w = (int)strlen(t) * 4;
        draw_status_message(xdim / 2 - w, ydim - 24, 0x49, t);
    }
    // dead: the game over line
    if (pl->health < 0) {
        draw_status_message(xdim / 2 - 40, ydim / 2, 0x1f, "YOU HAVE DIED");
        if (gDeathSteps > gDeathWaitSteps)
            draw_status_message(xdim / 2 - 70, ydim / 2 + 14, 0x1f, "PRESS FIRE TO TRY AGAIN");
    }
    (void)gStatusBuffer;
}
