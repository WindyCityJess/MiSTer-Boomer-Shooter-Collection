// Rock'n Shaolin on the MiSTer: the moving walls, floors and ceilings (Animate.java, from Ken
// Silverman's game.c of 1994). (WindyCityJess, written with AI assistance)
#include "lsp.h"

int gAnimationCount;
lspanim_t gAnimationData[MAXANIMATES];

void initanimations(void)
{
    gAnimationCount = 0;
}

int getanimationgoal(int index, int type)
{
    int i;
    for (i = gAnimationCount - 1; i >= 0; i--)
        if (gAnimationData[i].id == index && gAnimationData[i].type == type) return i;
    return -1;
}

int setanimation(int index, int thegoal, int thevel, int theacc, int type)
{
    int j;
    lspanim_t *a;

    if (gAnimationCount >= MAXANIMATES) return -1;
    if (index < 0) return -1;
    j = getanimationgoal(index, type);
    if (j == -1) j = gAnimationCount;
    a = &gAnimationData[j];
    a->id = (short)index;
    a->goal = thegoal;
    a->vel = thevel;
    a->acc = theacc;
    a->type = (unsigned char)type;
    if (j == gAnimationCount) gAnimationCount++;
    return j;
}

static int stepto(int v, int goal, int step)
{
    if (v < goal) { v += step; if (v > goal) v = goal; }
    else { v -= step; if (v < goal) v = goal; }
    return v;
}

void doanimations(int ticks)
{
    int i, j = 0;

    for (i = gAnimationCount - 1; i >= 0; i--) {
        lspanim_t *a = &gAnimationData[i];
        switch (a->type) {
        case ANIM_WALLX:
            j = wall[a->id].x = stepto(wall[a->id].x, a->goal, a->vel * ticks);
            break;
        case ANIM_WALLY:
            j = wall[a->id].y = stepto(wall[a->id].y, a->goal, a->vel * ticks);
            break;
        case ANIM_FLOORZ:
            j = sector[a->id].floorz = stepto(sector[a->id].floorz, a->goal, a->vel * ticks);
            break;
        case ANIM_CEILZ:
            j = sector[a->id].ceilingz = stepto(sector[a->id].ceilingz, a->goal, a->vel * ticks);
            break;
        }
        a->vel += a->acc;
        if (j == a->goal) {
            gAnimationCount--;
            if (i != gAnimationCount) *a = gAnimationData[gAnimationCount];
        }
    }
}
