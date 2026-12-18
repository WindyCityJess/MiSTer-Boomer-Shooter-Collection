/* xnengine: The Terminator: SkyNET and Future Shock (Bethesda, 1995/1996) in C for the MiSTer hybrid cores
 * (WindyCityJess, written with AI assistance, started 2026-12-06). The formats and the rules follow
 * nautilusbits/skynet-sdl (MIT) and its docs/ (formats/, game-logic/), and nautilusbits/skynet-godot (GPL-3.0).
 *
 * World frame: the C# port's Y-up frame, (x, -y, -z) of the DOS axes: X east, Y up, Z south. Meshes are 1/256 of a
 * world unit on disk; heights and entity positions are world units. */
#ifndef XN_H
#define XN_H
#include <stdint.h>
#include <stdio.h>

#define SCR_W 320
#define SCR_H 200

/* ---------------------------------------------------------------- data.c */
enum { GAME_SKYNET = 0, GAME_FSHOCK = 1 };

typedef struct {
    char name[14];
    uint8_t flags;
    uint32_t size, offset;
} bsa_entry;

typedef struct {
    FILE *f;
    int n;
    bsa_entry *e;
    uint8_t key[21];
    int haskey;
} bsa_t;

int bsa_open(bsa_t *a, const char *path, int keyvariant);   /* keyvariant: 0 fsdemo, 1 fsfull, 2 skynet */
uint8_t *bsa_read(bsa_t *a, const char *name, uint32_t *size);
void bsa_close(bsa_t *a);

extern char g_datadir[512];
extern int g_game;
uint8_t *file_read(const char *name, uint32_t *size);       /* a loose file in the game's data folder */
uint8_t *archive_read(const char *archive, const char *name, uint32_t *size);

typedef struct {
    int w, h, frames, pow2, wmask, hmask;
    int sprite;          /* layout B: index 0 transparent */
    uint8_t colour;      /* the record's flat colour */
    uint8_t **px;        /* frames x (w * h), row-major */
    int *fw, *fh;        /* per-frame size for sprites */
} tex_t;

tex_t *tex_get(int bank, int record);                     /* cached; NULL when missing */

extern uint32_t g_pal[256];                               /* 0x00RRGGBB */
extern uint8_t g_haze[64][256];                           /* row 63 full brightness, row 0 all index 31 */
int load_palette(void);

typedef struct {
    int n;          /* vertices */
    int first;      /* into mesh idx / uv */
    uint16_t type;  /* bank << 7 | record; <= 0xFF a flat colour */
    float nx, ny, nz;
} face_t;

typedef struct {
    int nv, nf, nidx;
    float *v;       /* nv * 3, world units, Y up */
    face_t *f;
    int *idx;
    float *uv;      /* nidx * 2, texels */
    float rad;      /* bounding radius about the origin (frame 0) */
    int nframes;    /* animation frames */
    float *fv;      /* nframes * nv * 3 */
    float minx, miny, minz, maxx, maxy, maxz;
} mesh_t;

mesh_t *mesh_get(const char *name);                       /* NAME.3D from MDMDOBJS.BSA or MDMDENMS.BSA; cached */

typedef struct {
    int variant;           /* 1 mesh, 2 light, 3 sprite/marker */
    int flags;
    int x, y, z;           /* DOS */
    int pitch, yaw, roll;  /* variant 1 */
    int name;              /* variant 1 name index */
    int sprite;            /* variant 3 */
    int p2, p4, state, act;/* variant 3 sub +2, +4, +5, +10; variant 1/2 state and act too */
    int marker;            /* -1 or the marker type */
    uint32_t off;          /* the block's file offset */
    int next;              /* the next entity of its action chain (index), -1 none */
    int hp, dtype, blast, contact, haslink;   /* variant 1: hit points, the link record's destruction type, blast, contact */
    int light, gate;       /* variant 2: intensity, enable gate */
} ent_t;

typedef struct {
    int gw, gh, outdoor, nent, nnames;
    ent_t *ent;
    char (*names)[9];
} map_t;

map_t *map_load(int number);
void map_free(map_t *m);

typedef struct {
    uint8_t l[4][256 * 256];
} wld_t;

wld_t *wld_load(int number);
extern const int HEIGHT_CURVE[128];
float wld_height(const wld_t *w, float wx, float wz);     /* the drawn ground at world x, z (Y up) */

/* ---------------------------------------------------------------- world.c */
typedef struct {
    mesh_t *m;
    float R[9];
    float x, y, z;
    float *wv;           /* world vertices */
    float *fn;           /* per face: world normal xyz, plane d */
    float *fb;           /* per face: x/z box (minx, minz, maxx, maxz) */
    float cx, cy, cz, rad;
    int ent;             /* the MAP entity */
    int movable, hidden, nocollide;
} inst_t;

extern inst_t *g_inst;
extern int g_ninst;
extern wld_t *g_wld;
void inst_pose(inst_t *in);
void world_build(void);
void world_free(void);
float world_floor(float x, float z, float lo, float hi, int *found, int *walk, int *owner);
int world_push(float *x, float feet, float *z, float r, const float *h, int nh, int *hit_owner);
float world_ray(const float a[3], const float b[3], int *owner, int *face);

/* ---------------------------------------------------------------- render.c */
typedef struct {
    float x, y, z;       /* eye, world */
    float yaw, pitch;    /* radians; yaw 0 looks along -Z (north), positive turns left */
} camera_t;

extern uint8_t g_fb[SCR_W * SCR_H];
extern float g_far, g_cue;

void r_init(void);
extern int g_fov;              /* the vertical field of view, degrees (xn_fov.py) */
void r_set_fov(int degrees);
extern int g_wide;             /* 1: the view drawn for a stretched 16:9 screen (xn_wide.py) */
void r_set_wide(int on);
extern int g_rewinds;   /* rewinds done (xn_rewind.py) */
extern int g_aim_assist, g_aim_assists;   /* the aim assist and its count of turned shots (xn_aim.py) */
void r_begin(const camera_t *c, int sky_index);
void r_terrain(const wld_t *w);
void r_mesh(const mesh_t *m, const float rot[9], float px, float py, float pz);
void r_mesh_frame(const mesh_t *m, int frame, const float rot[9], float px, float py, float pz);
void r_sprite(const tex_t *t, int frame, float x, float y, float z, float scale);
void r_stars(void);
extern int r_stat_tris, r_stat_px;

/* ---------------------------------------------------------------- game.c */
typedef struct {
    float fwd, strafe, turn, look;   /* -1..1 */
    float steer, aim;                /* a vehicle's wheel (left stick and d-pad), its turret (right stick) */
    int run, jump, fire, use, crouch, throw_;
    int next_weapon, prev_weapon, next_thrown;   /* edges */
    int last_weapon;                             /* edge: back to the gun held before (Y and L2 together) */
    int menu, up, down, left, right, ok, back;   /* edges, for the menus */
    int quick_save, quick_load;                  /* edges: L4 / R4 (xn_quicksave.py) */
    int map;                                     /* edge: the automap on / off (xn_automap.py) */
} input_t;

int game_init(const char *datadir, int game, int map);
void game_tick(const input_t *in, float dt);
void game_draw(void);
extern int g_bind[8];   /* the action (0 nothing, 1 fire, 2 open, 3 jump, 4 crouch, 5 weapon, 6 throw, 7 previous weapon) of the pad's R, B, A, L, Y, X, L2, R2 (xn_controls.py) */
extern int g_invert_look, g_dead_zone;   /* the Options page: look inverted, the sticks' dead zone in percent (xn_invert_deadzone.py) */
extern int g_crosshair;   /* the crosshair is drawn (xn_opts2.py) */
extern int g_automap;   /* the automap is shown (xn_automap.py) */
const char *game_status(void);
extern camera_t g_cam;
/* the pad's rumble (main_mister.c; a no-op on the PC): strong / weak motor 0..255 for sec seconds (2026-12-14) */
void xn_rumble(int strong, int weak, float sec);
extern map_t *g_map;
extern int g_mapnum;

/* ---------------------------------------------------------------- hud.c */
typedef struct { int x, y, w, h; uint8_t *px; } img_t;
typedef struct { int x, y, w, h, frames; uint8_t **px; } cfa_t;
typedef struct {
    int panel, crosshair;
    int gun, gun_visible, gun_x, gun_frame, gun_dip, count, thrown, thrown_count, vehicle;
    float health, armour, bearing;
    char msg[4][48];
} hud_t;
img_t *img_get(const char *name);
cfa_t *cfa_get(const char *name);
int font_height(int f);
int text_width(int f, const char *s);
void draw_text(int f, int x, int y, int colour, const char *s);
void blit(const uint8_t *px, int w, int h, int x, int y, int trans);
void blit_part(const img_t *im, int sx0, int sw, int x, int y, int trans);
void fill_rect(int x, int y, int w, int h, int c);
void hud_draw(const hud_t *h);

/* ---------------------------------------------------------------- weapons.c */
typedef struct {
    float health;        /* 0..1000 */
    float armour;        /* 0..1 */
    int pool[13], owned[26];
    int primary, thrown, mode;      /* mode 0 on foot, 4 jeep, 8 HK */
    int vmode;                      /* the mission's vehicle (on its start map) */
    float cool, cool2, anim_t, dip_t;
    int gun_visible, god, god_ammo, dead;
    float hull, hurt_t;
} player_t;
extern player_t g_pl;
void weapons_new_game(void);
void weapons_reset_level(void);
void weapons_tick(const input_t *in, float dt);
void weapons_draw(void);
void weapons_hud(hud_t *h);
int weapon_count(int rec);
void shoot(int rec, const float o[3], const float d[3], int from_enemy);
void fx_spawn(int sprite, float x, float y, float z, float scale);
void blast(float x, float y, float z, float s, int from_enemy);

/* ---------------------------------------------------------------- actors.c (robots, props that take damage) */
extern int g_difficulty;
void actors_reset(void);
void actors_spawn(const map_t *m);
void actors_tick(float dt);
void actors_draw(void);
void actors_push(float *x, float feet, float *z, float dt);
int actors_count_alive(void);
int actors_n(void);
int actor_root_alive(int i);
void actor_get(int i, float *x, float *y, float *z, float *yaw, int *ent);
void actor_set(int i, float x, float y, float z, float yaw);
void actor_hide(int i, int on);
void enemy_shoot(int ammo, float speed, const float o[3], const float d[3]);
void actors_blast(float x, float y, float z, float s, float R, int from_enemy);
int actors_ray(const float a[3], const float b[3], float *t);
void actor_damage(int actor, float dmg, int from_enemy);
void actor_hit(int inst, float dmg, int from_enemy);
void player_damage(float dmg, int direct);
/* QOL.txt damage direction (xn_hitdir.py, 2026-12-15): where the next player_damage() comes from (the attacker,
 * the shot, the blast), and the marker it leaves: the angle from straight ahead (radians, positive to the right)
 * and the seconds it still shows */
void player_hit_from(float x, float z);
extern float g_hit_angle, g_hit_t;

/* ---------------------------------------------------------------- rules.c (the map's objects: doors, switches, exits) */
#define MAX_ENTRIES 16
typedef struct {
    int start_map, counter, failed, won;
    float done_t;
    char *sec[16][MAX_ENTRIES];   /* [M1]..[M5] = 0..4, [G1]..[G9] = 5..13, [EN] = 15 */
    int nsec[16], used[16];
    char objectives[512];
} mission_t;
extern mission_t g_mission;
void mission_begin(int start_map);
/* the quick save's part of the rules (xn_quicksave.py): the mission's progress and every visited map's kept state */
int rules_quick_write(void *file);
int rules_quick_read(void *file);
void rules_new_mission(void);
void rules_level_start(int mapnum);
void rules_level_end(int mapnum);
void rules_tick(const input_t *in, float dt, int floor_owner);
void rules_draw(void);
void rules_reset_paths(void);
int rules_pending_exit(int *map, int *set);
int rules_is_mover_act(int act);
void rules_dump(void);
void msg_box(const char *text);
const char *msg_last(int back);   /* the box's messages again, 0 the newest (xn_msghist.py) */
void msg_status(const char *text);
void msg_hud(hud_t *h);
void msg_draw_status(void);
void msg_clear(void);
int msg_typing(void);
void rules_obj_hit(int inst, float dmg, int from_enemy);
void rules_blast(float x, float y, float z, float s, float R);
void rules_enemy_died(int ent);
void rules_path_vehicle(int actor, float dt);

/* ---------------------------------------------------------------- sound.c */
void sound_play(int id, const float *pos);
void sound_fill(uint32_t *out, int frames);
void music_play(const char *name);
void music_stop(void);
void music_for_map(const map_t *m);
extern float g_sfx_volume, g_music_volume;
void sound_set_music_volume(float v);   /* 0..1, at once (the Options page) */
extern int g_stat_kills;                /* robots the player destroyed in this mission */
void weapon_last(void);                 /* swap to the gun held before the current one */
void weapon_note_last(int gun);         /* the gun that was held, when something else changes it */
extern int g_last_swaps;
extern void (*g_midi_out)(int ahead, int status, int d1, int d2);
extern void (*g_midi_reset)(int ahead);

/* ---------------------------------------------------------------- vehicles.c */
void vehicles_level(const map_t *m);
int border_ok(float x, float z);
void vehicles_enter(int mode, float x, float feet, float z, float yaw);
void vehicles_tick(const input_t *in, float dt);
void vehicles_draw(void);
int vehicles_mode(void);
void vehicles_leave(void);
void vehicles_pos(float *x, float *feet, float *z);

/* ---------------------------------------------------------------- front.c */
extern int g_pal_dirty;
int front_init(const char *datadir, int game, int map);
void front_tick(const input_t *in, float dt);
void front_draw(void);
int front_quit(void);
int front_playing(void);

#endif
