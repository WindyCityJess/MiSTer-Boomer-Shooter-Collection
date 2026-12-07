/* SKYNET.EXE v1.01's robot tables (generated into enemies_tab.c by tools/gen_enemies.py) */
#ifndef XN_ENEMIES_TAB_H
#define XN_ENEMIES_TAB_H
typedef struct { int mx, my, mz, ammo, speed, rate, range, gate; } enemy_fire_t;
typedef struct {
    const char *model;
    int state, hp, speed, near_, turn, axis, amin, amax, range, altitude, vaccel, avoid, fwdspeed, shape_h, engine;
    int has_fire; enemy_fire_t fire; int script;
    int nevents; struct { int frame, sound; } events[10];
    int ndeath; struct { int type, x, y, z; } death[12]; int death_kind;
    int nseg; struct { int type, x, y, z, pitch, yaw, roll; } seg[3];
    int params[36];
} enemy_type_t;
enum { OP_END = 0, OP_IF, OP_GOTO, OP_WAIT, OP_ANIM, OP_SOUND, OP_SET, OP_ADD, OP_SETFN };
enum { PR_NONE = 0, PR_SEE, PR_DIST, PR_BEARING, PR_BEARABS, PR_RANDOM, PR_ANGLE, PR_ANIMFLAGS, PR_FLAGS };
enum { CMP_NONE = 0, CMP_LE, CMP_LT, CMP_GT, CMP_EQ0, CMP_NE0 };
typedef struct { int va, kind, a, b, c, pred, cmp, target, anim; } ais_op_t;
typedef struct { int va, fps, flags, count; struct { int frame, flags; } fr[16]; } ais_anim_t;
extern const enemy_type_t T_ENEMY[];
extern const int T_NENEMY;
extern const ais_op_t T_AIS_OPS[];
extern const int T_NAIS_OPS;
extern const ais_anim_t T_AIS_ANIMS[];
extern const int T_NAIS_ANIMS;
#endif
