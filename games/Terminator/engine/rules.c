/* xnengine rules: the map's objects (docs/game-logic/action-handlers.md, objectives.md, pickups.md, message-box.md,
 * missions.md). Every entity carries an act, a state byte (bit 0 enabled, 1 act on every hit, 2 act on death, 3 a
 * wall switch, 4 a walk-on pad) and a link to the next entity of its chain. ObjFlipLink walks a chain toggling bit 0
 * and running the cue of each record that goes up; the handlers of the enabled records run every frame. */
#include "xn.h"
#include "tables.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

void rotation(int yaw, int pitch, int roll, float R[9]);

/* ------------------------------------------------------------------ the act table (skynet-sdl ActRules, SKYNET.EXE v1.01) */
enum { K_NONE, K_LIGHT, K_DESTRUCT, K_DEMOLISH, K_HINT, K_OBJECTIVE, K_FAIL, K_RELAY, K_MOVER, K_WATER, K_SOUND, K_LOOP,
       K_VOICE, K_GATE, K_EXIT, K_PROX, K_SPAWN, K_PICKUP, K_INERT };
enum { M_SLIDE, M_SWING, M_JUMP, M_SLIDE5F, M_ROT };

typedef struct { int fam, p4, p6; } mover_def_t;
static mover_def_t s_mover[256];
static int s_mover_ok[256];

static void movers_init(void) {
    static int done;
    int i;
#define PAIRS(first, fm, pp4, ...) { static const int v[] = { __VA_ARGS__ }; for (i = 0; i < (int)(sizeof v / sizeof v[0]); i++) { s_mover[(first) + i].fam = fm; s_mover[(first) + i].p4 = pp4; s_mover[(first) + i].p6 = v[i]; s_mover_ok[(first) + i] = 1; } }
    if (done) return;
    done = 1;
    PAIRS(0x30, M_JUMP, 0, 512, 65024) PAIRS(0x32, M_JUMP, 1, 512, 65024) PAIRS(0x34, M_JUMP, 2, 512, 65024)
    PAIRS(0x36, M_ROT, 0, 1024) PAIRS(0x37, M_ROT, 1, 1024) PAIRS(0x38, M_ROT, 2, 1024)
    PAIRS(0x39, M_ROT, 0, 0, 0) PAIRS(0x3b, M_ROT, 1, 0, 0) PAIRS(0x3d, M_ROT, 2, 0, 0)
    PAIRS(0x3f, M_SLIDE, 0, 64, 64, 128, 128, 256, 256, 512, 512)
    PAIRS(0x59, M_SLIDE, 1, 64, 64, 128, 128, 256, 256)
    PAIRS(0x5f, M_SLIDE5F, 316, 128)
    PAIRS(0x61, M_SLIDE, 1, 512, 512, 2048, 2048, 2560, 2560, 24, 24, 768, 768, 480, 480, 378, 378, 1024, 1024, 1520, 1520)
    PAIRS(0x73, M_SLIDE, 2, 64, 64, 128, 128, 256, 256, 512, 512, 640, 640, 384, 384)
    PAIRS(0x8d, M_SWING, 0, 256, 256, 512, 512, 1024, 1024)
    PAIRS(0xa5, M_SLIDE, 1, 688, 688)
    PAIRS(0xa7, M_SWING, 1, 256, 256, 512, 512, 1024, 1024)
    PAIRS(0xbd, M_SLIDE, 0, 0, 0, 0, 0)
    PAIRS(0xc1, M_SWING, 2, 256, 256, 512, 512, 1024, 1024)
#undef PAIRS
}

static int act_kind(int act, int variant) {
    if (act == 0) return K_NONE;
    if (act <= 0x03 || (act >= 0x0D && act <= 0x12)) return variant == 2 ? K_LIGHT : K_INERT;
    if (act == 0x18 || act == 0x19) return K_DESTRUCT;
    if (act == 0x1B) return K_DEMOLISH;
    if (act >= 0x1C && act <= 0x25) return K_HINT;
    if (act >= 0x26 && act <= 0x2A) return K_OBJECTIVE;
    if (act == 0x2B) return K_FAIL;
    if (act == 0x2C) return K_RELAY;
    movers_init();
    if (act < 256 && s_mover_ok[act]) return K_MOVER;
    if (act >= 0xD6 && act <= 0xDA) return K_WATER;
    if (act >= 0xDB && act <= 0xEB) return K_SOUND;
    if (act == 0xED) return K_VOICE;
    if (act == 0xEE) return K_LOOP;
    if (act == 0xEF) return K_GATE;
    if (act == 0xF0) return K_EXIT;
    if (act == 0xF1 || act == 0xF2) return K_PROX;
    if (act == 0xF3) return K_SPAWN;
    if (act == 0xFD) return K_PICKUP;
    return K_INERT;
}

int rules_is_mover_act(int act) { return act > 0 && act < 256 && act_kind(act, 1) == K_MOVER; }

static const int SOUND_CUE[17] = { 40, 41, 42, 43, 44, 45, 46, 47, 77, 93, 95, 109, 110, 111, 112, 113, 114 };

/* ------------------------------------------------------------------ the pickups (item table 0x35800) */
typedef struct { int sprite, pool, amount, heal, armour, weapon; const char *msg; } item_t;
static const item_t ITEMS[] = {
    { 25600, 0, 100, 0, 0, 3, "50 CAL MACHINE GUN" }, { 25601, 0, 100, 0, 0, -1, "BULLETS" }, { 25602, 0, 25, 0, 0, -1, "BULLETS" },
    { 25603, 8, 1, 0, 0, -1, "CANISTER" }, { 25604, 9, 1, 0, 0, -1, "SATCHEL CHARGE" }, { 25605, 6, 1, 0, 0, -1, "MOLOTOV" },
    { 25606, 2, 10, 0, 0, 5, "GRENADE LAUNCHER" }, { 25607, 2, 1, 0, 0, -1, "GRENADE" }, { 25608, 2, 1, 0, 0, -1, "GRENADE" },
    { 25609, 4, 50, 0, 0, 8, "LASER CANNON" }, { 25611, 4, 35, 0, 0, 7, "LASER RIFLE" }, { 25612, 0, 50, 0, 0, 2, "ASSAULT RIFLE" },
    { 25613, 4, 100, 0, 0, 11, "PLASMA CANNON" }, { 25614, 2, 5, 0, 0, -1, "GRENADES" }, { 25615, 2, 5, 0, 0, -1, "GRENADES" },
    { 25728, 5, 1, 0, 0, -1, "PIPE BOMB" }, { 25729, 4, 50, 0, 0, 10, "PLASMA RIFLE" }, { 25731, 4, 25, 0, 0, 9, "PLASMA PISTOL" },
    { 25733, 3, 2, 0, 0, 6, "ROCKET LAUNCHER" }, { 25734, 3, 1, 0, 0, -1, "ROCKET" }, { 25735, 1, 25, 0, 0, -1, "SHELLS" },
    { 25736, 1, 20, 0, 0, 4, "SHOTGUN" }, { 25737, 0, 25, 0, 0, 1, "UZI" }, { 25738, 3, 5, 0, 0, -1, "ROCKETS" },
    { 27392, -1, 0, 0, 3277, -1, "LIGHT ARMOR" }, { 27393, -1, 0, 0, 6554, -1, "MEDIUM ARMOR" }, { 27394, -1, 0, 0, 16384, -1, "HEAVY ARMOR" },
    { 27395, -1, 0, 0, 32768, -1, "BODY ARMOR" }, { 27399, -1, 0, 50, 0, -1, "LARGE MEDKIT" }, { 27400, -1, 0, 25, 0, -1, "MEDKIT" },
    { 27401, -1, 0, 10, 0, -1, "SMALL MEDKIT" }, { 27402, -1, 0, 5, 0, -1, "BANDAGES" }, { 27405, 4, 10, 0, 0, -1, "ENERGY CELL" },
    { 27406, 4, 25, 0, 0, -1, "ENERGY PACK" },
};
static const item_t *item_for(int sprite) {
    size_t i;
    for (i = 0; i < sizeof ITEMS / sizeof ITEMS[0]; i++) if (ITEMS[i].sprite == sprite) return &ITEMS[i];
    return NULL;
}

/* ------------------------------------------------------------------ the mission (survives the maps of one mission) */
mission_t g_mission;

static void mission_free(void) {
    int i, k;
    for (i = 0; i < 16; i++) for (k = 0; k < g_mission.nsec[i]; k++) free(g_mission.sec[i][k]);
    memset(&g_mission, 0, sizeof g_mission);
}

/* the briefing text <start map>.TXT of MDMDBRIF.BSA: sections [XX] of ####-separated entries, %%%% ends one */
void mission_begin(int start_map) {
    char nm[16]; uint32_t n; uint8_t *b; char *t, *p;
    int i, sec = -1;
    mission_free();
    g_mission.start_map = start_map;
    snprintf(nm, sizeof nm, "%03d.TXT", start_map);
    b = archive_read("MDMDBRIF.BSA", nm, &n);
    if (!b) return;
    t = malloc(n + 1); memcpy(t, b, n); t[n] = 0; free(b);
    p = t;
    {
        char cur[1024]; int clen = 0;
        cur[0] = 0;
        while (*p) {
            char line[512]; int l = 0;
            while (*p && *p != '\n' && l < 511) { if (*p != '\r') line[l++] = *p; p++; }
            line[l] = 0;
            if (*p == '\n') p++;
            if (line[0] == '[' && l >= 4 && line[3] == ']') {
                sec = -1;
                if (line[1] == 'M' && line[2] >= '1' && line[2] <= '5') sec = line[2] - '1';
                else if (line[1] == 'G' && line[2] >= '1' && line[2] <= '9') sec = 5 + line[2] - '1';
                else if (line[1] == 'E' && line[2] == 'N') sec = 15;
                clen = 0; cur[0] = 0;
                continue;
            }
            if (!strcmp(line, "####")) {
                if (sec >= 0 && sec < 16 && g_mission.nsec[sec] < MAX_ENTRIES) {
                    cur[clen] = 0;
                    g_mission.sec[sec][g_mission.nsec[sec]++] = strdup(cur);
                }
                clen = 0; cur[0] = 0;
                continue;
            }
            if (!strcmp(line, "%%%%")) { sec = -1; continue; }
            if (sec >= 0 && !(line[0] == '[' && strchr(line, ']'))) {
                if (clen && clen < 1000) cur[clen++] = ' ';
                for (i = 0; line[i] && clen < 1020; i++) cur[clen++] = line[i];
                cur[clen] = 0;
            }
        }
    }
    free(t);
    for (i = 0; i < 5; i++) g_mission.counter += g_mission.nsec[i];
    if (g_mission.nsec[15]) snprintf(g_mission.objectives, sizeof g_mission.objectives, "%s", g_mission.sec[15][0]);
    fprintf(stderr, "xn: mission of MAP.%03d: %d objectives\n", start_map, g_mission.counter);
}

/* ------------------------------------------------------------------ messages: the panel box (typed) and the status lines */
static char s_msg[512];
static int s_msg_typed;
static char s_status[6][40];
static float s_status_t[6];

/* the message history (QOL.txt, xn_msghist.py 2026-12-17): the box's last messages, newest first */
static char s_hist[3][512];
const char *msg_last(int back) { return back >= 0 && back < 3 ? s_hist[back] : ""; }
void msg_box(const char *text) {
    if (text && text[0] && strcmp(text, s_hist[0])) {
        memmove(s_hist[1], s_hist[0], sizeof s_hist[0] * 2);
        snprintf(s_hist[0], sizeof s_hist[0], "%s", text);
    }
    snprintf(s_msg, sizeof s_msg, "%s", text);
    s_msg_typed = 0;
    sound_play(0x51, NULL);
}

void msg_status(const char *text) { if (getenv("XN_MSGLOG")) { fputs("status: ", stderr); fputs(text, stderr); fputc(10, stderr); }   /* tests read the notices */
    int i, best = 0;
    for (i = 0; i < 6; i++) { if (s_status_t[i] <= 0) { best = i; break; } if (s_status_t[i] < s_status_t[best]) best = i; }
    snprintf(s_status[best], sizeof s_status[best], "%s", text);
    s_status_t[best] = 3.f;
}

int msg_typing(void) { return s_msg_typed < (int)strlen(s_msg); }

/* the box: the text wrapped to 98 pixels of FONT0004, the last 4 lines of what has been typed */
void msg_hud(hud_t *h) {
    static char lines[32][48];
    int nl = 0, i = 0, n = s_msg_typed;
    while (i < n && nl < 32) {
        int start = i, last_space = -1, w = 0, j, len;
        for (j = i; j < n; j++) {
            char c[2] = { s_msg[j], 0 };
            if (s_msg[j] == ' ') last_space = j;
            w += text_width(4, c);
            if (w > 98 || j - start >= 46) break;
        }
        if (j < n && last_space > start) j = last_space;
        len = j - start; if (len > 47) len = 47;
        memcpy(lines[nl], s_msg + start, len); lines[nl][len] = 0; nl++;
        i = j; while (i < n && s_msg[i] == ' ') i++;
        if (j == start) i++;
    }
    for (i = 0; i < 4; i++) {
        int k = nl - 4 + i;
        snprintf(h->msg[i], sizeof h->msg[i], "%s", k >= 0 ? lines[k] : "");
    }
}

static void msg_tick(float dt) {
    int i;
    if (s_msg_typed < (int)strlen(s_msg)) s_msg_typed++;
    for (i = 0; i < 6; i++) if (s_status_t[i] > 0) s_status_t[i] -= dt;
}

void msg_draw_status(void) {
    int i, y = 3;
    for (i = 0; i < 6; i++) if (s_status_t[i] > 0) {
        draw_text(4, 5, y + 1, 0x7F, s_status[i]);
        draw_text(4, 4, y, 0xB7, s_status[i]);
        y += font_height(4) + 2;
    }
}

void msg_clear(void) { s_msg[0] = 0; s_msg_typed = 0; memset(s_status_t, 0, sizeof s_status_t); }

/* ------------------------------------------------------------------ the level's runtime */
typedef struct {
    int state, act, hp, spent;
    float off[3];        /* a mover's travel (world) */
    float ang[3];        /* a mover's turn (2048ths): pitch, yaw, roll */
    float prog;          /* a running mover's progress */
    int inst;            /* the mesh, -1 */
} erun_t;

typedef struct { tex_t *t; float x, y, z, scale; int ent, hidden, item; } spr_t;

static erun_t *s_e;
static int s_ne;
static spr_t s_spr[1024];
static int s_nspr;
static int s_exit_map = -1, s_exit_set, s_prev_map;
static float s_exit_latch_x, s_exit_latch_z;
static int s_exit_latched;
static unsigned s_rng = 777;
static int rnd(void) { s_rng = s_rng * 1103515245u + 12345u; return (int)((s_rng >> 16) & 0x7fff); }

/* the map overlay: the runtime of each map visited in this mission (DOS MstSave / MstLoad) */
#define MAX_OVERLAY 64
static struct { int map, n; erun_t *e; int nspr; uint8_t sprhid[1024]; int ndead; int dead[256]; } s_ov[MAX_OVERLAY];
int actors_dead_ents(int *out, int max);
void actors_remove_ent(int ent);
static int s_nov;

void rules_new_mission(void) {
    int i;
    for (i = 0; i < s_nov; i++) free(s_ov[i].e);
    s_nov = 0; s_prev_map = 0;
}

static void ent_pose(int ei) {
    const ent_t *e = &g_map->ent[ei];
    erun_t *r = &s_e[ei];
    inst_t *in;
    if (r->inst < 0) return;
    in = &g_inst[r->inst];
    rotation(e->yaw + (int)r->ang[1], e->pitch + (int)r->ang[0], e->roll + (int)r->ang[2], in->R);
    in->x = (float)e->x + r->off[0]; in->y = (float)-e->y + r->off[1]; in->z = (float)-e->z + r->off[2];
    inst_pose(in);
}

static void add_sprite(tex_t *t, float x, float y, float z, float scale, int ent, int item) {
    spr_t *s;
    if (!t || s_nspr >= 1024) return;
    s = &s_spr[s_nspr++];
    s->t = t; s->x = x; s->y = y; s->z = z; s->scale = scale; s->ent = ent; s->hidden = 0; s->item = item;
}

static float sprite_base(const ent_t *e, tex_t *t, float scale) {
    float h = (t->sprite ? t->fh[0] : t->h) * scale, base = (float)-e->y - 16.f;
    if (g_map->outdoor && g_wld) base = wld_height(g_wld, (float)e->x, (float)-e->z);
    return base + h * 0.5f;
}

void rules_level_start(int mapnum) {
    int i, k;
    free(s_e);
    s_ne = g_map->nent;
    s_e = calloc(s_ne + 1, sizeof *s_e);
    s_nspr = 0;
    s_exit_map = -1;
    for (i = 0; i < s_ne; i++) {
        const ent_t *e = &g_map->ent[i];
        s_e[i].state = e->state; s_e[i].act = e->marker >= 0 ? 0 : e->act; s_e[i].hp = e->hp; s_e[i].inst = -1;
    }
    for (k = 0; k < g_ninst; k++) if (g_inst[k].ent >= 0) s_e[g_inst[k].ent].inst = k;
    /* the sprites; the item sprites become pickups (act 0xFD, FUN_0011d600) */
    for (i = 0; i < s_ne; i++) {
        const ent_t *e = &g_map->ent[i];
        tex_t *t; const item_t *it; float scale;
        if (e->variant != 3 || e->marker >= 0) continue;
        t = tex_get(e->sprite >> 7, e->sprite & 0x7F);
        it = item_for(e->sprite);
        if (it) { s_e[i].act = 0xFD; s_e[i].state |= 1; }
        if (!t) continue;
        scale = it ? 1.f : 2.f;
        add_sprite(t, (float)e->x, sprite_base(e, t, scale), (float)-e->z, scale, i, it ? e->sprite : 0);
    }
    /* the overlay of an earlier visit */
    for (k = 0; k < s_nov; k++) if (s_ov[k].map == mapnum && s_ov[k].n == s_ne) {
        memcpy(s_e, s_ov[k].e, sizeof *s_e * s_ne);
        for (i = 0; i < s_nspr && i < s_ov[k].nspr; i++) s_spr[i].hidden = s_ov[k].sprhid[i];
        for (i = 0; i < s_ne; i++) if (s_e[i].inst >= 0) { g_inst[s_e[i].inst].hidden = s_e[i].spent; ent_pose(i); }
        for (i = 0; i < s_ov[k].ndead; i++) actors_remove_ent(s_ov[k].dead[i]);
        break;
    }
    /* the arrival: an exit around the spawn is latched until the player has left it */
    s_exit_latched = 1; s_exit_latch_x = g_cam.x; s_exit_latch_z = g_cam.z;
    rules_reset_paths();
}

void rules_level_end(int mapnum) {
    int k, i;
    for (k = 0; k < s_nov; k++) if (s_ov[k].map == mapnum) break;
    if (k == s_nov) { if (s_nov == MAX_OVERLAY) return; s_nov++; s_ov[k].e = NULL; }
    s_ov[k].map = mapnum; s_ov[k].n = s_ne;
    free(s_ov[k].e); s_ov[k].e = malloc(sizeof *s_e * (s_ne + 1));
    memcpy(s_ov[k].e, s_e, sizeof *s_e * s_ne);
    s_ov[k].nspr = s_nspr;
    for (i = 0; i < s_nspr && i < 1024; i++) s_ov[k].sprhid[i] = (uint8_t)s_spr[i].hidden;
    s_ov[k].ndead = actors_dead_ents(s_ov[k].dead, 256);
    s_prev_map = mapnum;
}

/* ------------------------------------------------------------------ the quick save (xn_quicksave.py, 2026-12-16)
 * The mission's counters and the map overlays, the current map's taken as when it is left. The briefing text is
 * not stored: mission_begin() reads it again before rules_quick_read(). */
int rules_quick_write(void *file) {
    FILE *f = (FILE *)file; int k, prev = s_prev_map;
    rules_level_end(g_mapnum);      /* this map's state into its overlay, as at an exit */
    s_prev_map = prev;              /* (the way back of a "previous map" exit stays what it was) */
    fwrite(&g_mission.counter, sizeof(int), 1, f); fwrite(&g_mission.failed, sizeof(int), 1, f);
    fwrite(&g_mission.won, sizeof(int), 1, f); fwrite(&g_mission.done_t, sizeof(float), 1, f);
    fwrite(g_mission.used, sizeof g_mission.used, 1, f);
    fwrite(&s_prev_map, sizeof(int), 1, f); fwrite(&s_nov, sizeof(int), 1, f);
    for (k = 0; k < s_nov; k++) {
        fwrite(&s_ov[k].map, sizeof(int), 1, f); fwrite(&s_ov[k].n, sizeof(int), 1, f);
        fwrite(&s_ov[k].nspr, sizeof(int), 1, f); fwrite(&s_ov[k].ndead, sizeof(int), 1, f);
        fwrite(s_ov[k].e, sizeof(erun_t), (size_t)s_ov[k].n, f);
        fwrite(s_ov[k].sprhid, 1, sizeof s_ov[k].sprhid, f); fwrite(s_ov[k].dead, sizeof(int), 256, f);
    }
    return !ferror(f);
}

int rules_quick_read(void *file) {
    FILE *f = (FILE *)file; int k, n = 0, ok = 1;
    for (k = 0; k < s_nov; k++) free(s_ov[k].e);
    s_nov = 0;
    ok &= fread(&g_mission.counter, sizeof(int), 1, f) == 1; ok &= fread(&g_mission.failed, sizeof(int), 1, f) == 1;
    ok &= fread(&g_mission.won, sizeof(int), 1, f) == 1; ok &= fread(&g_mission.done_t, sizeof(float), 1, f) == 1;
    ok &= fread(g_mission.used, sizeof g_mission.used, 1, f) == 1;
    ok &= fread(&s_prev_map, sizeof(int), 1, f) == 1; ok &= fread(&n, sizeof(int), 1, f) == 1;
    if (!ok || n < 0 || n > MAX_OVERLAY) return 0;
    for (k = 0; k < n; k++) {
        ok &= fread(&s_ov[k].map, sizeof(int), 1, f) == 1; ok &= fread(&s_ov[k].n, sizeof(int), 1, f) == 1;
        ok &= fread(&s_ov[k].nspr, sizeof(int), 1, f) == 1; ok &= fread(&s_ov[k].ndead, sizeof(int), 1, f) == 1;
        if (!ok || s_ov[k].n < 0 || s_ov[k].n > 65536 || s_ov[k].ndead < 0 || s_ov[k].ndead > 256) { s_ov[k].e = NULL; return 0; }
        s_ov[k].e = malloc(sizeof(erun_t) * (size_t)(s_ov[k].n + 1));
        s_nov = k + 1;
        ok &= fread(s_ov[k].e, sizeof(erun_t), (size_t)s_ov[k].n, f) == (size_t)s_ov[k].n;
        ok &= fread(s_ov[k].sprhid, 1, sizeof s_ov[k].sprhid, f) == sizeof s_ov[k].sprhid;
        ok &= fread(s_ov[k].dead, sizeof(int), 256, f) == 256;
        if (!ok) return 0;
    }
    return 1;
}

int rules_pending_exit(int *map, int *set) {
    if (s_exit_map < 0) return 0;
    *map = s_exit_map == 0 ? s_prev_map : s_exit_map;
    *set = s_exit_set;
    return *map > 0;
}

/* ------------------------------------------------------------------ chains */
static void fire(int ei);

static float eye_dist(int ei) {
    const ent_t *e = &g_map->ent[ei];
    float x = (float)e->x, y = (float)-e->y, z = (float)-e->z;
    if (s_e[ei].inst >= 0) { const inst_t *in = &g_inst[s_e[ei].inst]; x = in->x; y = in->y; z = in->z; }
    return sqrtf((g_cam.x - x) * (g_cam.x - x) + (g_cam.y - y) * (g_cam.y - y) + (g_cam.z - z) * (g_cam.z - z));
}

/* ObjFlipLink: from start (included), bit 0 toggled (a gate stays live), the cue of each record that goes up; the
 * walk stops after an actor */
static void flip(int start) {
    static int visited[512];
    int visited_n = 0, cur = start;
    while (cur >= 0 && cur < s_ne && visited_n < 512) {
        int k, a, s;
        for (k = 0; k < visited_n; k++) if (visited[k] == cur) return;
        visited[visited_n++] = cur;
        a = s_e[cur].act;
        s = s_e[cur].state ^ 1;
        if (a == 0xEF) s |= 1;
        s_e[cur].state = s;
        if (s & 1) fire(cur);
        if (g_map->ent[cur].variant == 1 && (g_map->ent[cur].flags & 0x40)) break;
        cur = g_map->ent[cur].next;
    }
}

static void objective_take(int n) {
    if (g_mission.counter > 0) g_mission.counter--;
    if (n >= 0 && n < 5 && g_mission.used[n] < g_mission.nsec[n]) {
        const char *t = g_mission.sec[n][g_mission.used[n]++];
        if (strlen(t) > 2) msg_box(t); else sound_play(0x51, NULL);
    }
}

static void hint(int n) {
    int sec = 5 + n;
    if (sec < 15 && g_mission.nsec[sec] > 0) msg_box(g_mission.sec[sec][0]);
}

/* a record's one-shot cue as it goes up */
static void fire(int ei) {
    erun_t *r = &s_e[ei];
    int a = r->act, kind = act_kind(a, g_map->ent[ei].variant);
    switch (kind) {
    case K_HINT: hint(a - 0x1C); r->act = 0xFF; r->state &= ~1; break;
    case K_OBJECTIVE: objective_take(a - 0x26); r->act = 0xFF; r->state &= ~1; break;
    case K_FAIL: g_mission.failed = 1; r->act = 0xFF; break;
    case K_SOUND: sound_play(SOUND_CUE[a - 0xDB], NULL); r->state &= ~1; break;
    case K_VOICE: r->state &= ~1; break;
    case K_EXIT: {
        const ent_t *e = &g_map->ent[ei];
        s_exit_map = e->p2; s_exit_set = e->p4;
        r->state &= ~1;
        break;
    }
    case K_DEMOLISH: {
        int hp = r->hp > 0 ? r->hp : 1;
        r->hp = hp;
        r->state &= ~1;
        if (r->inst >= 0) rules_obj_hit(r->inst, (float)hp + 1.f, 0);
        break;
    }
    case K_LIGHT: case K_INERT: case K_DESTRUCT: case K_SPAWN: r->state &= ~1; break;
    default: break;   /* movers, relays, loops and pickups run while enabled */
    }
}

/* ------------------------------------------------------------------ destruction (FUN_00124293) */
static void destroy(int ei) {
    erun_t *r = &s_e[ei];
    const ent_t *e = &g_map->ent[ei];
    const destruct_rec_t *d;
    float x, y, z;
    int k;
    if (r->inst < 0) return;
    x = g_inst[r->inst].x; y = g_inst[r->inst].y; z = g_inst[r->inst].z;
    if (g_inst[r->inst].m) y += (g_inst[r->inst].m->maxy + g_inst[r->inst].m->miny) * 0.5f;
    g_inst[r->inst].hidden = 1;
    r->spent = 1;
    d = e->dtype >= 0 && e->dtype < T_NDESTRUCT ? &T_DESTRUCT[e->dtype] : &T_DESTRUCT[0];
    for (k = 0; k < 4; k++) if (d->effects[k] > 0) {
        float sp = (float)d->spread * 0.25f;
        fx_spawn(d->effects[k], x + (rnd() % 200 - 100) / 100.f * sp, y + (rnd() % 100) / 100.f * sp * 0.5f, z + (rnd() % 200 - 100) / 100.f * sp, 2.f);
    }
    if (d->sound == -2) sound_play(33 + (rnd() & 3), (float[3]){ x, y, z });
    else if (d->sound >= 0) sound_play(d->sound, (float[3]){ x, y, z });
    if (e->blast > 0) blast(x, y, z, (float)e->blast, 0);
    if (d->drop_list >= 0 && d->drop_list < 10 && T_DROPS[d->drop_list].n > 0) {
        int sp = T_DROPS[d->drop_list].sprites[rnd() % T_DROPS[d->drop_list].n];
        if (sp > 0) {
            tex_t *t = tex_get(sp >> 7, sp & 0x7F);
            const item_t *it = item_for(sp);
            float base = g_wld ? wld_height(g_wld, x, z) : (float)-e->y;
            int found, walk, own; float f = world_floor(x, z, y - 400.f, y, &found, &walk, &own);
            if (found) base = f;
            if (t) add_sprite(t, x, base + (t->sprite ? t->fh[0] : t->h) * (it ? 0.5f : 1.f), z, it ? 1.f : 2.f, -1, it ? sp : 0);
        }
    }
}

/* ObjHit (v1.01 0x139819): bit 1 walks the chain on every hit, bit 2 once when the points run out; the points drain
 * whatever the bits; at zero the record leaves the world and is destroyed */
void rules_obj_hit(int inst, float dmg, int from_enemy) {
    int ei, st, hashp, depleted; erun_t *r;
    (void)from_enemy;
    if (inst < 0 || inst >= g_ninst || !s_e) return;
    ei = g_inst[inst].ent;
    if (ei < 0 || ei >= s_ne) return;
    r = &s_e[ei];
    if (r->spent) return;
    st = r->state;
    hashp = g_map->ent[ei].hp > 0;
    depleted = hashp && r->hp - dmg <= 0;
    if ((st & 2) || ((st & 4) && depleted)) flip(ei);
    if (hashp) {
        r->hp -= (int)ceilf(dmg);
        if (depleted) destroy(ei);
    }
}

void rules_blast(float x, float y, float z, float s, float R) {
    int i;
    if (!s_e) return;
    for (i = 0; i < g_ninst; i++) {
        inst_t *in = &g_inst[i];
        float d, dmg;
        int ei = in->ent;
        if (in->hidden || ei < 0 || ei >= s_ne || s_e[ei].spent || g_map->ent[ei].hp <= 0 || !in->m) continue;
        d = sqrtf((in->x - x) * (in->x - x) + (in->y - y) * (in->y - y) + (in->z - z) * (in->z - z)) - in->m->rad * 0.5f;
        if (d < 0) d = 0;
        dmg = s * (R - d + 40.f) / R;
        if (dmg < s * 0.5f) continue;
        rules_obj_hit(i, dmg, 0);
    }
}

/* a robot's own act when it dies (state 0x04): hints print, objectives count, 0x2B fails */
void rules_enemy_died(int ent) {
    int a = g_map->ent[ent].p4;
    if (a >= 0x26 && a <= 0x2A) objective_take(a - 0x26);
    else if (a >= 0x1C && a <= 0x25) hint(a - 0x1C);
    else if (a == 0x2B) g_mission.failed = 1;
}

/* ------------------------------------------------------------------ movers */
static void mover_tick(int ei, float dt) {
    erun_t *r = &s_e[ei];
    const mover_def_t *md = &s_mover[r->act];
    int limit = md->p6, axis = md->p4 < 0 ? 0 : md->p4 > 2 ? 2 : md->p4;
    float sign = (r->act & 1) ? 1.f : -1.f, span, speed, step;
    if (limit >= 0x8000) limit -= 0x10000;
    if (md->fam != M_ROT && md->fam != M_SLIDE && limit < 0) sign = -sign;
    span = (float)abs(limit);
    if (md->fam == M_JUMP) {
        float d = (float)limit;
        /* DOS axes: x east, y down, z north: the world's (x, -y, -z) */
        if (axis == 0) r->off[0] += d; else if (axis == 1) r->off[1] -= d; else r->off[2] -= d;
        ent_pose(ei);
        r->state &= ~1;
        return;
    }
    if (md->fam == M_ROT && limit == 0) { r->ang[axis] += 153.f * dt; ent_pose(ei); return; }   /* a rotator: never stops */
    if (md->fam == M_ROT) { r->ang[axis] += 1024.f; ent_pose(ei); r->state &= ~1; return; }      /* a half turn: instant */
    if (span == 0) { r->act ^= 1; r->state &= ~1; return; }   /* zero slides flip their parity and never move */
    if (md->fam == M_SLIDE5F) { speed = sqrtf(392.f * span / 2.f); axis = 1; }
    else if (md->fam == M_SLIDE) speed = span >= 2048.f ? 140.f : 70.f;
    else speed = 512.f;
    step = speed * dt;
    if (r->prog + step >= span) { step = span - r->prog; r->prog = span; }
    else r->prog += step;
    if (md->fam == M_SWING) r->ang[axis] += sign * step;
    else { float d = sign * step; if (axis == 0) r->off[0] += d; else if (axis == 1) r->off[1] -= d; else r->off[2] -= d; }
    ent_pose(ei);
    if (r->prog >= span) { r->prog = 0; r->act ^= 1; r->state &= ~1; }
}

/* ------------------------------------------------------------------ path vehicles (state 11, 0x127400) */
static struct { int target, started; float speed, tspd; } s_pv[384];

void rules_reset_paths(void) { memset(s_pv, 0, sizeof s_pv); }

void rules_path_vehicle(int actor, float dt) {
    float x, y, z, yaw, tx, ty, tz, dx, dy, dz, d; int ent, t;
    if (actor < 0 || actor >= 384 || !s_e) return;
    actor_get(actor, &x, &y, &z, &yaw, &ent);
    if (ent < 0) return;
    if (!s_pv[actor].started) { s_pv[actor].started = 1; s_pv[actor].target = g_map->ent[ent].next; s_pv[actor].speed = 0; }
    t = s_pv[actor].target;
    if (t < 0 || t >= s_ne) return;
    tx = (float)g_map->ent[t].x; ty = (float)-g_map->ent[t].y + 16.f; tz = (float)-g_map->ent[t].z;
    dx = tx - x; dy = ty - y; dz = tz - z; d = sqrtf(dx * dx + dy * dy + dz * dz);
    s_pv[actor].tspd = (s_e[t].state & 1) ? (d * 80.f + 128.f) / 256.f : 0;
    if (d <= 80.f && (s_e[t].state & 1)) {
        int nx = g_map->ent[t].next;
        if (nx >= 0 && g_map->ent[nx].variant == 3 && g_map->ent[nx].marker >= 0 && (s_e[nx].state & 1)) {
            s_pv[actor].target = g_map->ent[nx].marker == 105 ? g_map->ent[ent].next : nx;
        } else {
            if (nx >= 0) flip(nx);
            g_map->ent[t].next = -1;
            s_pv[actor].tspd = 0;
        }
    }
    {
        float sp = s_pv[actor].speed, ts = s_pv[actor].tspd, a = 160.f * dt;
        sp = sp < ts ? (sp + a > ts ? ts : sp + a) : (sp - a < ts ? ts : sp - a);
        s_pv[actor].speed = sp;
        if (d > 1.f && sp > 0) {
            float st = sp * dt > d ? d : sp * dt, want = atan2f(-dx, -dz), dd = want - yaw, turn = 128.f / 2048.f * 2.f * (float)M_PI * dt;
            x += dx / d * st; y += dy / d * st; z += dz / d * st;
            while (dd > (float)M_PI) dd -= 2.f * (float)M_PI;
            while (dd < -(float)M_PI) dd += 2.f * (float)M_PI;
            yaw += dd > turn ? turn : dd < -turn ? -turn : dd;
            actor_set(actor, x, y, z, yaw);
        }
    }
}

/* ------------------------------------------------------------------ pickups */
static void collect(int si) {
    spr_t *s = &s_spr[si];
    const item_t *it = item_for(s->item);
    if (!it) return;
    if (it->pool >= 0) { g_pl.pool[it->pool] += it->amount; if (g_pl.pool[it->pool] > T_POOLS[it->pool].max) g_pl.pool[it->pool] = T_POOLS[it->pool].max; }
    if (it->heal) { g_pl.health += 1000.f * it->heal / 100.f; if (g_pl.health > 1000.f) g_pl.health = 1000.f; }
    if (it->armour) { g_pl.armour += it->armour / 65536.f; if (g_pl.armour > 1.f) g_pl.armour = 1.f; }
    if (it->weapon >= 0) { g_pl.owned[it->weapon] = 1; if (it->weapon != g_pl.primary) weapon_note_last(g_pl.primary); g_pl.primary = it->weapon; }
    msg_status(it->msg);
    sound_play(179, NULL);
    s->hidden = 1;
    if (s->ent >= 0) { s_e[s->ent].state &= ~1; s_e[s->ent].act = 0; }
}

/* ------------------------------------------------------------------ the tick */
/* gates the walk-up rule opened in this approach (auto-open, below): the use key leaves those alone, so a press
 * out of habit does not shut the gate again */
static unsigned char *latched; static int nlatched;
/* a gate whose chain ends in a way out of the map (a door to the next map, the jeep gate): never opened by
 * walking up, the player decides that with the use key */
static int leads_out(int i) {
    int n = 0;
    while (i >= 0 && i < s_ne && n++ < 32) {
        if (act_kind(g_map->ent[i].act, g_map->ent[i].variant) == K_EXIT || act_kind(s_e[i].act, g_map->ent[i].variant) == K_EXIT) return 1;
        i = g_map->ent[i].next;
    }
    return 0;
}
void rules_tick(const input_t *in, float dt, int floor_owner) {
    int i;
    if (!s_e) return;
    msg_tick(dt);
    if (s_exit_latched) {
        float d = sqrtf((g_cam.x - s_exit_latch_x) * (g_cam.x - s_exit_latch_x) + (g_cam.z - s_exit_latch_z) * (g_cam.z - s_exit_latch_z));
        if (d > 120.f) s_exit_latched = 0;
    }
    /* the walk-on pad under the feet (FUN_00139d5e) */
    if (floor_owner >= 0 && floor_owner < g_ninst) {
        int ei = g_inst[floor_owner].ent;
        if (ei >= 0 && ei < s_ne && (s_e[ei].state & 0x10)) { s_e[ei].state &= ~0x10; flip(ei); }
    }
    /* the use key: a gate within 60 of the eye (DOS, with the 26-unit body pad), or the wall button under the
     * crosshair within 600 (the C# port's rule) */
    /* QOL.txt "Auto-open doors": a closed gate opens when the player walks up to it, once for each approach
     * (the eye within the use key's reach; again after stepping 200 away). XN_AUTO_OPEN=0 turns it off.
     * xn_qol.py, 2026-12-15 */
    {
        static int on = -1;
        if (on < 0) { const char *e = getenv("XN_AUTO_OPEN"); on = !(e && e[0] == '0'); }
        if (nlatched != s_ne) { free(latched); latched = (unsigned char *)calloc(s_ne > 0 ? s_ne : 1, 1); nlatched = s_ne; }
        if (on && latched && !in->use && g_pl.health > 0) {
            for (i = 0; i < s_ne; i++) {
                float d;
                if (s_e[i].act != 0xEF || s_e[i].spent) continue;
                d = eye_dist(i);
                if (d > 200.f) { latched[i] = 0; continue; }
                if (latched[i] || d > 60.f + 26.f || (s_e[i].state & 6) != 0) continue;
                /* QOL.txt "Point-of-no-return warnings" (2026-12-16): a gate that leads out of the map says so, once
                 * for each approach, and stays shut until the use key */
                if (leads_out(i)) { latched[i] = 1; msg_status("THIS WAY LEAVES THE AREA - USE OPENS IT"); continue; }
                latched[i] = 2;   /* 2: opened by walking up */
                if (getenv("XN_MSGLOG")) { char t[48]; snprintf(t, sizeof t, "auto-open gate %d", i); fputs("status: ", stderr); fputs(t, stderr); fputc(10, stderr); }
                flip(i);
                if (g_map->ent[i].variant == 1 && (s_e[i].state & 8)) { s_e[i].ang[1] += 1024.f; ent_pose(i); s_e[i].state |= 1; }
            }
        }
    }
    if (in->use) {
        int best = -1, aimed = -1; float bd = 1e9f;
        {
            float sy = sinf(g_cam.yaw), cy = cosf(g_cam.yaw), sp = sinf(g_cam.pitch), cp = cosf(g_cam.pitch);
            float a[3] = { g_cam.x, g_cam.y, g_cam.z }, b[3] = { g_cam.x - sy * cp * 600.f, g_cam.y + sp * 600.f, g_cam.z - cy * cp * 600.f };
            int own; if (world_ray(a, b, &own, NULL) >= 0) aimed = own;
        }
        for (i = 0; i < s_ne; i++) {
            float d; int st;
            if (s_e[i].act != 0xEF || s_e[i].spent) continue;
            if (latched && i < nlatched && latched[i] == 2) continue;
            st = s_e[i].state & 6;
            if (st != 0 && st != 6) continue;
            d = eye_dist(i);
            if ((d <= 60.f + 26.f || (aimed >= 0 && s_e[i].inst == aimed)) && d < bd) { bd = d; best = i; }
        }
        if (best >= 0) {
            flip(best);
            if (g_map->ent[best].variant == 1 && (s_e[best].state & 8)) { s_e[best].ang[1] += 1024.f; ent_pose(best); s_e[best].state |= 1; }
        }
    }
    for (i = 0; i < s_ne; i++) {
        erun_t *r = &s_e[i];
        int a = r->act, kind;
        if (a == 0 || a >= 0xFE || r->spent) continue;
        kind = act_kind(a, g_map->ent[i].variant);
        if (kind == K_PROX) {   /* no state check; the eye within 256 / 1024, then the one-shot clear */
            if (eye_dist(i) <= (a == 0xF1 ? 256.f : 1024.f)) { flip(i); r->act = 0xFF; }
            continue;
        }
        if (!(r->state & 1)) continue;
        switch (kind) {
        case K_MOVER: mover_tick(i, dt); break;
        case K_RELAY:
            if (g_mission.counter == 1) { r->state &= ~1; r->act = 0xFF; if (g_map->ent[i].next >= 0) flip(g_map->ent[i].next); }
            break;
        case K_EXIT: if (!s_exit_latched || g_map->ent[i].variant != 3) fire(i); break;
        default: break;
        }
    }
    /* the pickups: the eye within 80 across, 160 up and down */
    for (i = 0; i < s_nspr; i++) {
        spr_t *s = &s_spr[i];
        float dx, dz, dy;
        if (s->hidden || !s->item) continue;
        dx = g_cam.x - s->x; dz = g_cam.z - s->z; dy = (g_cam.y - 40.f) - s->y;
        if (dx * dx + dz * dz <= 80.f * 80.f && fabsf(dy) <= 160.f && g_pl.health > 0) collect(i);
    }
    /* the end of the mission: the counter at 0 and the last line typed out, then 0x68 ticks of 70 Hz */
    if (g_mission.start_map && g_mission.counter == 0 && !g_mission.won && !g_mission.failed && !msg_typing()) {
        g_mission.done_t += dt;
        if (g_mission.done_t > 0x68 / 70.f) g_mission.won = 1;
    }
}

void rules_draw(void) {
    int i;
    for (i = 0; i < s_nspr; i++) if (!s_spr[i].hidden) r_sprite(s_spr[i].t, 0, s_spr[i].x, s_spr[i].y, s_spr[i].z, s_spr[i].scale);
}

/* development: the gates, exits, triggers, objectives and movers */
void rules_dump(void) {
    int i;
    for (i = 0; i < s_ne; i++) {
        const ent_t *e = &g_map->ent[i];
        int k = act_kind(s_e[i].act, e->variant);
        if (k != K_GATE && k != K_EXIT && k != K_PROX && k != K_OBJECTIVE && k != K_MOVER && k != K_HINT) continue;
        fprintf(stderr, "  ent %4d v%d act %02x state %02x next %4d at (%6d %5d %6d) dist %5.0f%s",
                i, e->variant, s_e[i].act, s_e[i].state, e->next, e->x, -e->y, e->z, eye_dist(i), k == K_EXIT ? " EXIT" : "");
        if (k == K_EXIT) fprintf(stderr, " -> MAP.%03d set %d", e->p2, e->p4);
        fprintf(stderr, "\n");
    }
}

/* development: the pickups still lying about */
void rules_dump_pickups(void) {
    int i;
    for (i = 0; i < s_nspr; i++) if (s_spr[i].item && !s_spr[i].hidden) {
        const item_t *it = item_for(s_spr[i].item);
        fprintf(stderr, "  pickup %4d %-18s at (%6.0f %5.0f %6.0f)\n", i, it ? it->msg : "?", s_spr[i].x, s_spr[i].y, -s_spr[i].z);
    }
}

/* development: which entities link to `target`, and their chain from each */
void rules_who_links(int target) {
    int i;
    for (i = 0; i < s_ne; i++) if (g_map->ent[i].next == target)
        fprintf(stderr, "  ent %4d v%d act %02x state %02x -> %d  at (%d %d %d)\n", i, g_map->ent[i].variant, s_e[i].act, s_e[i].state, target,
                g_map->ent[i].x, -g_map->ent[i].y, g_map->ent[i].z);
}
