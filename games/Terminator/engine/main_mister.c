/* xnengine on the MiSTer: the hybrid library (hybrid/hps) directly, 320 x 200 at 8 bits with the game's palette.
 *
 *   xnengine [-fs] [-map N] [gamedata dir]     (default: the current folder's GAMEDATA, else the current folder)
 *
 * Pad, as the other Build games on the jfSW / EDuke32 cores (their J1 list "Fire, Open, Jump, Crouch, Next Weapon,
 * Use Item, Map, Menu" on R B A L Y X Select Start; 2026-12-07): R and R2 fire, B open / use, A jump, L crouch,
 * Y next gun, L2 the gun before, X throw, Select the next thrown item, Start the menu, L3 run on/off. Left stick
 * walk and strafe, right stick turn and look, d-pad walk and strafe. In a vehicle the left stick and the d-pad
 * steer. Menus: the MiSTer menu's OK and Back buttons, the d-pad or the left stick. */
#include "xn.h"
#include "tables.h"   /* T_POOLS: the Give All cheat */
#include "mister_hybrid.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include <pthread.h>

/* the audio thread: the mixer and the music's MIDI, paced by the core's sample clock */
static volatile int s_audio_run = 1;
static void midi_out(int ahead, int st, int d1, int d2) { MH_MidiEvent(ahead, st, d1, d2); }
static void midi_reset(int ahead) { MH_MidiReset(ahead); }
static void *audio_thread(void *arg) {
    static uint32_t buf[512];
    (void)arg;
    while (s_audio_run && MH_IsOpen()) {
        sound_fill(buf, 512);
        MH_AudioWrite(buf, 512, 1536);
    }
    return NULL;
}

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
#define HOLD_LAST 0.33   /* seconds Y is held for the last weapon; shorter is a tap: the next weapon */

/* the pad's rumble (2026-12-14): the strongest asked of a pulse that has not ended, told to the pad again every frame
 * while it lasts (MH_Rumble wants a call every second or two) and stopped after; the OSD's strength line scales it */
static double rumble_until; static int rumble_s, rumble_w;
void xn_rumble(int strong, int weak, float sec) {
    double t = now();
    if (t >= rumble_until) rumble_s = rumble_w = 0;
    if (strong > rumble_s) rumble_s = strong;
    if (weak > rumble_w) rumble_w = weak;
    if (t + sec > rumble_until) rumble_until = t + sec;
    MH_Rumble(rumble_s, rumble_w);
}
static void rumble_tick(void) {
    if (rumble_s || rumble_w) {
        if (now() >= rumble_until) { rumble_s = rumble_w = 0; MH_Rumble(0, 0); }
        else MH_Rumble(rumble_s, rumble_w);
    }
}

static float axis(int v) {
    float f = v / 127.f;
    if (f > 1) f = 1;
    if (f < -1) f = -1;
    {   /* the dead zone: the Options page's STICK DEAD ZONE, percent of the travel (20 as before; QOL.txt C6) */
        float z = g_dead_zone / 100.f;
        if (fabsf(f) < z) return 0;
        return f > 0 ? (f - z) / (1.f - z) : (f + z) / (1.f - z);
    }
}

int main(int argc, char **argv) {
    int game = GAME_SKYNET, map = -1, i, frames = 0;
    const char *dir = NULL;
    struct stat st;
    double last, stat_t, draw_ms = 0;
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-fs")) game = GAME_FSHOCK;
        else if (!strcmp(argv[i], "-map") && i + 1 < argc) map = atoi(argv[++i]);
        else dir = argv[i];
    }
    if (!dir) dir = stat("GAMEDATA", &st) == 0 ? "GAMEDATA" : ".";
    if (!MH_Open()) fprintf(stderr, "xn: no hybrid core: running headless\n");
    if (MH_IsOpen()) {
        /* the game's data check and its logo on the purple screen (MH_PickGame(), host version 17): logos/SKYNET.mhl
         * and logos/FSHOCK.mhl next to the program (games/Terminator/package/logos/; WindyCityJess, 2026-12-08) */
        static const char *const skynet_files[] = { "MDMDIMGS.BSA", "MDMDMAP2.BSA", "MDMDOBJS.BSA", NULL };
        static const char *const fshock_files[] = { "MDMDIMGS.BSA", "MDMDMAPS.BSA", "MDMDOBJS.BSA", NULL };
        mh_game g = { "SKYNET", "Terminator: SkyNET", skynet_files, NULL,
                      "Terminator: SkyNET was not found. Copy the game's GAMEDATA folder (MDMDIMGS.BSA, "
                      "MDMDMAP2.BSA, MDMDOBJS.BSA and the rest) to %s/GAMEDATA/." };
        int listed = 0;
        if (game == GAME_FSHOCK) {
            g.id = "FSHOCK"; g.name = "Terminator: Future Shock"; g.files = fshock_files;
            g.missing = "Terminator: Future Shock was not found. Copy the game's GAMEDATA folder (MDMDIMGS.BSA, "
                        "MDMDMAPS.BSA, MDMDOBJS.BSA and the rest) to %s/GAMEDATA/.";
        }
        if (MH_PickGame(&g, 1, dir, g.missing, &listed) < 0) { MH_Close(); return 0; }
    }
    MH_SetFormat(MH_FORMAT_INDEX8);
    if (!front_init(dir, game, map)) { MH_Close(); return 1; }
    if (MH_IsOpen()) {
        pthread_t th;
        MH_AudioEnable(1);
        if (MH_MidiAvailable()) { MH_MidiEnable(1); g_midi_out = midi_out; g_midi_reset = midi_reset; }
        pthread_create(&th, NULL, audio_thread, NULL);
    }
    last = stat_t = now();
    for (;;) {
        mh_input mi; input_t in; double t, t0; uint32_t j;
        if (!MH_CheckAlive()) { int code = MH_CoreReloaded() ? 43 : 0; MH_Close(); return code; }
        MH_ReadInput(&mi);
        j = mi.joystick[0];
        { static uint32_t lj; static int nlog; if (j != lj && nlog < 40 && getenv("XN_PADLOG")) { fprintf(stderr, "xn: pad %08x\n", j); nlog++; } lj = j; }
        memset(&in, 0, sizeof in);
        in.fwd = -axis(mi.analog_ly[0]);
        in.strafe = axis(mi.analog_lx[0]);
        in.turn = -axis(mi.analog_rx[0]);
        in.look = -axis(mi.analog_ry[0]);
        if (g_invert_look) in.look = -in.look;   /* the Options page's INVERT LOOK (QOL.txt C6) */
        {   /* said in the log when either changes (and at the start when not the defaults) */
            static int li, lz = 20;
            if (g_invert_look != li || g_dead_zone != lz) { li = g_invert_look; lz = g_dead_zone; fprintf(stderr, "xn: look %s, stick dead zone %d%% (Options)\n", li ? "inverted" : "not inverted", lz); }
            if (getenv("XN_LOOKLOG") && mi.analog_ry[0]) { static int n; if (n++ % 30 == 0) fprintf(stderr, "xn: right stick y %d -> look %.2f\n", mi.analog_ry[0], in.look); }
        }
        in.steer = axis(mi.analog_lx[0]);
        in.aim = -axis(mi.analog_rx[0]);
        /* the d-pad walks and strafes, as in the other Build games (EDuke32 config.cpp misterButtons, WindyCityJess
         * 2026-11-19); in a vehicle left / right steer */
        {   /* QOL.txt: the OSD's L. / R. Stick Sensitivity lines (the jfSW core's bits 28:26 and 31:29: 100, 125,
             * 150, 200, 300, 25, 50, 75 %), which the engine never read (xn_qol.py, 2026-12-15): the left stick's
             * walk and strafe reach their full rate sooner or later, the right stick's turn and look scale */
            static const float pct[8] = { 1.f, 1.25f, 1.5f, 2.f, 3.f, .25f, .5f, .75f };
            float l = pct[(mi.osd_status >> 26) & 7], r = pct[(mi.osd_status >> 29) & 7];
            in.fwd *= l; in.strafe *= l; in.steer *= l;
            if (in.fwd > 1) in.fwd = 1; if (in.fwd < -1) in.fwd = -1;
            if (in.strafe > 1) in.strafe = 1; if (in.strafe < -1) in.strafe = -1;
            if (in.steer > 1) in.steer = 1; if (in.steer < -1) in.steer = -1;
            in.turn *= r; in.look *= r; in.aim *= r;
            {   /* (xn_osdlog.py, 2026-12-17: said in the log when the lines change) */
                static float ll = 1.f, lr = 1.f;
                if (l != ll || r != lr) { fprintf(stderr, "xn: stick sensitivity left %d%%, right %d%% (OSD)\n", (int)(l * 100 + .5f), (int)(r * 100 + .5f)); ll = l; lr = r; }
            }
        }
        if (j & MH_JOY_UP) in.fwd = 1;
        if (j & MH_JOY_DOWN) in.fwd = -1;
        if (j & MH_JOY_LEFT) { in.strafe = -1; in.steer = -1; }
        if (j & MH_JOY_RIGHT) { in.strafe = 1; in.steer = 1; }
        {
            static uint32_t prev; static int prev_l2, prev_l3, prev_r3, prev_ok, prev_back, prev_sy, prev_sx, run_on;
            /* the jfSW core's buttons: R, B, A, L, Y, X, Select, Start (its CONF_STR's order; the OSD names them
             * Fire, Open, Jump, Crouch, Next Weapon, Use Item, Map, Menu) */
            enum { BR = 0, BB = 1, BA = 2, BL = 3, BY = 4, BX = 5, BSEL = 6, BSTART = 7 };
            uint32_t edge = j & ~prev;
            int l2 = 0, r2 = 0, l3 = 0, r3 = 0, ok = 0, back = 0, sy, sx;
            MH_ReadTriggerButtons(&l2, &r2);
            MH_ReadStickButtons(&l3, &r3);
            MH_MenuButtonsPressed(mi.osd_status, j, &ok, &back);
            if (ok && back) back = 0;   /* one button reported as both (seen on the hybrid core with a pad that has no menu
                                           mapping of its own, 2026-12-17): it is OK, or A would close the menu it is used in */
            if (l3 && !prev_l3) run_on = !run_on;
            if (r3 && !prev_r3) g_cam.pitch = 0;   /* R3 centers the view, the house layout (2026-12-14) */
            prev_r3 = r3;
            {   /* QOL.txt quick save / load (xn_quicksave.py, 2026-12-16): L4 saves, R4 loads (an 8BitDo pad's back
                 * buttons, read from Linux by the library); a pad without them has the menu's SAVE and LOAD */
                static int prev_l4, prev_r4;
                int l4 = 0, r4 = 0;
                MH_ReadPaddles(&l4, &r4);
                in.quick_save = l4 && !prev_l4;
                in.quick_load = r4 && !prev_r4;
                prev_l4 = l4; prev_r4 = r4;
            }
            /* QOL.txt C1 (xn_controls.py, 2026-12-17): the Options page's CONTROLS gives each of the eight action
             * buttons (R, B, A, L, Y, X, L2, R2) one of the game's actions; act[a] is "a button with action a is
             * down" (1 fire, 2 open / use, 3 jump, 4 crouch, 5 weapon, 6 throw, 7 previous weapon) */
            int act[8] = { 0 }; static int act_was[8];
            {
                int p, down[8];
                down[0] = (j & MH_JOY_BUTTON(BR)) != 0; down[1] = (j & MH_JOY_BUTTON(BB)) != 0; down[2] = (j & MH_JOY_BUTTON(BA)) != 0;
                down[3] = (j & MH_JOY_BUTTON(BL)) != 0; down[4] = (j & MH_JOY_BUTTON(BY)) != 0; down[5] = (j & MH_JOY_BUTTON(BX)) != 0;
                down[6] = l2 != 0; down[7] = r2 != 0;
                for (p = 0; p < 8; p++) if (down[p] && g_bind[p] >= 1 && g_bind[p] <= 7) act[g_bind[p]] = 1;
                {   /* said in the log when the layout is not the house one, and when it changes */
                    static int said[8] = { 1, 2, 3, 4, 5, 6, 7, 1 };
                    if (memcmp(said, g_bind, sizeof said)) { memcpy(said, g_bind, sizeof said); fprintf(stderr, "xn: pad actions R %d B %d A %d L %d Y %d X %d L2 %d R2 %d (Options, CONTROLS)\n", g_bind[0], g_bind[1], g_bind[2], g_bind[3], g_bind[4], g_bind[5], g_bind[6], g_bind[7]); }
                }
            }
            in.fire = act[1];
            in.use = act[2] && !act_was[2];
            in.jump = act[3];
            in.crouch = act[4];
            {   /* Y: a tap is the next weapon (when it is let go), held for a third of a second it is the last
                 * weapon, the gun held before this one (QOL.txt quick-swap, xn_lastweapon.py, 2026-12-17). A chord
                 * with L2 was tried first: the first of the two buttons had already changed the gun */
                static double y_since = -1; static int y_done;
                if (act[5]) {
                    if (y_since < 0) { y_since = now(); y_done = 0; }
                    else if (!y_done && now() - y_since >= HOLD_LAST) { in.last_weapon = 1; y_done = 1; }
                } else {
                    if (y_since >= 0 && !y_done) in.next_weapon = 1;
                    y_since = -1;
                }
            }
            in.prev_weapon = act[7] && !act_was[7];
            in.throw_ = act[6];
            memcpy(act_was, act, sizeof act_was);
            {   /* Select: a tap is "next thrown weapon" (on release), held a third of a second the automap
                   (xn_automap.py, 2026-12-17) */
                static double sel_since = -1; static int sel_done;
                if (j & MH_JOY_BUTTON(BSEL)) {
                    if (sel_since < 0) { sel_since = now(); sel_done = 0; }
                    else if (!sel_done && now() - sel_since >= 0.33) { in.map = 1; sel_done = 1; if (getenv("XN_PADLOG")) fprintf(stderr, "xn: automap key\n"); }
                } else {
                    if (sel_since >= 0 && !sel_done) in.next_thrown = 1;
                    sel_since = -1;
                }
            }
            in.menu = (edge & MH_JOY_BUTTON(BSTART)) != 0;
            in.run = run_on;
            /* menus: the d-pad or the left stick pushed past half way, and the MiSTer menu's OK / Back */
            sy = mi.analog_ly[0] < -64 ? -1 : mi.analog_ly[0] > 64 ? 1 : 0;
            in.up = (edge & MH_JOY_UP) != 0 || (sy < 0 && prev_sy >= 0);
            in.down = (edge & MH_JOY_DOWN) != 0 || (sy > 0 && prev_sy <= 0);
            sx = mi.analog_lx[0] < -64 ? -1 : mi.analog_lx[0] > 64 ? 1 : 0;
            in.left = (edge & MH_JOY_LEFT) != 0 || (sx < 0 && prev_sx >= 0);
            in.right = (edge & MH_JOY_RIGHT) != 0 || (sx > 0 && prev_sx <= 0);
            in.ok = ok && !prev_ok; in.back = back && !prev_back; if ((in.ok || in.back || in.menu || in.up || in.down) && getenv("XN_PADLOG")) fprintf(stderr, "xn: menu keys ok %d back %d start %d up %d down %d, pad %08x\n", in.ok, in.back, in.menu, in.up, in.down, (unsigned)j);
            prev = j; prev_l2 = l2; prev_l3 = l3; prev_ok = ok; prev_back = back; prev_sy = sy; prev_sx = sx;
        }
        {   /* the OSD's Cheats page, the jfSW core's bits (2026-12-15; the engine had the god and god_ammo flags,
             * nothing set them): God Mode 33, Infinite Ammo 36, Give All (trigger 56: every weapon, full pools,
             * full health), Next Level (trigger 57: the mission counted as won) */
            int trig = MH_OSDTriggers(), i;
            g_pl.god = (int)((mi.osd_status >> 33) & 1);
            g_pl.god_ammo = (int)((mi.osd_status >> 36) & 1);
            {
                static int lg, la;
                if (g_pl.god != lg) { fprintf(stderr, "xn: god mode %s (OSD)\n", g_pl.god ? "on" : "off"); lg = g_pl.god; }
                if (g_pl.god_ammo != la) { fprintf(stderr, "xn: infinite ammo %s (OSD)\n", g_pl.god_ammo ? "on" : "off"); la = g_pl.god_ammo; }
            }
            if ((trig & 1) && !g_pl.dead) {
                for (i = 0; i < 26; i++) g_pl.owned[i] = 1;
                for (i = 0; i < 13; i++) g_pl.pool[i] = T_POOLS[i].max;
                g_pl.health = 1000.f;
            }
            if ((trig & 2) && !g_pl.dead && !g_mission.failed) g_mission.won = 1;
            {   /* QOL.txt "Mid-game difficulty switching": a Difficulty field, bits 60:58 (As chosen, 1..5; the
                 * Pinedra collection's Cheats page has the line): a number picked while playing becomes the game's
                 * difficulty at once (1 LOW, 2 MED, 3 and up HIGH: the enemies' fire rate, their damage and how
                 * much a hit does to them); As chosen leaves the menu's choice. 2026-12-15 */
                static int last = -1;
                int want = (int)((mi.osd_status >> 58) & 7);
                if (last < 0) last = want;
                if (want != last) {
                    last = want;
                    if (want >= 1 && want <= 5) { g_difficulty = want > 3 ? 2 : want - 1; fprintf(stderr, "xn: difficulty %d (OSD)\n", g_difficulty); }
                }
            }
        }
        t = now();
        {   /* QOL.txt "Fast-forward / turbo" and "slower game speed": a Game Speed field, bits 55:53 (100, 150,
             * 200, 50, 75 %; the Pinedra collection's Cheats page has the line, the jfSW core none yet: 100 %
             * there). The time a tick covers is scaled (xn_qol.py, 2026-12-15) */
            static const float speed[8] = { 1.f, 1.5f, 2.f, .5f, .75f, 1.f, 1.f, 1.f };
            { static int lw = -1; if ((in.next_weapon || in.last_weapon || in.prev_weapon || g_pl.primary != lw) && getenv("XN_PADLOG")) fprintf(stderr, "xn: weapon keys next %d last %d prev %d, weapon in hand %d, pad %08x\n", in.next_weapon, in.last_weapon, in.prev_weapon, g_pl.primary, (unsigned)j); lw = g_pl.primary; }
        { static int ls; int sp = (int)((mi.osd_status >> 53) & 7); if (sp != ls) { fprintf(stderr, "xn: game speed %d%% (OSD)\n", (int)(speed[sp] * 100 + .5f)); ls = sp; } }   /* (xn_osdlog.py) */
        front_tick(&in, (float)(t - last) * speed[(mi.osd_status >> 53) & 7]);
        }
        rumble_tick();
        if (front_quit()) { MH_Close(); return 0; }
        last = t;
        t0 = now();
        front_draw();
        if (g_pal_dirty) { MH_SetPalette(g_pal); g_pal_dirty = 0; }
        draw_ms += (now() - t0) * 1000.0;
        /* one frame a field (59.6 Hz): the core shows one anyway, and a frame drawn in the same field as the one
         * before is never seen (2026-12-06: 115 frames a second were drawn, half of them lost) */
        {
            uint32_t field = MH_FieldCounter();
            MH_Present(g_fb, SCR_W);
            if (MH_IsOpen()) MH_WaitFrame(field);
        }
        frames++;
        if (t - stat_t >= 5.0) {
            fprintf(stderr, "xn: %.1f fps, draw %.1f ms, %d triangles, %d pixels; %s\n", frames / (t - stat_t), draw_ms / frames,
                    r_stat_tris, r_stat_px, game_status());
            frames = 0; draw_ms = 0; stat_t = t;
        }
    }
}
