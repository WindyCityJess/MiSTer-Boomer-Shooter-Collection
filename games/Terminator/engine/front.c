/* xnengine front end: the title, DOS's menu bar (MAIN1.IMG: NEW GAME, LOAD, SAVE, OPTIONS, QUIT) over the running
 * view, the mission briefings (BRIEFnnn.IMG, the [EN] objectives of the briefing text), the campaign (the mission
 * tables of SKYNET.EXE v1.01, docs/missions.md), WELL DONE, MISSION FAILED and RESTART MISSION?
 * (docs/game-logic/objectives.md, damage-hud.md). The save is one slot: the mission and the soldier as it began. */
#include "xn.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

int level_load(int mapnum, int set);
void game_set_fly(int on);

typedef struct { int start, mode; } mission_row_t;
static const mission_row_t SKYNET_MISSIONS[] = { { 210, 0 }, { 220, 4 }, { 230, 0 }, { 240, 0 }, { 252, 0 }, { 260, 4 }, { 270, 8 }, { 280, 0 } };
static const mission_row_t FSHOCK_MISSIONS[] = { { 10, 0 }, { 20, 4 }, { 30, 0 }, { 50, 0 }, { 60, 8 }, { 70, 0 }, { 90, 0 }, { 100, 4 }, { 110, 8 },
                                                 { 120, 8 }, { 130, 0 }, { 140, 0 }, { 150, 0 }, { 160, 8 }, { 170, 4 }, { 180, 0 }, { 190, 0 } };

enum { F_TITLE, F_MENU, F_OPTIONS, F_QUIT, F_BRIEF, F_PLAY, F_WON, F_FAILED, F_RESTART, F_END, F_SLOTS, F_CONTROLS };
static int s_f = F_TITLE, s_sel, s_ingame, s_mission, s_quit;
static float s_t;
static player_t s_snapshot;
static uint32_t s_game_pal[256];
int g_pal_dirty = 1;
static char s_note[64];
static float s_note_t;

static const mission_row_t *missions(int *n) {
    if (g_game == GAME_SKYNET) { *n = (int)(sizeof SKYNET_MISSIONS / sizeof SKYNET_MISSIONS[0]); return SKYNET_MISSIONS; }
    *n = (int)(sizeof FSHOCK_MISSIONS / sizeof FSHOCK_MISSIONS[0]); return FSHOCK_MISSIONS;
}

/* a palette by name: the image archive, else a loose file */
static int col_load(const char *name, uint32_t pal[256]) {
    uint32_t n; uint8_t *d = archive_read("MDMDIMGS.BSA", name, &n); const uint8_t *p; int i, mx = 0;
    if (!d) d = file_read(name, &n);
    if (!d || n < 768) { free(d); return 0; }
    p = d + (n - 768);
    for (i = 0; i < 768; i++) if (p[i] > mx) mx = p[i];
    for (i = 0; i < 256; i++) {
        unsigned r = p[i * 3], g = p[i * 3 + 1], b = p[i * 3 + 2];
        if (mx <= 63) { r = (r << 2) | (r >> 4); g = (g << 2) | (g >> 4); b = (b << 2) | (b >> 4); }
        pal[i] = (r << 16) | (g << 8) | b;
    }
    free(d);
    return 1;
}

static void use_palette(const uint32_t *p) { if (memcmp(g_pal, p, sizeof g_pal)) { memcpy(g_pal, p, sizeof g_pal); g_pal_dirty = 1; } }
static int use_named(const char *name) { uint32_t p[256]; if (!col_load(name, p)) return 0; use_palette(p); return 1; }

/* the brightest colour of the palette in use: text on a picture whose palette has no fixed text colour */
static int pal_brightest(void) {
    int i, best = 0, bl = -1;
    for (i = 0; i < 256; i++) {
        int l = (int)((g_pal[i] >> 16) & 255) * 3 + (int)((g_pal[i] >> 8) & 255) * 6 + (int)(g_pal[i] & 255);
        if (l > bl) { bl = l; best = i; }
    }
    return best;
}

static void note(const char *t) { snprintf(s_note, sizeof s_note, "%s", t); s_note_t = 2.f; }

/* ------------------------------------------------------------------ the save slot */
/* QOL.txt "Multiple save slots with metadata" (xn_slots.py, 2026-12-17): four slots. Slot 1 is the file the
 * game always used, the others xnskynet2.sav .. xnskynet4.sav; LOAD and SAVE open a page that lists them. */
#define SLOTS 4
static int s_slot, s_slot_save;   /* the slot in use (0..3); the slots page was opened by SAVE (1) or LOAD (0) */
static void save_path(char *out, size_t n) {
    char num[12] = "";
    if (s_slot == SLOTS) snprintf(num, sizeof num, "auto");   /* the autosave's own file (xn_autosave.py) */
    else if (s_slot > 0) snprintf(num, sizeof num, "%d", s_slot + 1);
    snprintf(out, n, "%s/../xn%s%s.sav", g_datadir, g_game == GAME_SKYNET ? "skynet" : "fshock", num);
}
/* what a slot holds, for the page: "MISSION 3  MEDIUM  12/17 05:20", or "EMPTY" */
static void slot_line(int slot, char *out, size_t n) {
    static const char *D[3] = { "LOW", "MEDIUM", "HIGH" };
    char p[600], tag[4]; FILE *f; int keep = s_slot, mission = 0, difficulty = 0, ok;
    struct stat st;
    s_slot = slot; save_path(p, sizeof p); s_slot = keep;
    f = fopen(p, "rb");
    ok = f && fread(tag, 1, 4, f) == 4 && !memcmp(tag, "XNSV", 4) && fread(&mission, sizeof mission, 1, f) == 1 &&
         fread(&difficulty, sizeof difficulty, 1, f) == 1;
    if (f) fclose(f);
    if (slot == SLOTS) {
        if (!ok) { snprintf(out, n, "AUTO     EMPTY"); return; }
        snprintf(out, n, "AUTO     MISSION %d   %s", mission + 1, D[difficulty < 0 || difficulty > 2 ? 1 : difficulty]);
    } else {
    if (!ok) { snprintf(out, n, "SLOT %d   EMPTY", slot + 1); return; }
    snprintf(out, n, "SLOT %d   MISSION %d   %s", slot + 1, mission + 1, D[difficulty < 0 || difficulty > 2 ? 1 : difficulty]);
    }
    if (!stat(p, &st)) {
        struct tm *t = localtime(&st.st_mtime);
        size_t l = strlen(out);
        if (t && t->tm_year + 1900 >= 2024)   /* (a console without a clock writes 1970: no date then) */
            snprintf(out + l, n - l, "   %02d/%02d %02d:%02d", t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min);
    }
}

static void save_game(void) {
    char p[600]; FILE *f;
    save_path(p, sizeof p);
    f = fopen(p, "wb");
    if (!f) { note("CANNOT SAVE"); return; }
    fwrite("XNSV", 1, 4, f); fwrite(&s_mission, sizeof s_mission, 1, f); fwrite(&g_difficulty, sizeof g_difficulty, 1, f);
    fwrite(&s_snapshot, sizeof s_snapshot, 1, f);
    fclose(f);
    note("GAME SAVED");
}

/* QOL.txt "Autosaves / checkpoints" (xn_autosave.py, 2026-12-17): the game saved by itself when a mission is won
 * (the next mission with what the player carries over), to its own file; LOAD's page lists it as AUTO */
static void autosave(void) {
    char p[600]; FILE *f; int keep = s_slot;
    s_slot = SLOTS; save_path(p, sizeof p); s_slot = keep;
    f = fopen(p, "wb");
    if (!f) return;
    fwrite("XNSV", 1, 4, f); fwrite(&s_mission, sizeof s_mission, 1, f); fwrite(&g_difficulty, sizeof g_difficulty, 1, f);
    fwrite(&s_snapshot, sizeof s_snapshot, 1, f);
    fclose(f);
}

static int load_game(void) {
    char p[600], tag[4]; FILE *f; int ok;
    save_path(p, sizeof p);
    f = fopen(p, "rb");
    if (!f) { note("NO SAVED GAME"); return 0; }
    ok = fread(tag, 1, 4, f) == 4 && !memcmp(tag, "XNSV", 4) && fread(&s_mission, sizeof s_mission, 1, f) == 1 &&
         fread(&g_difficulty, sizeof g_difficulty, 1, f) == 1 && fread(&s_snapshot, sizeof s_snapshot, 1, f) == 1;
    fclose(f);
    if (!ok) { note("NO SAVED GAME"); return 0; }
    return 1;
}

/* ------------------------------------------------------------------ the settings kept between runs
 * QOL.txt "Persistent per-game settings" (xn_settings.py, 2026-12-16): the difficulty, which was only in the saved
 * game. One line, xnskynet.cfg / xnfshock.cfg next to the saved game; written when it changes. */
static int s_kept_difficulty = -1, s_kept_fov = -1;   /* (xn_fov.py: the field of view too) */
static int s_opt_row;   /* the Options page's row: 0 difficulty, 1 field of view, 2 the mission a new game starts at */
/* QOL.txt "Level select" (xn_more.py, 2026-12-16): the furthest mission reached (0 = the first), kept in the
 * settings file, and the mission NEW GAME starts at, picked on the Options page from those reached */
static int s_reached, s_kept_reached = -1, s_start_at;
static int s_kept_wide = -1;   /* (xn_wide.py: the widescreen row, row 3) */
static int s_kept_aim = -1;    /* (xn_aim.py: the aim assist row, row 4) */
static int s_kept_cross = -1;
/* QOL.txt C6 (xn_invert_deadzone.py): the right stick's look inverted, and the sticks' dead zone in percent of the
   travel (main_mister.c reads both); rows 10 and 11 of the Options page */
int g_invert_look, g_dead_zone = 20;
static int s_kept_invert = -1, s_kept_dead = -1;
static const int s_opt_order[13] = { 0, 1, 2, 3, 4, 10, 11, 12, 5, 6, 7, 8, 9 };   /* the rows' order on the page (12: CONTROLS) */
/* QOL.txt C1 (xn_controls.py): the action of each of the pad's eight action buttons (main_mister.c reads g_bind) */
const char *const g_bind_button[8] = { "R", "B", "A", "L", "Y", "X", "L2", "R2" };
const char *const g_bind_action[8] = { "NOTHING", "FIRE", "OPEN / USE", "JUMP", "CROUCH", "WEAPON (TAP NEXT, HOLD LAST)", "THROW", "PREVIOUS WEAPON" };
static const int s_bind_house[8] = { 1, 2, 3, 4, 5, 6, 7, 1 };
int g_bind[8] = { 1, 2, 3, 4, 5, 6, 7, 1 };
static int s_kept_bind[8] = { -1 };
static int s_ctl_row;
static int s_opt_pos, s_opt_top;                                                /* the cursor's place in it, the first row shown */   /* (xn_crosskeep.py: the crosshair row) */
static int s_kept_sfx = -1, s_kept_music = -1;   /* (xn_volume.py: the volume rows 6 and 7, in percent) */
static int vol_pct(float v) { return (int)(v * 100.f + .5f); }
static void settings_path(char *out, size_t n) { snprintf(out, n, "%s/../xn%s.cfg", g_datadir, g_game == GAME_SKYNET ? "skynet" : "fshock"); }
static void settings_load(void) {
    char p[600]; FILE *f; int v;
    settings_path(p, sizeof p);
    f = fopen(p, "r");
    if (!f) return;
    if (fscanf(f, "difficulty %d", &v) == 1 && v >= 0 && v <= 2) g_difficulty = v;
    if (fscanf(f, " fov %d", &v) == 1) r_set_fov(v);
    if (fscanf(f, " reached %d", &v) == 1 && v >= 0 && v < 64) s_reached = v;
    if (fscanf(f, " wide %d", &v) == 1) r_set_wide(v);
    if (fscanf(f, " aim %d", &v) == 1) g_aim_assist = v != 0;
    if (fscanf(f, " sfx %d", &v) == 1 && v >= 0 && v <= 100) g_sfx_volume = v / 100.f;
    if (fscanf(f, " music %d", &v) == 1 && v >= 0 && v <= 100) sound_set_music_volume(v / 100.f);
    if (fscanf(f, " crosshair %d", &v) == 1) g_crosshair = v != 0;
    if (fscanf(f, " invert %d", &v) == 1) g_invert_look = v != 0;
    if (fscanf(f, " deadzone %d", &v) == 1 && v >= 5 && v <= 40) g_dead_zone = v;
    {
        int b[8], k;
        if (fscanf(f, " binds %d %d %d %d %d %d %d %d", &b[0], &b[1], &b[2], &b[3], &b[4], &b[5], &b[6], &b[7]) == 8)
            for (k = 0; k < 8; k++) if (b[k] >= 0 && b[k] <= 7) g_bind[k] = b[k];
    }
    fclose(f);
    s_kept_difficulty = g_difficulty; s_kept_fov = g_fov; s_kept_reached = s_reached; s_kept_wide = g_wide; s_kept_aim = g_aim_assist;
    s_kept_sfx = vol_pct(g_sfx_volume); s_kept_music = vol_pct(g_music_volume); s_kept_cross = g_crosshair;
    s_kept_invert = g_invert_look; s_kept_dead = g_dead_zone;
    memcpy(s_kept_bind, g_bind, sizeof s_kept_bind);
}
static void settings_keep(void) {
    char p[600]; FILE *f;
    if (s_ingame && s_mission > s_reached) s_reached = s_mission;
    if (g_difficulty == s_kept_difficulty && g_fov == s_kept_fov && s_reached == s_kept_reached && g_wide == s_kept_wide && g_aim_assist == s_kept_aim
        && vol_pct(g_sfx_volume) == s_kept_sfx && vol_pct(g_music_volume) == s_kept_music && g_crosshair == s_kept_cross
        && g_invert_look == s_kept_invert && g_dead_zone == s_kept_dead && !memcmp(s_kept_bind, g_bind, sizeof s_kept_bind)) return;
    settings_path(p, sizeof p);
    f = fopen(p, "w");
    if (!f) return;
    fprintf(f, "difficulty %d\nfov %d\nreached %d\nwide %d\naim %d\nsfx %d\nmusic %d\ncrosshair %d\ninvert %d\ndeadzone %d\n", g_difficulty, g_fov, s_reached, g_wide, g_aim_assist,
            vol_pct(g_sfx_volume), vol_pct(g_music_volume), g_crosshair, g_invert_look, g_dead_zone);
    fprintf(f, "binds %d %d %d %d %d %d %d %d\n", g_bind[0], g_bind[1], g_bind[2], g_bind[3], g_bind[4], g_bind[5], g_bind[6], g_bind[7]);
    fclose(f);
    memcpy(s_kept_bind, g_bind, sizeof s_kept_bind);
    s_kept_invert = g_invert_look; s_kept_dead = g_dead_zone;
    s_kept_difficulty = g_difficulty; s_kept_fov = g_fov; s_kept_reached = s_reached; s_kept_wide = g_wide; s_kept_aim = g_aim_assist;
    s_kept_sfx = vol_pct(g_sfx_volume); s_kept_music = vol_pct(g_music_volume); s_kept_cross = g_crosshair;
}

/* ------------------------------------------------------------------ the quick save (xn_quicksave.py, 2026-12-16)
 * QOL.txt "Quick save / quick load buttons": L4 saves, R4 loads. One file,
 * xnskynet.qsv / xnfshock.qsv next to the saved game: the soldier, the place and the mission's progress with every
 * visited map's kept state (rules_quick_write). On foot only; robots that were alive start at their posts. */
void player_place(float x, float eye_y, float z, float yaw);
static void start_mission(void);
/* QOL.txt "Save states and rewind" (xn_rewind.py, 2026-12-16): s_rw_slot >= 0 makes the quick save and load work
 * on a rewind snapshot instead (a ring of three in /tmp, the RAM disk on the MiSTer; XN_REWIND_DIR for elsewhere),
 * without their notices */
static int s_rw_slot = -1, s_rw_next, s_rw_have;   /* the slot in use, the one written next, how many hold a snapshot */
static float s_rw_t;                                /* seconds since the last snapshot */
int g_rewinds;                                      /* rewinds done (tests) */
static void quick_path(char *out, size_t n) {
    if (s_rw_slot >= 0) { const char *dir = getenv("XN_REWIND_DIR"); snprintf(out, n, "%s/xn%s.rw%d", dir ? dir : "/tmp", g_game == GAME_SKYNET ? "skynet" : "fshock", s_rw_slot); }
    else snprintf(out, n, "%s/../xn%s.qsv", g_datadir, g_game == GAME_SKYNET ? "skynet" : "fshock");
}

static void quick_save(void) {
    char p[600]; FILE *f; float at[5];
    if (s_f != F_PLAY || g_pl.dead || g_pl.health <= 0) return;
    if (g_pl.mode != 0) { if (s_rw_slot < 0) note("QUICK SAVE: ON FOOT ONLY"); return; }
    quick_path(p, sizeof p);
    f = fopen(p, "wb");
    if (!f) { note("CANNOT SAVE"); return; }
    at[0] = g_cam.x; at[1] = g_cam.y; at[2] = g_cam.z; at[3] = g_cam.yaw; at[4] = g_cam.pitch;
    fwrite("XNQ1", 1, 4, f); fwrite(&s_mission, sizeof s_mission, 1, f); fwrite(&g_difficulty, sizeof g_difficulty, 1, f);
    fwrite(&s_snapshot, sizeof s_snapshot, 1, f); fwrite(&g_pl, sizeof g_pl, 1, f);
    fwrite(&g_mapnum, sizeof g_mapnum, 1, f); fwrite(at, sizeof at, 1, f);
    if (!rules_quick_write(f)) { fclose(f); remove(p); note("CANNOT SAVE"); return; }
    fclose(f);
    if (s_rw_slot < 0) note("QUICK SAVED");
    else { s_rw_next = (s_rw_slot + 1) % 3; if (s_rw_have < 3) s_rw_have++; }
}

static void quick_load(void) {
    char p[600], tag[4]; FILE *f; float at[5]; int mission, difficulty, map, n, ok; player_t snap, pl;
    const mission_row_t *m = missions(&n);
    if (s_f != F_PLAY && s_f != F_FAILED && s_f != F_RESTART && s_f != F_MENU && s_f != F_OPTIONS) return;   /* (F_OPTIONS: the rewind row) */
    quick_path(p, sizeof p);
    f = fopen(p, "rb");
    if (!f) { note("NO QUICK SAVE"); return; }
    ok = fread(tag, 1, 4, f) == 4 && !memcmp(tag, "XNQ1", 4) && fread(&mission, sizeof mission, 1, f) == 1 &&
         fread(&difficulty, sizeof difficulty, 1, f) == 1 && fread(&snap, sizeof snap, 1, f) == 1 &&
         fread(&pl, sizeof pl, 1, f) == 1 && fread(&map, sizeof map, 1, f) == 1 && fread(at, sizeof at, 1, f) == 1 &&
         mission >= 0 && mission < n && difficulty >= 0 && difficulty <= 2 && map > 0;
    if (!ok) { fclose(f); note("NO QUICK SAVE"); return; }
    /* the mission from its start (its text, the map chain), then the saved progress over it */
    s_mission = mission; g_difficulty = difficulty; s_snapshot = snap;
    g_pl = pl; g_pl.dead = 0; g_pl.mode = 0;
    g_pl.vmode = m[s_mission].mode;
    mission_begin(m[s_mission].start);
    rules_new_mission();
    ok = rules_quick_read(f);
    fclose(f);
    if (!ok) { note("QUICK SAVE DAMAGED"); start_mission(); return; }
    game_set_fly(0);
    {
        int vmode = g_pl.vmode;
        g_pl.vmode = 0;                 /* on foot: the save was made on foot, wherever the mission's vehicle stands */
        if (!level_load(map, 0)) { g_pl.vmode = vmode; start_mission(); return; }
        g_pl.vmode = vmode;
    }
    {
        float god = (float)g_pl.god;    /* the cheats stay the OSD's */
        int god_ammo = g_pl.god_ammo;
        g_pl = pl; g_pl.dead = 0; g_pl.mode = 0; g_pl.vmode = m[s_mission].mode; g_pl.god = (int)god; g_pl.god_ammo = god_ammo;
    }
    player_place(at[0], at[1], at[2], at[3]);
    g_cam.pitch = at[4];
    use_palette(s_game_pal);
    s_f = F_PLAY; s_ingame = 1; s_t = 0;
    note(s_rw_slot < 0 ? "QUICK LOADED" : "REWOUND");
    if (s_rw_slot >= 0) g_rewinds++;
}

/* a quiet snapshot every 10 seconds of play (alive, on foot) */
static void rewind_tick(float dt) {
    if (s_f != F_PLAY || g_pl.dead || g_pl.health <= 0 || g_pl.mode != 0) return;
    s_rw_t += dt;
    if (s_rw_t < 10.f) return;
    s_rw_t = 0;
    s_rw_slot = s_rw_next; quick_save(); s_rw_slot = -1;
}
/* back to the oldest snapshot: 20 to 30 seconds once three are kept */
static void rewind_now(void) {
    if (!s_rw_have) { note("NOTHING TO REWIND TO YET"); return; }
    s_rw_slot = s_rw_have < 3 ? 0 : s_rw_next;   /* the ring's oldest */
    quick_load();
    s_rw_slot = -1; s_rw_t = 0;
}

/* ------------------------------------------------------------------ the campaign */
static void brief(void) {
    int n; const mission_row_t *m = missions(&n);
    if (s_mission >= n) { s_f = F_END; s_t = 0; return; }
    mission_begin(m[s_mission].start);
    music_play("TITLE.HMI");
    s_f = F_BRIEF; s_t = 0;
}

static int s_msg_back;      /* which kept radio message the menu page shows: 0 the newest (QOL.txt N6) */
static float s_stat_time;   /* seconds played in this mission (the WELL DONE screen, xn_stats.py, 2026-12-17) */
static void start_mission(void) {
    int n; const mission_row_t *m = missions(&n);
    s_stat_time = 0; g_stat_kills = 0;
    s_snapshot.dead = 0;
    g_pl = s_snapshot;
    g_pl.vmode = m[s_mission].mode;
    mission_begin(m[s_mission].start);
    rules_new_mission();
    game_set_fly(0);
    level_load(m[s_mission].start, 0);
    use_palette(s_game_pal);
    s_f = F_PLAY; s_ingame = 1; s_t = 0;
}

static void new_game(void) {
    weapons_new_game();
    s_snapshot = g_pl;
    s_mission = getenv("XN_MISSION") ? atoi(getenv("XN_MISSION")) - 1 : s_start_at;   /* the Options page's START AT MISSION (testing: XN_MISSION) */
    if (s_mission < 0) s_mission = 0;
    brief();
}

/* ------------------------------------------------------------------ setup */
int front_init(const char *datadir, int game, int map) {
    if (!game_init(datadir, game, map > 0 ? map : (game == GAME_SKYNET ? 210 : 10))) return 0;
    settings_load();   /* the difficulty kept from the last run (xn_settings.py) */
    memcpy(s_game_pal, g_pal, sizeof s_game_pal);
    s_f = map > 0 ? F_PLAY : F_TITLE;
    if (map > 0) { s_ingame = 1; s_snapshot = g_pl; }
    else { game_set_fly(1); g_pl.god = 1; g_pl.gun_visible = 0; music_play("TITLE.HMI"); }
    return 1;
}

void front_rewind(void) { rewind_now(); }   /* (the Options row; tests) */
int front_quit(void) { return s_quit; }
int front_playing(void) { return s_f == F_PLAY; }

/* ------------------------------------------------------------------ the tick */
static const int MENU_X[6] = { 0, 92, 145, 197, 274, 320 };

void front_tick(const input_t *in, float dt) {
    rewind_tick(dt);
    {   /* tests on the hardware: XN_PLACE=<entity> puts the player at that entity of the first map once play begins */
        static int placed;
        const char *e = placed ? NULL : getenv("XN_PLACE");
        if (e && s_f == F_PLAY && g_map) {
            int k = atoi(e);
            placed = 1;
            if (k >= 0 && k < g_map->nent) player_place((float)g_map->ent[k].x, (float)-g_map->ent[k].y + 40.f, (float)-g_map->ent[k].z, 0);
        }
    }
    {   /* tests on the hardware: XN_FACEROBOT=<n> puts the player 1000 units from the first map's n-th live robot,
           looking 5 degrees beside it (as tests/aim_assist.c does), in play and again every two seconds (the robot
           and the player move on): the aim assist's effect with the fire button held */
        static int faced; static float again;
        const char *e = getenv("XN_FACEROBOT");
        again -= dt;
        if (e && s_f == F_PLAY && g_map && again <= 0) {
            int want = atoi(e), i, n = actors_n(), seen = 0;
            again = 2.f;
            for (i = 0; i < n; i++) {
                float x, y, z, yaw; int ent;
                if (!actor_root_alive(i) || seen++ != want) continue;
                actor_get(i, &x, &y, &z, &yaw, &ent);
                player_place(x, y + 75.f, z + 1000.f, 0.09f);
                if (!faced++) fprintf(stderr, "xn: placed 1000 units from robot %d (entity %d), looking 5 degrees beside it, again every two seconds\n", i, ent);
                break;
            }
        }
    }
    if (in->quick_save) quick_save();
    if (in->quick_load) { quick_load(); if (s_f == F_PLAY) return; }
    settings_keep();   /* the difficulty, whenever the Options page or the OSD changed it */
    input_t none;
    memset(&none, 0, sizeof none);
    s_t += dt;
    if (s_note_t > 0) s_note_t -= dt;
    switch (s_f) {
    case F_TITLE:
        if (in->ok || in->menu || in->back || in->fire || in->use) { s_f = F_MENU; s_sel = 0; }
        break;
    case F_MENU:
        {   /* the fire button pages back through the kept radio messages (QOL.txt N6: three are kept) */
            static int was;
            if (in->fire && !was && s_ingame) s_msg_back = msg_last(s_msg_back + 1)[0] ? s_msg_back + 1 : 0;
            was = in->fire;
        }
        if (in->left || in->up) s_sel = (s_sel + 4) % 5;
        if (in->right || in->down) s_sel = (s_sel + 1) % 5;
        if ((in->menu || in->back) && s_ingame) { s_f = F_PLAY; break; }
        if (in->ok) {
            if (s_sel == 0) new_game();
            else if (s_sel == 1) { s_slot_save = 0; s_f = F_SLOTS; }
            else if (s_sel == 2) { if (s_ingame) { s_slot_save = 1; s_f = F_SLOTS; } else note("NOTHING TO SAVE"); }
            else if (s_sel == 3) { s_f = F_OPTIONS; }
            else { s_f = F_QUIT; s_sel = 1; }
        }
        break;
    case F_SLOTS:   /* the slots page: up/down, A loads or saves, B goes back */
        {   /* (LOAD's page has a fifth line, the autosave) */
            int rows = s_slot_save ? SLOTS : SLOTS + 1;
            if (s_slot >= rows) s_slot = 0;
            if (in->up) s_slot = (s_slot + rows - 1) % rows;
            if (in->down) s_slot = (s_slot + 1) % rows;
        }
        if (in->back || in->menu) { s_f = F_MENU; break; }
        if (in->ok) {
            if (s_slot_save) { save_game(); s_f = F_MENU; }
            else if (load_game()) brief();
        }
        break;
    case F_OPTIONS:
        {   /* twelve rows, ten shown: the page scrolls with the cursor */
            int k;
            for (k = 0; k < 13; k++) if (s_opt_order[k] == s_opt_row) s_opt_pos = k;
            if (in->up) s_opt_pos = (s_opt_pos + 12) % 13;
            if (in->down) s_opt_pos = (s_opt_pos + 1) % 13;
            s_opt_row = s_opt_order[s_opt_pos];
            if (s_opt_pos < s_opt_top) s_opt_top = s_opt_pos;
            if (s_opt_pos > s_opt_top + 9) s_opt_top = s_opt_pos - 9;
        }
        if (s_opt_row == 9 && in->ok) {   /* RESTART MISSION (xn_opts2.py): the mission again from its start */
            if (s_ingame) { fprintf(stderr, "xn: mission %d restarted from the Options page\n", s_mission + 1); start_mission(); return; }
            note("NO MISSION TO RESTART");
        }
        if (s_opt_row == 5 && in->ok) { rewind_now(); if (s_f == F_PLAY) return; }
        if (s_opt_row == 12 && in->ok) { s_f = F_CONTROLS; s_ctl_row = 0; break; }   /* the CONTROLS page */
        if (in->left || in->right || in->ok) {
            if (s_opt_row == 0) g_difficulty = (g_difficulty + (in->left ? 2 : 1)) % 3;
            else if (s_opt_row == 1) r_set_fov(in->left ? g_fov - 5 : g_fov >= 100 && in->ok ? 60 : g_fov + 5);
            else if (s_opt_row == 3) r_set_wide(!g_wide);
            else if (s_opt_row == 4) g_aim_assist = !g_aim_assist;
            else if (s_opt_row == 5 || s_opt_row == 9 || s_opt_row == 12) { }   /* the rewind, restart and controls rows: A alone, above */
            else if (s_opt_row == 8) g_crosshair = !g_crosshair;
            else if (s_opt_row == 10) g_invert_look = !g_invert_look;
            else if (s_opt_row == 11) g_dead_zone = in->left ? (g_dead_zone > 5 ? g_dead_zone - 5 : 5) : in->right ? (g_dead_zone < 40 ? g_dead_zone + 5 : 40) : (g_dead_zone >= 40 ? 5 : g_dead_zone + 5);
            else if (s_opt_row == 6 || s_opt_row == 7) {   /* the volumes, in tens; A steps up and wraps to 0 */
                int v = vol_pct(s_opt_row == 6 ? g_sfx_volume : g_music_volume) / 10 * 10;
                v = in->left ? (v >= 10 ? v - 10 : 0) : in->right ? (v <= 90 ? v + 10 : 100) : (v >= 100 ? 0 : v + 10);
                if (s_opt_row == 6) { g_sfx_volume = v / 100.f; sound_play(0, NULL); }
                else sound_set_music_volume(v / 100.f);
            }
            else { int n; missions(&n); if (s_reached >= n) s_reached = n - 1;
                   s_start_at = in->left ? (s_start_at > 0 ? s_start_at - 1 : s_reached) : (s_start_at < s_reached ? s_start_at + 1 : 0); }
        }
        if (in->back || in->menu) s_f = F_MENU;
        break;
    case F_CONTROLS:   /* eight buttons and RESET: up / down picks, left / right (or A) changes, B or Start returns */
        if (in->up) s_ctl_row = (s_ctl_row + 8) % 9;
        if (in->down) s_ctl_row = (s_ctl_row + 1) % 9;
        if (s_ctl_row < 8) {
            if (in->left) g_bind[s_ctl_row] = (g_bind[s_ctl_row] + 7) % 8;
            if (in->right || in->ok) g_bind[s_ctl_row] = (g_bind[s_ctl_row] + 1) % 8;
        } else if (in->ok) memcpy(g_bind, s_bind_house, sizeof g_bind);
        if (in->back || in->menu) s_f = F_OPTIONS;
        break;
    case F_QUIT:
        if (in->left || in->right || in->up || in->down) s_sel ^= 1;
        if (in->ok) { if (s_sel == 0) s_quit = 1; else { s_f = F_MENU; s_sel = 4; } }
        if (in->back || in->menu) { s_f = F_MENU; s_sel = 4; }
        break;
    case F_BRIEF:
        if (s_t > 0.5f && (in->ok || in->menu || in->fire)) start_mission();
        break;
    case F_PLAY:
        if (in->menu) { s_f = F_MENU; s_sel = 0; s_msg_back = 0; break; }
        if (in->map) g_automap = !g_automap;   /* (xn_automap.py) */
        game_tick(in, dt);
        if (getenv("XN_AUTOWIN") && s_t > 1.f) g_mission.counter = 0;   /* testing: the objectives done */
        if (getenv("XN_AUTODIE") && s_t > 1.f) g_pl.health = 0;        /* testing: killed */
        if (g_pl.dead || g_pl.health <= 0 || g_mission.failed) { s_f = F_FAILED; s_t = 0; break; }
        s_stat_time += dt;
        if (g_mission.won) { s_f = F_WON; s_t = 0; }
        break;
    case F_WON:
        /* the world stands still behind the screen: with the stats it stays ten seconds, and robots still firing
           took the health the next mission starts with (seen on the SS1: 60, 23, 0 while it was held) */
        if ((s_t > 10.f && !getenv("XN_WONHOLD")) || (s_t > 1.f && (in->ok || in->fire))) {   /* (ten seconds for the stats; three before. Testing: XN_WONHOLD keeps the screen until a button) */
            /* the next mission: half the bar back, half the armour (damage-hud.md) */
            s_snapshot = g_pl;
            s_snapshot.health += 500.f; if (s_snapshot.health > 1000.f) s_snapshot.health = 1000.f;
            s_snapshot.armour += 0.5f; if (s_snapshot.armour > 1.f) s_snapshot.armour = 1.f;
            s_snapshot.mode = 0;
            s_mission++;
            { int n; missions(&n); if (s_mission < n) autosave(); }
            brief();
        }
        break;
    case F_FAILED:
        game_tick(&none, dt);
        if (s_t > 2.4f) { s_f = F_RESTART; s_sel = 0; }
        break;
    case F_RESTART:
        if (in->left || in->right) s_sel ^= 1;
        if (in->ok) { if (s_sel == 0) brief(); else { s_ingame = 0; s_f = F_MENU; s_sel = 0; music_play("TITLE.HMI"); } }
        break;
    case F_END:
        if (s_t > 1.f && (in->ok || in->menu)) { s_ingame = 0; s_f = F_MENU; s_sel = 0; }
        break;
    }
    /* behind the title and the menu out of a game: the first map turning slowly */
    if (!s_ingame && (s_f == F_TITLE || s_f == F_MENU || s_f == F_OPTIONS || s_f == F_QUIT || s_f == F_SLOTS || s_f == F_CONTROLS)) {
        input_t spin = none; spin.turn = 0.08f;
        game_tick(&spin, dt);
    }
}

/* ------------------------------------------------------------------ drawing */
static void dim_rect(int x, int y, int w, int h) {
    int yy, xx;
    for (yy = y; yy < y + h; yy++) for (xx = x; xx < x + w; xx++)
        if (xx >= 0 && xx < SCR_W && yy >= 0 && yy < SCR_H) g_fb[yy * SCR_W + xx] = g_haze[20][g_fb[yy * SCR_W + xx]];
}

static void centre_text(int y, int colour, const char *t) { draw_text(4, (SCR_W - text_width(4, t)) / 2, y, colour, t); }

static void draw_img(const char *name) { img_t *im = img_get(name); if (im) blit(im->px, im->w, im->h, im->x, im->y, 1); }

static void yes_no(const char *box, int sel) {
    img_t *im = img_get(box);
    cfa_t *b = cfa_get("RESTBTN.CFA");
    if (!im) return;
    blit(im->px, im->w, im->h, im->x, im->y, 0);
    /* the yes / no halves under the question: a frame line around the one picked */
    {
        int x0 = im->x + (sel ? im->w / 2 : 0) + 1, y0 = im->y + im->h - 13, w = im->w / 2 - 2, k;
        for (k = 0; k < w; k++) { g_fb[y0 * SCR_W + x0 + k] = 0xB7; g_fb[(y0 + 11) * SCR_W + x0 + k] = 0xB7; }
        for (k = 0; k < 12; k++) { g_fb[(y0 + k) * SCR_W + x0] = 0xB7; g_fb[(y0 + k) * SCR_W + x0 + w - 1] = 0xB7; }
    }
    (void)b;
}

static void menu_bar(void) {
    img_t *bar = img_get("MAIN1.IMG");
    cfa_t *hi = cfa_get("MAIN1BTN.CFA");
    if (!bar) return;
    blit(bar->px, bar->w, bar->h, 0, 0, 0);
    if (hi && hi->frames > s_sel) {
        /* the highlighted button: its part of the frame */
        int x0 = MENU_X[s_sel], x1 = MENU_X[s_sel + 1] - 1, y, x;
        for (y = 0; y < hi->h && y < 17; y++) for (x = x0; x < x1 && x < hi->w; x++) {
            uint8_t c = hi->px[s_sel][y * hi->w + x];
            if (c) g_fb[y * SCR_W + x] = c;
        }
    } else {
        int k, x0 = MENU_X[s_sel], x1 = MENU_X[s_sel + 1] - 2;
        for (k = x0; k <= x1; k++) { g_fb[k] = 0xB7; g_fb[16 * SCR_W + k] = 0xB7; }
    }
}

static void wrap_text(int x, int y, int w, int colour, const char *t, int maxlines) {
    char line[96]; int lines = 0;
    while (*t && lines < maxlines) {
        int n = 0, last = -1, px = 0;
        while (t[n] && n < 94) {
            char c[2] = { t[n], 0 };
            px += text_width(4, c);
            if (px > w) break;
            if (t[n] == ' ') last = n;
            n++;
        }
        if (t[n] && last > 0) n = last;
        memcpy(line, t, n); line[n] = 0;
        draw_text(4, x, y, colour, line);
        y += font_height(4) + 2; lines++;
        t += n; while (*t == ' ') t++;
    }
}

void front_draw(void) {
    int n; const mission_row_t *m = missions(&n);
    switch (s_f) {
    case F_TITLE: {
        img_t *im = img_get(g_game == GAME_SKYNET ? "SKYNTRMP.IMG" : "START.IMG");
        use_named(g_game == GAME_SKYNET ? "SKYNTRMP.COL" : "START.COL");
        memset(g_fb, 0, sizeof g_fb);
        if (im) blit(im->px, im->w, im->h, im->x, im->y, 0);
        if (fmodf(s_t, 1.f) < 0.6f) {
            /* on a box of the picture's darkest colour: the words were white on SkyNET's white and yellow flames
               (seen on the SS1, 2026-12-17) */
            int i, dark = 0, dl = 1 << 30, tw = text_width(4, "PRESS A BUTTON"), x0 = (SCR_W - tw) / 2 - 5, yy, xx;
            for (i = 0; i < 256; i++) {
                int l = (int)((g_pal[i] >> 16) & 255) * 3 + (int)((g_pal[i] >> 8) & 255) * 6 + (int)(g_pal[i] & 255);
                if (l < dl) { dl = l; dark = i; }
            }
            for (yy = 187; yy < 190 + font_height(4) + 3 && yy < SCR_H; yy++) for (xx = x0; xx < x0 + tw + 10; xx++)
                if (xx >= 0 && xx < SCR_W) g_fb[yy * SCR_W + xx] = (uint8_t)dark;
            centre_text(190, pal_brightest(), "PRESS A BUTTON");
        }
        return;
    }
    case F_BRIEF: {
        char nm[16]; img_t *im; int hi;
        snprintf(nm, sizeof nm, "BRIEF%03d.IMG", m[s_mission < n ? s_mission : 0].start);
        im = img_get(nm);
        /* SkyNET's pictures go with BRIEF2.COL; Future Shock has only BRIEF.COL (2026-12-07: without it the picture
         * took the game's palette and its colours came out wrong) */
        if (!(im && use_named("BRIEF2.COL"))) use_named("BRIEF.COL");
        hi = pal_brightest();
        memset(g_fb, 0, sizeof g_fb);
        if (im) blit(im->px, im->w, im->h, im->x, im->y, 0);
        {
            char t[48];
            snprintf(t, sizeof t, "MISSION %d", s_mission + 1);
            draw_text(4, 4, 3, hi, t);
        }
        wrap_text(6, 153, 308, hi, g_mission.objectives[0] ? g_mission.objectives : "", 6);
        if (s_t > 0.5f && fmodf(s_t, 1.f) < 0.6f) draw_text(4, SCR_W - text_width(4, "PRESS A") - 4, 3, hi, "PRESS A");
        return;
    }
    case F_END:
        use_palette(s_game_pal);
        memset(g_fb, 0, sizeof g_fb);
        centre_text(90, 0xB7, "THE WAR IS OVER, SOLDIER.");
        centre_text(104, 0xB7, "THANK YOU FOR PLAYING.");
        return;
    default: break;
    }
    use_palette(s_game_pal);
    game_draw();
    switch (s_f) {
    case F_MENU: case F_OPTIONS: case F_QUIT: case F_SLOTS: case F_CONTROLS:
        menu_bar();
        if (!s_ingame) {
            char t[32];
            dim_rect(0, 160, 320, 40);
            snprintf(t, sizeof t, "%s", g_game == GAME_SKYNET ? "THE TERMINATOR: SKYNET" : "THE TERMINATOR: FUTURE SHOCK");
            centre_text(176, 0xB7, t);
        }
        if (s_f == F_MENU && s_ingame && g_mission.objectives[0]) {
            /* QOL.txt objective log (xn_objectives.py, 2026-12-17): the objectives again, under the menu bar,
               whenever the menu is opened in a mission (the briefing showed them once) */
            dim_rect(4, 50, 312, 64);
            centre_text(54, 0xB7, "MISSION OBJECTIVES");
            wrap_text(10, 66, 300, 0xB7, g_mission.objectives, 5);
            if (!msg_last(s_msg_back)[0]) s_msg_back = 0;
            if (msg_last(0)[0]) {   /* the last radio message again (xn_msghist.py); RT pages back to the older two */
                char one[512], head[48]; int k, sp = 1, n = 0, kept = 1;
                const char *t = msg_last(s_msg_back);
                while (kept < 3 && msg_last(kept)[0]) kept++;
                for (k = 0; t[k] && n < 510; k++) {   /* the box's line breaks and runs of spaces as one space */
                    char c = t[k] == 10 || t[k] == 13 ? ' ' : t[k];
                    if (c == ' ' && sp) continue;
                    sp = c == ' '; one[n++] = c;
                }
                one[n] = 0;
                dim_rect(4, 116, 312, 42);
                if (kept > 1) snprintf(head, sizeof head, "MESSAGE %d OF %d   (RT: OLDER)", s_msg_back + 1, kept);
                else snprintf(head, sizeof head, "LAST MESSAGE");
                centre_text(119, 0xB7, head);
                wrap_text(10, 129, 300, 0xB7, one, 3);
            }
        }
        if (s_f == F_SLOTS) {
            int k;
            dim_rect(8, 46, 304, 110);
            centre_text(52, 0xB7, s_slot_save ? "SAVE TO WHICH SLOT" : "LOAD WHICH SLOT");
            for (k = 0; k < (s_slot_save ? SLOTS : SLOTS + 1); k++) {
                char row[96], line[100];
                slot_line(k, row, sizeof row);
                snprintf(line, sizeof line, "%s%s", k == s_slot ? "> " : "", row);
                centre_text(68 + k * 14, 0xB7, line);
            }
            centre_text(142, 0xB7, "A: OK   B: BACK");
        }
        if (s_f == F_OPTIONS) {
            static const char *D[3] = { "DIFFICULTY:  LOW", "DIFFICULTY:  MEDIUM", "DIFFICULTY:  HIGH" };
            char row[80], fv[96]; int k;
            dim_rect(8, 46, 304, 122);   /* (the hint line is 300 pixels wide; eleven lines, 10 pixels apart) */
            for (k = 0; k < 10; k++) {
                int id = s_opt_order[s_opt_top + k];
                switch (id) {
                case 0: snprintf(row, sizeof row, "%s", D[g_difficulty]); break;
                case 1: snprintf(row, sizeof row, "FIELD OF VIEW:  %d", g_fov); break;
                case 2: snprintf(row, sizeof row, "NEW GAME STARTS AT MISSION:  %d OF %d REACHED", s_start_at + 1, s_reached + 1); break;
                case 3: snprintf(row, sizeof row, "WIDESCREEN (16:9 SCREEN, FULL SCREEN):  %s", g_wide ? "ON" : "OFF"); break;
                case 4: snprintf(row, sizeof row, "AIM ASSIST:  %s", g_aim_assist ? "ON" : "OFF"); break;
                case 5: snprintf(row, sizeof row, "REWIND 20 TO 30 SECONDS:  PRESS A"); break;
                case 6: snprintf(row, sizeof row, "SOUND VOLUME:  %d", vol_pct(g_sfx_volume)); break;
                case 7: snprintf(row, sizeof row, "MUSIC VOLUME:  %d", vol_pct(g_music_volume)); break;
                case 8: snprintf(row, sizeof row, "CROSSHAIR:  %s", g_crosshair ? "ON" : "OFF"); break;
                case 9: snprintf(row, sizeof row, "RESTART MISSION:  PRESS A"); break;
                case 10: snprintf(row, sizeof row, "INVERT LOOK (UP / DOWN):  %s", g_invert_look ? "ON" : "OFF"); break;
                case 12: snprintf(row, sizeof row, "CONTROLS (THE PAD'S BUTTONS):  PRESS A"); break;
                default: snprintf(row, sizeof row, "STICK DEAD ZONE:  %d", g_dead_zone); break;
                }
                snprintf(fv, sizeof fv, "%s%s", id == s_opt_row ? "> " : "", row);
                centre_text(56 + 10 * k, 0xB7, fv);
            }
            if (s_opt_top > 0) draw_text(4, 300, 56, 0xB7, "^");            /* more rows above / below */
            if (s_opt_top < 3) draw_text(4, 300, 146, 0xB7, "v");
            centre_text(157, 0xB7, "UP / DOWN PICKS, LEFT / RIGHT CHANGES, B RETURNS");
        }
        if (s_f == F_CONTROLS) {
            char fv[96]; int k;
            dim_rect(8, 46, 304, 122);
            centre_text(50, 0xB7, "CONTROLS");
            for (k = 0; k < 8; k++) {
                snprintf(fv, sizeof fv, "%s%s:  %s", k == s_ctl_row ? "> " : "", g_bind_button[k], g_bind_action[g_bind[k]]);
                centre_text(62 + 10 * k, 0xB7, fv);
            }
            snprintf(fv, sizeof fv, "%sRESET TO THE HOUSE LAYOUT:  PRESS A", s_ctl_row == 8 ? "> " : "");
            centre_text(144, 0xB7, fv);
            centre_text(157, 0xB7, "UP / DOWN PICKS, LEFT / RIGHT CHANGES, B RETURNS");
        }
        if (s_f == F_QUIT) yes_no("QUITMAIN.IMG", s_sel);
        break;
    case F_WON:
        draw_img("WELLDONE.IMG");
        {   /* QOL.txt "End-of-level stats": time, robots destroyed, health left */
            char t[64];
            int secs = (int)s_stat_time, hp = (int)(g_pl.health / 10.f + .5f);
            dim_rect(60, 96, 200, 44);   /* (between the picture's words and the status panel) */
            snprintf(t, sizeof t, "TIME:  %d:%02d", secs / 60, secs % 60);
            centre_text(100, 0xB7, t);
            snprintf(t, sizeof t, "ROBOTS DESTROYED:  %d", g_stat_kills);
            centre_text(112, 0xB7, t);
            snprintf(t, sizeof t, "HEALTH LEFT:  %d", hp < 0 ? 0 : hp > 100 ? 100 : hp);
            centre_text(124, 0xB7, t);
        }
        break;
    case F_FAILED: draw_img("FAILED.IMG"); break;
    case F_RESTART: yes_no("RESTART.IMG", s_sel); break;
    default: break;
    }
    if (s_note_t > 0) { int ny = (s_f == F_MENU && s_ingame) ? 30 : 90; dim_rect(80, ny, 160, 16); centre_text(ny + 4, 0xB7, s_note); }   /* (below the objectives box) */
}
