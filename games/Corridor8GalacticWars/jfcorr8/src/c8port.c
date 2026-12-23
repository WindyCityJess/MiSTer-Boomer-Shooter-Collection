// Corridor 8: Galactic Wars on the MiSTer (jfSW core): the program's entry
// and the few things of the DOS build environment the game modules used.
// The DOS game was hosted by Ken's BUILD editor: its ExtInit() runs the whole
// game when not in editor mode. Here app_main() sets the engine up the
// MiSTer way and calls that ExtInit().
#include "icorp.h"
#include "osd.h"
#include "version.h"
#include "sos.h"
#ifdef MISTER_HYBRID
#include "mister_port.h"
#include "music.h"
#include "cache1d.h"
#include "baselayer.h"
#include <stdlib.h>
#include <string.h>
#endif

extern char tkeys[256];
#ifdef MISTER_HYBRID
int MH_ReadPaddles(int *left, int *right);   // hps/mister_triggers.c: L4 / R4 of an 8BitDo pad (2026-12-09)
#endif
int xdimgame = 320, ydimgame = 200, bppgame = 8, forcesetup = 1;
char tempbuf[8192];
// the BUILD editor's globals the game shares with it (Ken's build.c)
int posx, posy, posz, kensplayerheight;
short ang, cursectnum;
char buildkeys[20];
char names[9216][17];
// the DOS runtime's program arguments the game's checkParms() reads
int _argc;
char **_argv;

// referenced by code the optimizer drops in a release build (an -O0 build links them)
__attribute__((weak)) const unsigned char appicon_bmp[1];
__attribute__((weak)) const int appicon_bmp_size = 0;

void c8_misterinit(void) { }

// A crash reports itself to the log (the MiSTer writes no core file):
// the signal and the raw backtrace, to symbolize with addr2line against
// the unstripped build (non-PIE, so the addresses are the binary's).
#include <signal.h>
#include <execinfo.h>
#include <unistd.h>
static void c8_crashreport(int sig) {
    void *frames[40];
    char line[64];
    int n = backtrace(frames, 40), i, len;
    len = snprintf(line, sizeof line, "c8 crash: signal %d, backtrace:\n", sig);
    write(1, line, len);
    for (i = 0; i < n; i++) {
        len = snprintf(line, sizeof line, "  %p\n", frames[i]);
        write(1, line, len);
    }
    signal(sig, SIG_DFL);
    raise(sig);
}
__attribute__((constructor)) static void c8_crashreport_init(void) {
    signal(SIGSEGV, c8_crashreport);
    signal(SIGBUS, c8_crashreport);
    signal(SIGILL, c8_crashreport);
    signal(SIGFPE, c8_crashreport);
    signal(SIGABRT, c8_crashreport);
}

void keytimerstuff(void) { }


// The pad as the game's action keys (the game reads keystatus[] through its
// keys[] table alone). joyb (the engine's MiSTer joystick update): bits 2..9
// are the core's eight buttons R B A L Y X Select Start; the d-pad, Menu OK
// and Start are already the arrow keys, Enter and Escape there. Buttons:
// R fire, B use, A jump (2026-11-19: as the OSD labels), L run, Y crouch, X strafe, Select map. Sticks:
// left moves and strafes, right turns and looks, as keys past a quarter.
extern int c8_invertlook; // readcfg.c, [MISTER] INVERT LOOK
extern int c8_deadzone;   // readcfg.c, [MISTER] DEAD ZONE
extern int c8_padbind[7]; // readcfg.c, [MISTER] PAD R .. PAD L2
static void c8_padkeys(void) {
    static const struct { int bit, key; } buttons[] = {
        { 2, KEYFIRE }, { 3, KEYUSE }, { 4, KEYJUMP }, { 5, KEYCROUCH },   // (L crouch, Y next weapon: patch_c8layout.py)
        { 7, KEYSTRAFE }, { 8, KEYMAP },
    };
    static const struct { int axis, sign, key; } sticks[] = {
        { 1, -1, KEYFWD }, { 1, 1, KEYBACK }, { 0, -1, KEYSTFL }, { 0, 1, KEYSTFR },
        { 2, -1, KEYLEFT }, { 2, 1, KEYRIGHT }, { 3, -1, KEYLKUP }, { 3, 1, KEYLKDN },
    };
    static int lastb, stickdown[8];
    { extern int misterjoydpadstrafekey; misterjoydpadstrafekey = (unsigned char)keys[KEYSTRAFE]; }   // MiSTer: d-pad left/right strafe (patch_dpadstrafe_game.py)
    int b = joyb, changed = b ^ lastb, k;
    {   // patch_c8padbind.py (2026-12-17): each button's action from c8_padbind[] (Joystick Options > PAD BUTTONS);
        // R B A L Y X L2 are joyb bits 2 3 4 5 6 7 10; Select (bit 8) stays the map
        static const int bits[7] = { 2, 3, 4, 5, 6, 7, 10 };
        static const int actkey[10] = { -1, KEYFIRE, KEYUSE, KEYJUMP, KEYCROUCH, KEYSTRAFE, KEYRUN, -1, -1, KEYCNTR };
        static int was[10], said[7] = { 1, 2, 3, 4, 7, 5, 8 };
        int act[10] = { 0 }, a2, p2;
        if (memcmp(said, c8_padbind, sizeof said)) {
            memcpy(said, c8_padbind, sizeof said);
            buildprintf("c8: pad buttons R %d B %d A %d L %d Y %d X %d L2 %d (Joystick Options, PAD BUTTONS)\n", said[0], said[1], said[2], said[3], said[4], said[5], said[6]);
        }
        for (p2 = 0; p2 < 7; p2++) if (((b >> bits[p2]) & 1) && c8_padbind[p2] >= 1 && c8_padbind[p2] <= 9) act[c8_padbind[p2]] = 1;
        for (a2 = 1; a2 < 10; a2++) {
            if (act[a2] == was[a2]) continue;
            if (actkey[a2] >= 0) keystatus[(unsigned char)keys[actkey[a2]]] = act[a2];
            else if (act[a2]) {   // 7 the next weapon, 8 the previous
                int ps = PLR_getPlayerSprite(myconnectindex);
                int step = a2 == 7 ? 1 : MAXWEAPONS - 1;
                if (ps >= 0) {
                    WEP_changeWeapon((currentWeapon[ps] + step) % MAXWEAPONS);
                    buildprintf("c8: weapon %d (Y / L2)\n", (currentWeapon[ps] + step) % MAXWEAPONS);
                }
            }
            was[a2] = act[a2];
        }
        if (changed & (1 << 8)) keystatus[(unsigned char)keys[KEYMAP]] = (b >> 8) & 1;
    }
    // L3: run on / off (L3) (QOL.txt toggle run, patch_c8runtoggle.py 2026-12-17): while on, the run key is down
    // for the game unless L is held, which then walks
#ifdef MISTER_HYBRID
    {
        extern int MH_ReadStickButtons(int *l3, int *r3);
        static int prev_l3, run_on;
        int l3 = 0, r3 = 0;
        MH_ReadStickButtons(&l3, &r3);
        if (l3 && !prev_l3) {
            run_on = !run_on;
            buildprintf("c8: run %s (L3)\n", run_on ? "on" : "off");
            if (!run_on) keystatus[(unsigned char)keys[KEYRUN]] = 0;
        }
        prev_l3 = l3;
        if (run_on) keystatus[(unsigned char)keys[KEYRUN]] = 1;   // (L is crouch now: patch_c8layout.py)
    }
#endif
    // R3 held a third of a second: the game's LOOK CENTER key (QOL.txt center view, patch_c8center.py 2026-12-17);
    // the click's aim down the barrel is put back as it was
#ifdef MISTER_HYBRID
    {
        extern int MH_ReadStickButtons(int *l3, int *r3);
        extern int misterads;
        static int prev_r3, centering, since;
        int l3 = 0, r3 = 0;
        MH_ReadStickButtons(&l3, &r3);
        if (r3 && !prev_r3) since = (int)totalclock;
        if (r3 && !centering && (int)totalclock - since >= 40) {
            centering = 1;
            misterads ^= 1;
            buildprintf("c8: view centered (R3 held)\n");
        }
        if (!r3 && centering) { centering = 0; keystatus[(unsigned char)keys[KEYCNTR]] = 0; }
        if (centering) keystatus[(unsigned char)keys[KEYCNTR]] = 1;
        prev_r3 = r3;
    }
#endif
    lastb = b;
    {
        static int tracenext;
        if (getenv("C8DEBUG") && (int)(totalclock - tracenext) >= 0) {
            tracenext = totalclock + 60;
            { int ps = PLR_getPlayerSprite(myconnectindex); buildprintf("c8 pad: joyb %x axes [%d %d %d %d] fwd %02x=%d tk %d pos %d,%d ang %d\n", b, joyaxis[0], joyaxis[1], joyaxis[2], joyaxis[3], (unsigned char)keys[KEYFWD], keystatus[(unsigned char)keys[KEYFWD]], tkeys[(unsigned char)keys[KEYFWD]], ps >= 0 ? sprite[ps].x : 0, ps >= 0 ? sprite[ps].y : 0, ps >= 0 ? sprite[ps].ang : 0); }
        }
    }
    for (k = 0; k < (int)(sizeof sticks / sizeof sticks[0]); k++) {
        int sign = sticks[k].sign;
        if (sticks[k].axis == 3 && c8_invertlook) sign = -sign; // Joystick Options: INVERT LOOK
        int v = joynumaxes > sticks[k].axis ? joyaxis[sticks[k].axis] * sign : 0;
#ifdef MISTER_HYBRID
        {   // the OSD's L. / R. Stick Sensitivity lines (patch_c8sticksens.py, 2026-12-17): axes 0, 1 the left stick
            extern int MH_IsOpen(void); extern unsigned long long MH_OSDStatus(void);
            static const int pct[8] = { 100, 125, 150, 200, 300, 25, 50, 75 };
            static int lastl = 100, lastr = 100;
            unsigned long long st = MH_IsOpen() ? MH_OSDStatus() : 0;
            int l = pct[(st >> 26) & 7], r = pct[(st >> 29) & 7];
            if (l != lastl || r != lastr) { buildprintf("c8: stick sensitivity left %d%%, right %d%% (OSD)\n", l, r); lastl = l; lastr = r; }
            {   // (a stick pushed nearly all the way always counts: at 25% the test would ask for more than its travel)
                int raw = v;
                v = v * (sticks[k].axis < 2 ? l : r) / 100;
                if (raw > 26000 && v <= c8_deadzone * 32767 / 100) v = c8_deadzone * 32767 / 100 + 1;
            }
        }
#endif
        {   // Joystick Options: DEAD ZONE (patch_c8deadzone.py): said in the log when it is not 25 or changes
            static int last = 25;
            if (c8_deadzone != last) { buildprintf("c8: stick dead zone %d%% (Joystick Options)\n", c8_deadzone); last = c8_deadzone; }
        }
        int down = v > c8_deadzone * 32767 / 100;
        if (down != stickdown[k]) {
            keystatus[(unsigned char)keys[sticks[k].key]] = down;
            stickdown[k] = down;
        }
    }
#ifdef MISTER_HYBRID
    {
        // L4 alone is the quick save (F6), R4 the quick load (F9): the back buttons of an 8BitDo pad in D-input mode,
        // as in the other ports (MH_ReadPaddles; WindyCityJess, 2026-12-09). Written only when they change, so the
        // keyboard's F6 / F9 still work.
        static int l4Was, r4Was;
        int l4 = 0, r4 = 0;
        MH_ReadPaddles(&l4, &r4);
        if (l4 != l4Was) keystatus[K_F6] = l4;
        if (r4 != r4Was) keystatus[K_F9] = r4;
        l4Was = l4; r4Was = r4;
    }
#endif
}

void c8_nextpage(void) {
    handleevents();
    { extern int playingGameFlag, inMenuFlag; extern void setjoystickdpad(int); setjoystickdpad(!playingGameFlag || inMenuFlag); }   // MiSTer: the left stick strafes, it is the d-pad only in the menus (patch_stickdpad.py)
    c8_padkeys();
    OSD_DispatchQueued();
    (nextpage)();
}

static void c8_tick(void) {
    sosemu_tick();
}

// MiSTer (2026-11-24): music. The prototype had none; standard MIDI files in music/ (Freedoom's
// Phase 2 tracks, build-tools/c8_audio.py) through the engine's music driver: title.mid in the
// menus, levelNN.mid in mission NN. The game's Music Volume slider is 0..16.
static int c8_music_up, c8_music_vol = 12;
static char *c8_music_data;
static char c8_music_now[32];
static void c8_music_apply(void) { MUSIC_SetVolume(c8_music_vol <= 0 ? 0 : (c8_music_vol << 4) - 1); }
int c8_music_getvolume(void) { return c8_music_vol; }
void c8_music_setvolume(int v) { c8_music_vol = v < 0 ? 0 : v > 16 ? 16 : v; if (c8_music_up > 0) c8_music_apply(); }
void c8_music_stop(void) { if (c8_music_up > 0) { MUSIC_StopSong(); c8_music_now[0] = 0; } }
void c8_music_play(const char *name) {
    char path[64];
    int fh, len;
    if (!c8_music_up) {
        if (MUSIC_Init(ASS_AutoDetect, "") != MUSIC_Ok) {
            buildprintf("c8 music: MUSIC_Init: %s\n", MUSIC_ErrorString(MUSIC_ErrorCode));
            c8_music_up = -1;
        } else {
            c8_music_up = 1;
            c8_music_apply();
        }
    }
    if (c8_music_up < 0 || strcmp(name, c8_music_now) == 0) return;
    c8_music_stop();
    if (c8_music_data) { free(c8_music_data); c8_music_data = NULL; }
    snprintf(path, sizeof path, "music/%s.mid", name);
    fh = kopen4load(path, 0);
    if (fh < 0) { buildprintf("c8 music: %s not found\n", path); return; }
    len = kfilelength(fh);
    c8_music_data = (char *)malloc(len);
    kread(fh, c8_music_data, len);
    kclose(fh);
    if (MUSIC_PlaySong(c8_music_data, len, 1) != MUSIC_Ok) {
        buildprintf("c8 music: %s: %s\n", path, MUSIC_ErrorString(MUSIC_ErrorCode));
        return;
    }
    strncpy(c8_music_now, name, sizeof c8_music_now - 1);
    buildprintf("c8 music: %s\n", path);
}
void c8_music_level(int mapNumber) {
    char nm[16];
    snprintf(nm, sizeof nm, "level%02d", mapNumber);
    c8_music_play(nm);
}

int c8_setgamemode(void) {
    if (setgamemode(0, xdimgame, ydimgame, bppgame) < 0) {
        crash("Could not set video mode %dx%d", xdimgame, ydimgame);
    }
    return 0;
}

// the DOS engine's loadboard took the angle as a long
int c8_loadboard(const char *name, int *x, int *y, int *z, short *ang, short *sect) {
    return loadboard((char *)name, 0, x, y, z, ang, sect);
}
int c8_getpacket(short *node, char *buf) {
    int other = 0, r = getpacket(&other, (unsigned char *)buf);
    *node = (short)other;
    return r;
}
void c8_getmousevalues(short *x, short *y, short *b) {
    int mx, my, mb;
    getmousevalues(&mx, &my, &mb);
    *x = (short)mx; *y = (short)my; *b = (short)mb;
}

// the editor's screens: nothing on the MiSTer (the game's editor mode is not built in)
short getnumber16(char *namestart, short num, int maxnumber) { (void)namestart; (void)maxnumber; return num; }
void printmessage16(char *name) { (void)name; }
void clearmidstatbar16(void) { }
int gettile(int tilenum) { return tilenum; }
void draw2dscreen(int posxe, int posye, short ange, int zoome, short gride) { (void)posxe; (void)posye; (void)ange; (void)zoome; (void)gride; }
void clear2dscreen(int col) { (void)col; }
void printext16(int x, int y, short col, short backcol, char *name, char fontsize) { (void)x; (void)y; (void)col; (void)backcol; (void)name; (void)fontsize; }
void editinput(void) { }
void drawline16(int x1, int y1, int x2, int y2, char col) { (void)x1; (void)y1; (void)x2; (void)y2; (void)col; }

void _splitpath(const char *path, char *drive, char *dir, char *fname, char *ext) {
    const char *slash = strrchr(path, '/'), *bs = strrchr(path, '\\'), *dot;
    const char *base = slash > bs ? slash + 1 : (bs ? bs + 1 : path);
    if (drive) drive[0] = 0;
    if (dir) { size_t n = base - path; memcpy(dir, path, n); dir[n] = 0; }
    dot = strrchr(base, '.');
    if (fname) { size_t n = dot ? (size_t)(dot - base) : strlen(base); memcpy(fname, base, n); fname[n] = 0; }
    if (ext) strcpy(ext, dot ? dot : "");
}

int app_main(int argc, char const * const argv[]) {
    _argc = argc;
    _argv = (char **)argv;
#ifdef MISTER_HYBRID
    {
        char cwd[BMAX_PATH + 1];
        if (getcwd(cwd, sizeof(cwd))) {
            addsearchpath(cwd);
        }
    }
    MiSTer_Init();
#else
    buildsetlogfile("corr8.log");
#endif
    wm_setapptitle("Corridor 8: Galactic Wars");
    buildprintf("\nCorridor 8: Galactic Wars (Capstone, 1996, unfinished) on JonoF's Build engine\n"
                "Version %s.\nBuilt %s %s.\n", game_version, game_date, game_time);
    if (preinitengine()) {
        wm_msgbox("Build Engine Initialisation Error", "There was a problem initialising the Build engine: %s", engineerrstr);
        exit(1);
    }
#ifdef MISTER_HYBRID
    xdimgame = MiSTer_ScreenWidth();
    ydimgame = MiSTer_ScreenHeight();
    bppgame = 8;
    MiSTer_Loading();
    MiSTer_PickGame();
#endif
    initinput();     // the engine's keyboard and pad (JonoF's ports do this in app_main)
    inittimer(120, c8_tick);
    // the game: it does not return (the game's crash("normal shutdown") exits)
    ExtInit();
    return 0;
}

#ifdef MISTER_HYBRID
// MiSTer (patch_c8exit.py, 2026-12-23): every handleevents() of the game comes through here (icorp.h). On the
// engine's quit event (the hybrid SDL driver sends it when the core is gone, SDL on a SIGTERM) the game takes its
// own way out, the crash("normal shutdown") that follows gameMain() when QUIT is chosen in the title menu: the
// control settings written, shutdown(), exit. Before, nothing read quitevent: the game ran on until the
// launcher's SIGKILL, and the run log never reached the SD card.
#undef handleevents
extern int handleevents(void);
void crash(char *fmt,...);
int mister_handleevents(void)
{
    static int leaving;
    int r = handleevents();

    if (quitevent && !leaving && gameModeFlag) {
        leaving = 1;
        buildprintf("mister: quit event (another core was loaded, or SIGTERM): saving the settings and leaving\n");
        crash("normal shutdown");
        exit(0);
    }
    return r;
}
#endif
