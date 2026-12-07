/* SKYNET.EXE v1.01's tables (generated into tables.c by tools/gen_tables.py) */
#ifndef XN_TABLES_H
#define XN_TABLES_H
typedef struct { int viewx, ammo, speed, lift, rate, mx, my, mz, fire_sound, pool, cost, select_sound, dry_sound, flags; } weapon_rec_t;
typedef struct { int family; const char *model; int look, effect, damage, size, life, fire_sound, impact_sound, reach, flags, pieces, piece_type; } ammo_rec_t;
typedef struct { int initial, max; } pool_rec_t;
enum { AMMO_HITSCAN = 0, AMMO_GRAVITY = 1, AMMO_BOLT = 2 };
extern const weapon_rec_t T_WEAPONS[26];
extern const ammo_rec_t T_AMMO[];
extern const pool_rec_t T_POOLS[13];
extern const int T_START_SKYNET[], T_START_FSHOCK[];
typedef struct { int effects[4], spread, drop_list, sound; } destruct_rec_t;
typedef struct { int n; int sprites[16]; } drop_list_t;
extern const destruct_rec_t T_DESTRUCT[];
extern const int T_NDESTRUCT;
extern const drop_list_t T_DROPS[10];
#endif
