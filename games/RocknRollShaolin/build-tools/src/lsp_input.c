// Rock'n Shaolin on the MiSTer: keyboard and pad to the game's input (Factory/LSPInput.java). The
// pad comes through the engine: its 8 actions as joyb bits in the jfSW core's J1 order (Fire, Open,
// Jump, Crouch, Next Weapon, Use Item, Map, Menu), its sticks as joyaxis[0..3], its d-pad as the
// arrow keys. (WindyCityJess, written with AI assistance)
#include "lsp.h"
#include <math.h>
#include <string.h>

int cfg_autorun = 1;
int lsp_osdgod, lsp_osdclip, lsp_osdtriggers;

// Build scan codes
enum {
    SC_ESC = 0x01, SC_1 = 0x02, SC_2 = 0x03, SC_3 = 0x04, SC_MINUS = 0x0c, SC_EQUALS = 0x0d, SC_BACKSPACE = 0x0e, SC_TAB = 0x0f,
    SC_Q = 0x10, SC_W = 0x11, SC_E = 0x12, SC_ENTER = 0x1c, SC_LCTRL = 0x1d, SC_A = 0x1e, SC_S = 0x1f, SC_D = 0x20, SC_F = 0x21,
    SC_SEMICOLON = 0x27, SC_APOSTROPHE = 0x28, SC_GRAVE = 0x29, SC_LSHIFT = 0x2a, SC_Z = 0x2c, SC_COMMA = 0x33, SC_PERIOD = 0x34,
    SC_LALT = 0x38, SC_SPACE = 0x39, SC_CAPSLOCK = 0x3a, SC_F1 = 0x3b, SC_F5 = 0x3f, SC_F6 = 0x40, SC_F9 = 0x43, SC_F10 = 0x44,
    SC_PAUSE = 0x59, SC_UP = 0xc8, SC_PGUP = 0xc9, SC_LEFT = 0xcb, SC_RIGHT = 0xcd, SC_DOWN = 0xd0, SC_PGDN = 0xd1, SC_KPENTER = 0x9c
};
// the pad's actions (joyb bits)
enum { PAD_FIRE, PAD_OPEN, PAD_JUMP, PAD_CROUCH, PAD_NEXTWEAPON, PAD_USEITEM, PAD_MAP, PAD_MENU };

static unsigned char lastkey[256];
static int lastjoyb;
static int lPlayerXVel, lPlayerYVel, crouchtoggle;

void lsp_input_init(void)
{
    memset(lastkey, 0, sizeof lastkey);
    lastjoyb = 0;
}

void lsp_input_reset(void)
{
    lPlayerXVel = lPlayerYVel = 0;
}

static int key(int sc) { return keystatus[sc] != 0; }
static int padheld(int a) { return (joyb >> a) & 1; }
static int padpressed(int a) { return ((joyb & ~lastjoyb) >> a) & 1; }

int lsp_keypressed(int sc) { return keystatus[sc] && !lastkey[sc]; }
int lsp_padpressed(int a) { return padpressed(a); }

void lsp_input_endframe(void)
{
    memcpy(lastkey, keystatus, sizeof lastkey);
    lastjoyb = joyb;
}

void lsp_getinput(lspinput_t *in)
{
    int vel = 0, svel = 0, keymove, keyturn, running;
    float angvel = 0, horiz = 0, angle, cs, sn, xvel, yvel, len, stickx, sticky, lookx, looky;
    static int lastgod = -1;

    memset(in, 0, sizeof *in);
    lsp_osdtriggers = mistercheatbits(&lsp_osdgod, &lsp_osdclip);
    if (lsp_osdgod != lastgod) {
        lastgod = lsp_osdgod;
        if (mapnum > 0) gPlayer[myconnectindex].nPlayerStatus = lsp_osdgod ? 5 : 0;
    }
    if (lsp_menu_isopen()) goto done;

    if (lsp_keypressed(SC_A) || padpressed(PAD_JUMP)) in->bits |= 1;
    if (key(SC_Z) || padheld(PAD_CROUCH) || crouchtoggle) in->bits |= 2;
    if (key(SC_PGUP)) in->bits |= 4;
    if (key(SC_PGDN)) in->bits |= 8;
    if (key(SC_LSHIFT)) in->bits |= 256;
    if (lsp_keypressed(SC_SPACE) || lsp_keypressed(SC_E) || padpressed(PAD_OPEN)) in->bits |= 1024;
    if (key(SC_LCTRL) || padheld(PAD_FIRE)) in->bits |= 2048;
    if (lsp_keypressed(SC_1)) in->bits |= 1 << 14;
    if (lsp_keypressed(SC_2)) in->bits |= 2 << 14;
    if (lsp_keypressed(SC_3)) in->bits |= 3 << 14;
    if (lsp_keypressed(SC_SEMICOLON) || padpressed(PAD_USEITEM)) in->bits |= 4 << 14;
    if (lsp_keypressed(SC_APOSTROPHE) || padpressed(PAD_NEXTWEAPON)) in->bits |= 5 << 14;
    if (lsp_keypressed(SC_Q)) in->bits |= 6 << 14;
    if (lsp_keypressed(SC_PAUSE)) in->bits |= 1 << 17;
    if (lsp_keypressed(SC_CAPSLOCK)) cfg_autorun = !cfg_autorun;

    keymove = 20 * TICSPERFRAME;
    keyturn = 32 * TICSPERFRAME;
    running = (!cfg_autorun && (in->bits & 256)) || (!(in->bits & 256) && cfg_autorun);
    if (running) { keymove = 32 * TICSPERFRAME; keyturn = 48 * TICSPERFRAME; }

    if (key(SC_LALT)) {   // strafe with the turn keys
        if (key(SC_LEFT)) svel += keymove;
        if (key(SC_RIGHT)) svel -= keymove;
    } else {
        if (key(SC_LEFT)) angvel -= keyturn;
        else if (key(SC_RIGHT)) angvel += keyturn;
    }
    if (key(SC_COMMA)) svel += keymove;
    if (key(SC_PERIOD)) svel -= keymove;
    if (key(SC_UP) || key(SC_W)) vel += keymove;
    if (key(SC_DOWN) || key(SC_S)) vel -= keymove;

    // the sticks: left moves, right turns and looks
    stickx = joyaxis[0] / 32768.0f; sticky = joyaxis[1] / 32768.0f;
    lookx = joyaxis[2] / 32768.0f; looky = -joyaxis[3] / 32768.0f;
    if (fabsf(stickx) < 0.15f) stickx = 0; if (fabsf(sticky) < 0.15f) sticky = 0;
    if (fabsf(lookx) < 0.15f) lookx = 0; if (fabsf(looky) < 0.15f) looky = 0;
    if (looky != 0) horiz = lsp_clamp((int)(horiz + 4.0f * looky), -(ydim >> 1), 100 + (ydim >> 1));
    if (lookx != 0) angvel = (float)lsp_clamp((int)(angvel + 80.0f * lookx), -1024, 1024);
    if (sticky != 0) vel = lsp_clamp((int)(vel - 80 * TICSPERFRAME * sticky), -128, 127);
    if (stickx != 0) svel = lsp_clamp((int)(svel - 80 * TICSPERFRAME * stickx), -128, 127);

    if (svel < 0) { svel += 2 * TICSPERFRAME; if (svel > 0) svel = 0; }
    if (svel > 0) { svel -= 2 * TICSPERFRAME; if (svel < 0) svel = 0; }
    if (vel < 0) { vel += 2 * TICSPERFRAME; if (vel > 0) vel = 0; }
    if (vel > 0) { vel -= 2 * TICSPERFRAME; if (vel < 0) vel = 0; }

    if (followmode && gPlayer[myconnectindex].gViewMode != kView3D) {
        followvel = vel; followsvel = svel; followang = angvel;
        goto done;
    }
    angle = lsp_clampangle(gPlayer[myconnectindex].ang);
    cs = (float)sintable[((int)angle + 512) & 2047];
    sn = (float)sintable[(int)angle & 2047];
    xvel = vel * cs + svel * sn;
    yvel = vel * sn - svel * cs;
    len = sqrtf(xvel * xvel + yvel * yvel);
    if (len > (float)(keymove << 14)) {
        xvel = (xvel / len) * (float)(keymove << 14);
        yvel = (yvel / len) * (float)(keymove << 14);
    }
    lPlayerXVel += (int)(xvel * 0.17f);
    lPlayerYVel += (int)(yvel * 0.17f);
    lPlayerXVel = mulscale16(lPlayerXVel, 0xD000);
    lPlayerYVel = mulscale16(lPlayerYVel, 0xD000);
    if (lsp_klabs(lPlayerXVel) < 2048 && lsp_klabs(lPlayerYVel) < 2048) lPlayerXVel = lPlayerYVel = 0;
    in->xvel = lPlayerXVel;
    in->yvel = lPlayerYVel;
    in->angvel = angvel;
    in->horiz = horiz;
done:
    return;
}
