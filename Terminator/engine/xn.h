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
    float rad;      /* bounding radius about the origin */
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
    int p2, p4, state, act;/* variant 3 sub +2, +4, +5, +10 */
    int marker;            /* -1 or the marker type */
    uint32_t off;          /* the block's file offset */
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
void r_begin(const camera_t *c, int sky_index);
void r_terrain(const wld_t *w);
void r_mesh(const mesh_t *m, const float rot[9], float px, float py, float pz);
void r_sprite(const tex_t *t, int frame, float x, float y, float z, float scale);
void r_stars(void);
extern int r_stat_tris, r_stat_px;

/* ---------------------------------------------------------------- game.c */
typedef struct {
    float fwd, strafe, turn, look;   /* -1..1 */
    int run, jump, fire, use, crouch;
} input_t;

int game_init(const char *datadir, int game, int map);
void game_tick(const input_t *in, float dt);
void game_draw(void);
const char *game_status(void);
extern camera_t g_cam;

#endif
