// Rock'n Shaolin on the MiSTer: the weapons (Weapons.java): the six thrown weapons, the six magic
// ones and the eight paladins' hand weapons, as tables. (WindyCityJess, written with AI assistance)
#include "lsp.h"

int cfg_crosshair = 1;
int gCamX, gCamY, gCamZ, gCamHoriz;
short gCamAng = 0, gCamSect = -1;

// The projected crosshair (WindyCityJess, written with AI assistance, 2026-12-04): where the shot would land, traced
// as the weapons aim (the angle and the pitch of the view) from the camera of the frame, projected with the
// renderer's arithmetic; the screen point in *px, *py (pixels), or nothing changed
static void projected_crosshair(int *px, int *py)
{
    int hitx, hity, hitz, dx, dy, depth, lat, xdimen, ydimen, halfx, xdsc, cosang, sinang, cvr, svr, horizpix, sx, sy, eyez;
    short hitsect, hitwall, hitspr, sect;
    if (gCamSect < 0) return;
    sect = gCamSect;
    updatesector(gCamX, gCamY, &sect);
    if (sect < 0) return;
    eyez = gCamZ;
    hitscan(gCamX, gCamY, eyez, sect, sintable[(gCamAng + 512) & 0x7FF], sintable[gCamAng & 0x7FF], 2000 * (100 - gCamHoriz),
            &hitsect, &hitwall, &hitspr, &hitx, &hity, &hitz, CLIPMASK1);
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
    *px = sx; *py = sy;
}

static int weapx, weapy, nFrameTicks;

// the weapon's tile: 1..6 thrown, 7..12 magic, 13..24 the hand weapons (13..17 and 18..24 of the paladins)
static const short nWeaponTile[27] = { 0, 1160, 1150, 1140, 1130, 1120, 1110, 1170, 1183, 1194, 1205, 1216, 1244,
    1090, 1090, 1090, 1090, 1090, 1100, 1040, 1060, 1030, 1070, 1080, 1050, 0, 0 };

int getIcon(int nWeapon)
{
    return (nWeapon > 0 && nWeapon < 13) ? 660 + nWeapon : 0;
}

// the kick of the magic weapons by animation frame (moveweapons, first part)
typedef struct { short tile; signed char impact[16]; } impact_t;
static const impact_t impacts[] = {
    { 1170, { -20, -24, -36, 20, 25, 43, 50 } },
    { 1194, { -30, -32, -12, -20, 10, 24, 35 } },
    { 1183, { -20, -24, -36, 40, 20, 64, 32 } },
    { 1205, { -42, -24, -12, 28, 24, 24, 24 } },
    { 1216, { -36, -12, -24, -24, -12, -28, 30, 64 } },
    { 1244, { -28, -20, -48, -10, -18, -11, 0, 0, 0, 0, 0, 64, 64, 64, 64 } },
};

// the attack animations: a ladder read from the top: the first threshold the time since the shot
// passed gives the frame and what happens to the shot counter
enum { OP_NONE, OP_INC, OP_DEC, OP_END9, OP_END3, OP_DECIF1, OP_SET1 };
typedef struct { short t, seq; signed char op; } step_t;
// how the shot is fired: COUNTEQ fires shoot(0) when the counter reaches N; COUNTZERO fires the
// weapon's own shot when the counter is 0, then runs the ladder
enum { K_COUNTEQ, K_COUNTZERO };
typedef struct { short tile; signed char kind, n; const step_t *steps; int nsteps; } anim_t;

static const step_t stepsA[] = { { 88, 0, OP_END9 }, { 70, 5, OP_INC }, { 56, 4, OP_INC }, { 48, 3, OP_INC }, { 32, 2, OP_INC }, { 10, 1, OP_NONE }, { -1, 0, OP_NONE } };
static const step_t stepsB[] = { { 100, 0, OP_END9 }, { 88, 6, OP_INC }, { 70, 5, OP_INC }, { 56, 4, OP_INC }, { 48, 3, OP_INC }, { 32, 2, OP_INC }, { 10, 1, OP_NONE }, { -1, 0, OP_NONE } };
static const step_t stepsC[] = { { 108, 0, OP_END9 }, { 72, 5, OP_DEC }, { 60, 4, OP_DEC }, { 48, 3, OP_DEC }, { 32, 2, OP_DEC }, { 16, 1, OP_NONE }, { -1, 0, OP_NONE } };
static const step_t steps1070[] = { { 68, 0, OP_END9 }, { 48, 3, OP_NONE }, { 32, 2, OP_INC }, { 10, 1, OP_NONE }, { -1, 0, OP_NONE } };
static const step_t steps1080[] = { { 88, 0, OP_END3 }, { 60, 4, OP_INC }, { 48, 3, OP_INC }, { 32, 2, OP_INC }, { 10, 1, OP_NONE }, { -1, 0, OP_NONE } };
static const step_t steps1030[] = { { 88, 0, OP_END3 }, { 70, 5, OP_INC }, { 56, 4, OP_INC }, { 48, 3, OP_INC }, { 32, 2, OP_INC }, { 10, 1, OP_NONE }, { -1, 0, OP_NONE } };
static const step_t steps1050[] = { { 100, 0, OP_END9 }, { 88, 5, OP_INC }, { 60, 4, OP_INC }, { 48, 3, OP_INC }, { 32, 2, OP_INC }, { 10, 1, OP_INC }, { -1, 0, OP_NONE } };
static const step_t steps1060[] = { { 88, 0, OP_END3 }, { 66, 4, OP_INC }, { 48, 3, OP_INC }, { 32, 2, OP_INC }, { 10, 1, OP_NONE }, { -1, 0, OP_NONE } };
static const step_t stepsD[] = { { 134, 0, OP_END9 }, { 110, 6, OP_DEC }, { 94, 5, OP_DEC }, { 82, 4, OP_NONE }, { 70, 3, OP_NONE }, { 32, 2, OP_NONE }, { -1, 0, OP_NONE } };
static const step_t steps1244[] = { { 240, 0, OP_END9 }, { 228, 15, OP_DEC }, { 208, 14, OP_DEC }, { 180, 13, OP_NONE }, { 160, 12, OP_NONE }, { 144, 11, OP_NONE },
    { 126, 10, OP_NONE }, { 116, 9, OP_NONE }, { 106, 8, OP_NONE }, { 96, 7, OP_NONE }, { 72, 6, OP_NONE }, { 64, 5, OP_NONE }, { 50, 4, OP_NONE }, { 36, 3, OP_NONE },
    { 24, 2, OP_NONE }, { 12, 1, OP_NONE }, { -1, 0, OP_NONE } };
static const step_t steps1216[] = { { 720, 0, OP_END9 }, { 700, 1, OP_NONE }, { 685, 2, OP_NONE }, { 660, 3, OP_NONE }, { 638, 4, OP_NONE }, { 628, 5, OP_NONE }, { 600, 6, OP_NONE },
    { 580, 5, OP_DECIF1 }, { 550, 6, OP_SET1 }, { 520, 5, OP_DECIF1 }, { 490, 6, OP_SET1 }, { 460, 5, OP_DECIF1 }, { 430, 6, OP_SET1 }, { 400, 5, OP_DECIF1 }, { 370, 6, OP_SET1 },
    { 340, 5, OP_DECIF1 }, { 310, 6, OP_SET1 }, { 280, 5, OP_DECIF1 }, { 250, 6, OP_SET1 }, { 220, 5, OP_DECIF1 }, { 190, 6, OP_SET1 }, { 160, 5, OP_DECIF1 }, { 130, 6, OP_SET1 },
    { 100, 5, OP_DECIF1 }, { 86, 4, OP_NONE }, { 70, 3, OP_NONE }, { 46, 2, OP_NONE }, { 12, 1, OP_NONE }, { -1, 0, OP_NONE } };
#define N(a) (int)(sizeof(a) / sizeof(a[0]))
static const anim_t anims[] = {
    { 1100, K_COUNTEQ, 2, stepsA, N(stepsA) }, { 1040, K_COUNTEQ, 2, stepsA, N(stepsA) },
    { 1090, K_COUNTEQ, 2, stepsB, N(stepsB) },
    { 1110, K_COUNTZERO, 0, stepsC, N(stepsC) }, { 1120, K_COUNTZERO, 0, stepsC, N(stepsC) }, { 1130, K_COUNTZERO, 0, stepsC, N(stepsC) },
    { 1140, K_COUNTZERO, 0, stepsC, N(stepsC) }, { 1150, K_COUNTZERO, 0, stepsC, N(stepsC) }, { 1160, K_COUNTZERO, 0, stepsC, N(stepsC) },
    { 1070, K_COUNTEQ, 2, steps1070, N(steps1070) }, { 1080, K_COUNTEQ, 2, steps1080, N(steps1080) }, { 1030, K_COUNTEQ, 2, steps1030, N(steps1030) },
    { 1050, K_COUNTEQ, 13, steps1050, N(steps1050) }, { 1060, K_COUNTEQ, 2, steps1060, N(steps1060) },
    { 1170, K_COUNTZERO, 0, stepsD, N(stepsD) }, { 1183, K_COUNTZERO, 0, stepsD, N(stepsD) }, { 1194, K_COUNTZERO, 0, stepsD, N(stepsD) }, { 1205, K_COUNTZERO, 0, stepsD, N(stepsD) },
    { 1244, K_COUNTZERO, 0, steps1244, N(steps1244) },
    { 1216, K_COUNTZERO, 0, steps1216, N(steps1216) },
};

static const anim_t *findanim(int tile)
{
    int i;
    for (i = 0; i < N(anims); i++) if (anims[i].tile == tile) return &anims[i];
    return NULL;
}

static void runladder(lspplayer_t *pl, const anim_t *a, int currTime)
{
    int i;
    for (i = 0; i < a->nsteps; i++) {
        const step_t *s = &a->steps[i];
        if (currTime > s->t) {
            pl->nWeaponSeq = s->seq;
            switch (s->op) {
            case OP_INC: pl->nWeaponShootCount++; break;
            case OP_DEC: pl->nWeaponShootCount--; break;
            case OP_END9: pl->nWeaponState = 0; pl->nWeaponShootCount = 9; break;
            case OP_END3: pl->nWeaponState = 0; pl->nWeaponShootCount = 3; break;
            case OP_DECIF1: if (pl->nWeaponShootCount == 1) pl->nWeaponShootCount--; break;
            case OP_SET1: pl->nWeaponShootCount = 1; break;
            }
            return;
        }
    }
    pl->nWeaponSeq = 0;
}

void moveweapons(int snum)
{
    lspplayer_t *pl = &gPlayer[snum];
    int curr = pl->nWeapon, tile = (curr >= 0 && curr < 27) ? nWeaponTile[curr] : 0, i;
    const anim_t *a;

    if (pl->nWeaponState != 0) {
        for (i = 0; i < N(impacts); i++) {
            if (impacts[i].tile == tile && pl->nWeaponSeq >= 0 && pl->nWeaponSeq < 16) {
                int imp = impacts[i].impact[pl->nWeaponSeq];
                pl->nWeaponImpact = (signed char)imp;
                if (imp != 0) pl->nWeaponImpactAngle = (short)pl->ang;
                break;
            }
        }
    }
    if (pl->nWeaponState == 0) {
        if (pl->nWeaponShootCount == 9 && pl->isWeaponFire != 0) {
            shoot(snum, pl->x, pl->y, pl->z, (int)pl->ang, (int)pl->horiz, pl->sectnum, tile >= 1080 ? pl->nWeapon : 0);
            pl->nWeaponShootCount++;
        }
    } else if ((a = findanim(tile)) != NULL) {
        int currTime = lockclock - pl->nWeaponClock;
        if (a->kind == K_COUNTEQ) {
            if (pl->nWeaponShootCount == a->n) {
                shoot(snum, pl->x, pl->y, pl->z, (int)pl->ang, (int)pl->horiz, pl->sectnum, 0);
                pl->isWeaponFire = 0;
                pl->nWeaponShootCount++;
                return;
            }
            runladder(pl, a, currTime);
            return;
        }
        if (pl->nWeaponShootCount != 0) { runladder(pl, a, currTime); return; }
        shoot(snum, pl->x, pl->y, pl->z, (int)pl->ang, (int)pl->horiz, pl->sectnum, pl->nWeapon);
        pl->isWeaponFire = 0;
        pl->nWeaponShootCount--;
        return;
    }

    if (pl->nWeaponState == 0 && pl->nNewWeapon > 0 && pl->nNewWeapon != 999) {
        if (pl->isWeaponsSwitching == 0) {
            pl->isWeaponsSwitching = 1;
            pl->nSwitchingClock = lockclock;
        }
    }
    if (pl->isWeaponsSwitching != 0) {   // the old weapon goes down, the new one comes up
        pl->nWeaponState = 0;
        if (pl->nNewWeapon >= 100) {
            weapy = 200 - 3 * (lockclock - pl->nSwitchingClock);
            if (weapy <= 0) { pl->isWeaponsSwitching = 0; weapy = 0; }
        } else {
            weapy = (lockclock - pl->nSwitchingClock) * 3;
            if (200 <= weapy) {
                pl->nLastWeapon = (short)(pl->nWeapon + 1);
                pl->nWeapon = (short)pl->nNewWeapon;
                pl->nNewWeapon = 999;
                pl->nSwitchingClock = lockclock;
                pl->nWeaponClock = lockclock;
            }
        }
    }
}

void weaponfire(int snum)
{
    lspplayer_t *pl = &gPlayer[snum];
    if (pl->nWeaponState != 0 || isonwater(snum)) return;
    pl->isWeaponFire = 0;
    pl->nWeaponShootCount = 0;
    pl->nWeaponState = 0;
    if (pl->nWeapon >= 13 || (pl->nWeapon <= 6 && pl->nAmmo[pl->nWeapon] != 0) || (pl->nMana > 0 && pl->nAmmo[pl->nWeapon] != 0)) {
        pl->nWeaponClock = lockclock;
        pl->isWeaponFire = 1;
        pl->nWeaponShootCount = 1;
        pl->nWeaponState = 1;
#ifdef MISTER_HYBRID
        if (snum == myconnectindex) misterrumble(0, 150, 110); // MiSTer: the weapon (2026-12-02)
#endif
        if (pl->nWeapon == 11) pl->nElectricPic = 0;
    }
}

void nextweapon(int snum)
{
    int nCurrentWeapon = gPlayer[snum].nWeapon + 1, i, guard = 0;
    if (nCurrentWeapon > 13) nCurrentWeapon = 1;
    i = nCurrentWeapon + 1;
    while (!switchweapon(snum, i) && guard++ < 32) {
        if (i++ >= 13) i = 1;
    }
}

void prevweapon(int snum)
{
    int nCurrentWeapon = gPlayer[snum].nWeapon + 1, i, guard = 0;
    if (nCurrentWeapon > 13) nCurrentWeapon = 1;
    i = nCurrentWeapon - 1;
    while (!switchweapon(snum, i) && guard++ < 32) {
        if (i-- <= 0) i = 13;
    }
}

int switchweapon(int snum, int nWeapon)
{
    lspplayer_t *pl = &gPlayer[snum];
    int nNewWeap = nWeapon - 1;
    if (nWeapon > 13) nWeapon = 1;
    switch (nWeapon) {
    case 1:
        if (pl->nWeapon != nPlayerFirstWeapon) pl->nNewWeapon = nPlayerFirstWeapon;
        return 1;
    case 8: case 9: case 10: case 11: case 12: case 13:   // the magic needs mana
        if (pl->nMana <= 0) break;
        /* fall through */
    case 2: case 3: case 4: case 5: case 6: case 7:
        if (nNewWeap >= 0 && nNewWeap < 16 && pl->nWeapon != nNewWeap && pl->nAmmo[nNewWeap] != 0) {
            pl->nNewWeapon = nNewWeap;
            if (nWeapon >= 2 && nWeapon <= 7) pl->nLastChoosedWeapon = (short)nNewWeap;
            else if (nWeapon >= 8 && nWeapon <= 13) pl->nLastManaWeapon = (short)nNewWeap;
        }
        break;
    default:
        return 0;
    }
    return pl->nNewWeapon != 999 || pl->nWeapon == nNewWeap;
}

int switchweapgroup(int snum, int nWeapon)
{
    lspplayer_t *pl = &gPlayer[snum];
    int changed = 0, nNewWeap, i;
    switch (nWeapon) {
    case 1:
        if (pl->nWeapon != nPlayerFirstWeapon) pl->nNewWeapon = nPlayerFirstWeapon;
        break;
    case 2:
        nNewWeap = pl->nLastChoosedWeapon + 1;
        if (pl->nWeapon > 6) nNewWeap = pl->nLastChoosedWeapon;
        if (nNewWeap > 6 || nNewWeap < 1) nNewWeap = 1;
        for (i = 0; i < 6 && pl->nAmmo[nNewWeap] == 0; i++) {
            if (++nNewWeap > 6) nNewWeap = 1;
        }
        if (pl->nAmmo[nNewWeap] != 0) {
            if (i < 5 || nNewWeap != pl->nWeapon) {
                pl->nLastChoosedWeapon = (short)nNewWeap;
                pl->nNewWeapon = nNewWeap;
                changed = 1;
            }
        }
        break;
    case 3:
        if (pl->nMana > 0) {
            nNewWeap = pl->nLastManaWeapon + 1;
            if (pl->nWeapon < 7 || pl->nWeapon > 12) nNewWeap = pl->nLastManaWeapon;
            if (nNewWeap > 12 || nNewWeap < 7) nNewWeap = 7;
            for (i = 0; i < 6 && pl->nAmmo[nNewWeap] == 0; i++) {
                if (++nNewWeap > 12) nNewWeap = 7;
            }
            if (i < 5 || nNewWeap != pl->nWeapon) {
                pl->nLastManaWeapon = (short)nNewWeap;
                pl->nNewWeapon = nNewWeap;
                playsound(55);
                changed = 1;
            }
        }
        break;
    }
    return changed;
}

void weaponbobbing(int snum)
{
    if (gPlayer[snum].isWeaponsSwitching == 0) {
        int v = 2 * (8 - lsp_klabs(8 - gPlayer[snum].nBobCount));
        weapx = v;
        weapy = v;
    }
}

// the pictures of the weapon in hand: at rest, and one for each frame of its attack
typedef struct { short x, y, tile; } wpic_t;
typedef struct { short tile, idlex, idley, idleanim, nseq; wpic_t seq[16]; } wdraw_t;
static const wdraw_t wdraws[] = {
    { 1030, 190, 107, 0, 6, { { 190, 107, 1030 }, { 252, 37, 1031 }, { 152, 65, 1032 }, { 49, 60, 1033 }, { 0, 85, 1034 }, { 0, 128, 1035 } } },
    { 1070, 202, 132, 0, 4, { { 202, 132, 1070 }, { 195, 135, 1071 }, { 149, 118, 1072 }, { 143, 112, 1073 } } },
    { 1110, 88, 64, 0, 6, { { 88, 64, 1110 }, { 78, 89, 1111 }, { 56, 120, 1112 }, { 35, 145, 1113 }, { 0, 176, 1114 }, { 182, 119, 1115 } } },
    { 1100, 41, 47, 0, 6, { { 41, 47, 1100 }, { 0, 124, 1101 }, { 83, 129, 1102 }, { 123, 136, 1103 }, { 247, 165, 1104 }, { 247, 165, 1104 } } },
    { 1090, 134, 60, 0, 7, { { 134, 60, 1090 }, { 212, 28, 1091 }, { 155, 80, 1092 }, { 49, 77, 1093 }, { 0, 95, 1094 }, { 0, 129, 1095 }, { 0, 158, 1096 } } },
    { 1080, 173, 48, 0, 5, { { 173, 48, 1080 }, { 78, 105, 1081 }, { 34, 108, 1082 }, { 0, 109, 1083 }, { 0, 133, 1084 } } },
    { 1040, 46, 65, 0, 6, { { 46, 65, 1040 }, { 0, 49, 1041 }, { 23, 54, 1042 }, { 46, 65, 1043 }, { 46, 65, 1043 }, { 46, 65, 1043 } } },
    { 1060, 0, 133, 0, 5, { { 0, 133, 1060 }, { 0, 108, 1061 }, { 103, 102, 1062 }, { 168, 111, 1063 }, { 240, 132, 1064 } } },
    { 1050, 167, 108, 0, 6, { { 167, 108, 1050 }, { 252, 37, 1051 }, { 152, 75, 1052 }, { 60, 72, 1053 }, { 0, 96, 1054 }, { 0, 140, 1055 } } },
    { 1120, 12, 34, 0, 6, { { 12, 34, 1120 }, { 24, 105, 1121 }, { 133, 139, 1122 }, { 205, 161, 1123 }, { 273, 179, 1124 }, { 0, 104, 1125 } } },
    { 1160, 146, 99, 0, 6, { { 146, 99, 1160 }, { 109, 101, 1161 }, { 46, 125, 1162 }, { 28, 150, 1163 }, { 0, 180, 1164 }, { 243, 155, 1165 } } },
    { 1150, 6, 83, 0, 6, { { 6, 83, 1150 }, { 78, 106, 1151 }, { 157, 125, 1152 }, { 215, 150, 1153 }, { 271, 177, 1154 }, { 0, 151, 1155 } } },
    { 1140, 147, 57, 0, 6, { { 147, 57, 1140 }, { 78, 96, 1141 }, { 50, 139, 1142 }, { 4, 161, 1143 }, { 0, 179, 1144 }, { 263, 122, 1145 } } },
    { 1130, 134, 68, 0, 6, { { 134, 68, 1130 }, { 78, 104, 1131 }, { 50, 139, 1132 }, { 4, 161, 1133 }, { 0, 179, 1134 }, { 194, 115, 1135 } } },
    { 1170, 116, 123, 0, 7, { { 116, 123, 1170 }, { 78, 104, 1173 }, { 241, 132, 1174 }, { 177, 132, 1175 }, { 138, 123, 1176 }, { 104, 98, 1177 }, { 101, 94, 1178 } } },
    { 1194, 111, 118, 2, 7, { { 111, 118, 1194 }, { 139, 135, 1197 }, { 241, 145, 1198 }, { 179, 127, 1199 }, { 134, 116, 1200 }, { 104, 98, 1201 }, { 101, 94, 1202 } } },
    { 1183, 25, 116, 2, 7, { { 25, 116, 1183 }, { 29, 135, 1186 }, { 0, 145, 1187 }, { 0, 127, 1188 }, { 7, 111, 1189 }, { 45, 96, 1190 }, { 44, 93, 1191 } } },
    { 1205, 101, 117, 2, 7, { { 101, 117, 1205 }, { 160, 135, 1208 }, { 241, 145, 1209 }, { 154, 125, 1210 }, { 128, 114, 1211 }, { 101, 100, 1212 }, { 101, 94, 1213 } } },
    { 1216, 0, 132, 4, 8, { { 0, 132, 1216 }, { 0, 132, 1217 }, { 0, 129, 1218 }, { 0, 146, 1219 }, { 0, 130, 1220 }, { 0, 128, 1221 }, { 0, 108, 1222 }, { 0, 97, 1223 } } },
    { 1244, 0, 128, 4, 15, { { 0, 128, 1244 }, { 0, 128, 1245 }, { 0, 124, 1246 }, { 82, 135, 1247 }, { 44, 142, 1248 }, { 0, 142, 1249 }, { 0, 139, 1250 }, { 0, 135, 1251 },
        { 0, 139, 1252 }, { 0, 142, 1253 }, { 0, 134, 1254 }, { 0, 122, 1255 }, { 0, 111, 1256 }, { 0, 96, 1257 }, { 0, 89, 1258 } } },
};

static void overwritesprite(int x, int y, int tilenum)
{
    rotatesprite(x << 16, y << 16, 65536, 0, (short)tilenum, 0, 0, 2 | 8 | 16, 0, 0, xdim - 1, ydim - 1);
}

void drawweapons(int snum)
{
    lspplayer_t *pl = &gPlayer[snum];
    int curr = pl->nWeapon, tile = (curr >= 0 && curr < 27) ? nWeaponTile[curr] : 0, i;

    if (cfg_crosshair) {
        int cx = xdim << 11, cy = ydim << 11, col = 4, s = ydim / 200, px = xdim >> 1, py = ydim >> 1;
        if (s < 1) s = 1;
        projected_crosshair(&px, &py);   // the projected crosshair: where the shot would land
        cx = px << 12; cy = py << 12;
        drawline256(cx - (16 * s << 12), cy, cx - (4 * s << 12), cy, (unsigned char)col);
        drawline256(cx + (4 * s << 12), cy, cx + (16 * s << 12), cy, (unsigned char)col);
        drawline256(cx, cy - (16 * s << 12), cx, cy - (4 * s << 12), (unsigned char)col);
        drawline256(cx, cy + (4 * s << 12), cx, cy + (16 * s << 12), (unsigned char)col);
    }
    for (i = 0; i < N(wdraws); i++) {
        const wdraw_t *w = &wdraws[i];
        if (w->tile != tile) continue;
        if (pl->nWeaponState == 0) {
            int t = w->tile;
            if (w->idleanim) {
                t += lsp_klabs(nFrameTicks - 2);
                if ((totalmoves % w->idleanim) == 0) nFrameTicks = (nFrameTicks + 1) & 3;
            }
            overwritesprite(weapx + w->idlex, weapy + w->idley, t);
            return;
        }
        if (pl->nWeaponSeq >= 0 && pl->nWeaponSeq < w->nseq)
            overwritesprite(w->seq[pl->nWeaponSeq].x, w->seq[pl->nWeaponSeq].y, w->seq[pl->nWeaponSeq].tile);
        return;
    }
}

static void manaout(int plr)
{
    if (gPlayer[plr].nMana == 0) {
        if (!switchweapgroup(plr, 3) && !switchweapgroup(plr, 2)) switchweapgroup(plr, 1);
    }
}

static spritetype *newshot(short sectnum, int x, int y, int z, int pic, int shade, int rep, int ang, int plr, int lotag)
{
    short spr = (short)insertsprite(sectnum, PROJECTILE);
    spritetype *s;
    if (spr < 0) return NULL;
    s = &sprite[spr];
    s->x = x; s->y = y; s->z = z;
    s->cstat = 128;
    s->picnum = (short)pic;
    s->shade = (signed char)shade;
    s->xrepeat = s->yrepeat = (unsigned char)rep;
    s->ang = (short)(ang & 0x7FF);
    s->owner = (short)(plr + 4096);
    s->lotag = (short)lotag;
    s->clipdist = 32;
    return s;
}

void shoot(int plr, int x, int y, int z, int ang, int horiz, short sectnum, int opt)
{
    lspplayer_t *pl = &gPlayer[plr];
    spritetype *s;
    int i;

    switch (opt) {
    case 0: {   // the hand weapon
        short hitsect, hitwall, hitsprite;
        int hitx, hity, hitz;
        hitscan(x, y, z, sectnum, sintable[(ang + 512) & 0x7FF], sintable[ang & 0x7FF], 2000 * (100 - horiz),
                &hitsect, &hitwall, &hitsprite, &hitx, &hity, &hitz, CLIPMASK0);
        if (hitsect >= 0 && hitsprite < 0) {
            if (lsp_klabs(hitx - x) + lsp_klabs(hity - y) < 600) {
                short spr = (short)insertsprite(hitsect, SHOTSPARK);
                if (spr >= 0) {
                    s = &sprite[spr];
                    s->x = hitx; s->y = hity; s->z = hitz + 2560;
                    s->cstat = 2 | 128;
                    s->picnum = 1341;
                    s->shade = -4;
                    s->xrepeat = s->yrepeat = 40;
                    s->ang = (short)ang;
                    s->xvel = s->yvel = s->zvel = 0;
                    s->owner = (short)(plr + 4096);
                    s->lotag = 63;
                }
            }
        } else if (hitsprite >= 0) {
            if (lsp_klabs(hitx - x) + lsp_klabs(hity - y) < 600) {
                spritetype *en = &sprite[hitsprite];
                switch (en->picnum) {
                case BLUEDUDE: case GREENDUDE: case REDDUDE: case PURPLEDUDE: case YELLOWDUDE:
                    en->lotag -= pl->nFirstWeaponDamage;
                    if (en->lotag <= 0) {
                        if (en->picnum == PURPLEDUDE || en->picnum == BLUEDUDE) playsoundat(14, hitsprite);
                        else if (en->picnum == YELLOWDUDE) playsoundat(18, hitsprite);
                        else playsoundat(17, hitsprite);
                        enemydie(hitsprite);
                    } else if (en->statnum == GUARD) changespritestat(hitsprite, CHASE);
                    break;
                }
            }
        }
        pl->nShotSound = (short)((pl->nShotSound + 1) & 3);
        playsound(pl->nShotSound + 45);
        return;
    }
    case 1: case 2: case 3: case 4: case 5: case 6:   // the thrown weapons
        s = newshot(sectnum, x, y, z + 3328, nWeaponTile[pl->nWeapon] + 6, -24, 64, ang, plr, opt >= 4 ? 8 * opt - 24 : opt + 4);
        if (s) {
            s->clipdist = 16;
            s->xvel = (short)(sintable[(ang + 2560) & 0x7FF] >> 5);
            s->yvel = (short)(sintable[(ang + 2048) & 0x7FF] >> 5);
            s->zvel = (short)((100 - horiz) << 6);
        }
        changeammo(plr, opt, -1);
        if (pl->nAmmo[opt] == 0) {
            if (!switchweapgroup(plr, 2)) switchweapgroup(plr, 1);
        }
        playsound(80 + (opt - 1));
        return;
    case 7: case 8:   // the fire balls
        playsound(36);
        s = newshot(sectnum, x, y, z + 3584, nWeaponTile[pl->nWeapon] + 9, -23, 48, ang, plr, 8 * opt - 48);
        if (s) {
            s->xvel = (short)(sintable[(ang + 2560) & 0x7FF] >> 5);
            s->yvel = (short)(sintable[(ang + 2048) & 0x7FF] >> 5);
            s->zvel = (short)(50 * (100 - horiz));
        }
        changemanna(plr, -2);
        playsound(opt == 7 ? 57 : 58);
        manaout(plr);
        return;
    case 9: {   // seven green balls in a fan
        short anga = (short)(ang + 1856);
        playsound(36);
        for (i = 0; i < 7; i++) {
            s = newshot(sectnum, x, y, z + 5120, 1203, -23, 24, anga, plr, 5);
            if (s) {
                s->xvel = (short)(sintable[(anga + 512) & 0x7FF] >> 5);
                s->yvel = (short)(sintable[anga & 0x7FF] >> 5);
                s->zvel = (short)(50 * (100 - horiz));
            }
            anga += 64;
        }
        changemanna(plr, -7);
        playsound(59);
        manaout(plr);
        return;
    }
    case 10: {   // nine shots in a ring ahead
        int v29 = (sintable[(ang + 512) & 0x7FF] >> 4) + x, v30 = (sintable[ang & 0x7FF] >> 4) + y;
        playsound(36);
        ang += 1280;
        for (i = 0; i < 9; i++) {
            s = newshot(sectnum, v29, v30, z + 5120, 1214, -24, 24, ang, plr, 10);
            if (s) {
                s->xvel = (short)(sintable[(ang + 512) & 0x7FF] >> 6);
                s->yvel = (short)(sintable[ang & 0x7FF] >> 6);
                s->zvel = (short)(50 * (100 - horiz));
            }
            ang += 192;
        }
        changemanna(plr, -10);
        playsound(60);
        manaout(plr);
        return;
    }
    case 11:   // the electric bolts, two at a time
        playsound(36);
        if (pl->nElectricPic == 5 || pl->nElectricPic == 6) playsound(61);
        for (i = 0; i < 2; i++) {
            int ox = i == 0 ? (sintable[(ang + 2816) & 0x7FF] >> 5) : (sintable[(ang + 2304) & 0x7FF] >> 5);
            int oy = i == 0 ? (sintable[(ang + 2304) & 0x7FF] >> 5) : (sintable[(ang + 1792) & 0x7FF] >> 5);
            s = newshot(sectnum, x + ox, y + oy, z + 0x2000, pl->nElectricPic + 1225, -23, 32, ang, plr, 48);
            if (s) {
                s->xvel = (short)(sintable[(ang + 2560) & 0x7FF] >> 8);
                s->yvel = (short)(sintable[(ang + 2048) & 0x7FF] >> 8);
                s->zvel = (short)(50 * (100 - horiz));
            }
            if (++pl->nElectricPic > 8) pl->nElectricPic = 0;
        }
        changemanna(plr, -2);
        manaout(plr);
        return;
    case 12: {   // the boomerang: it seeks the first enemy
        short v44 = headspritestat[1];
        int a;
        playsound(36);
        if (v44 == -1) a = ang;
        else if (sprite[v44].picnum == 1536 || sprite[v44].picnum == 1792 || sprite[v44].picnum == 2048 || sprite[v44].picnum == 2304 || sprite[v44].picnum == 2560)
            a = getangle(sprite[v44].x - pl->x, sprite[v44].y - pl->y);
        else a = (ang - 128) & 0x7FF;
        s = newshot(sectnum, x, y, z + 3584, 1259, -23, 64, a, plr, 54);
        if (s) {
            s->xvel = (short)(sintable[(s->ang + 2560) & 0x7FF] >> 5);
            s->yvel = (short)(sintable[(s->ang + 2048) & 0x7FF] >> 5);
            s->zvel = (short)(50 * (100 - horiz));
        }
        changemanna(plr, -20);
        playsound(62);
        manaout(plr);
        return;
    }
    }
}
