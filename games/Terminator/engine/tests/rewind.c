/* the rewind (QOL.txt "Save states and rewind"): SkyNET's mission 1 through the front end; 12 seconds at the start
 * (the first quiet snapshot is taken there at 10 s), then the soldier is put on MAP.215's pad and 25 more seconds
 * pass (two more snapshots, 2000 units and a map away); the rewind goes back to the oldest snapshot: the start.
 * usage: rewind <SkyNET GAMEDATA>   (snapshots go to XN_REWIND_DIR, /tmp without it) */
#include "xn.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
void player_place(float x, float eye_y, float z, float yaw);
int level_load(int mapnum, int set);
void front_rewind(void);
static input_t none;
static void ticks(int n) { int k; for (k = 0; k < n; k++) front_tick(&none, 1.f / 60.f); }
static void press(int *field) { input_t in; memset(&in, 0, sizeof in); *(int *)((char *)&in + ((char *)field - (char *)&none)) = 1; front_tick(&in, 1.f / 60.f); ticks(2); }
static void report(const char *what) { printf("%-40s MAP.%03d health %.0f at %.0f,%.0f rewinds %d\n", what, g_mapnum, g_pl.health, g_cam.x, g_cam.z, g_rewinds); }
int main(int argc, char **argv) {
    float sx, sz; int map0, ok = 1;
    if (argc < 2 || !front_init(argv[1], GAME_SKYNET, 0)) return 1;
    ticks(5);
    press(&none.ok); press(&none.ok); ticks(30); press(&none.ok); ticks(10);
    g_pl.god = 1;
    front_rewind();                                   /* nothing kept yet: a notice, no load */
    ok &= g_rewinds == 0;
    sx = g_cam.x; sz = g_cam.z; map0 = g_mapnum;
    report("mission 1 begins");
    ticks(60 * 12);                                   /* the snapshot at 10 s: here */
    level_load(215, 0); ticks(5);
    { const ent_t *t = &g_map->ent[44]; player_place((float)t->x, (float)-t->y + 75.f, (float)-t->z, 0); }
    ticks(60 * 25);                                   /* two more, on MAP.215 */
    report("25 s later, on MAP.215");
    ok &= g_mapnum == 215;
    /* through the menu, as a player does: Start, three to the right (OPTIONS), A, five down (the REWIND row), A */
    press(&none.menu); press(&none.right); press(&none.right); press(&none.right); press(&none.ok);
    { int k; for (k = 0; k < 5; k++) press(&none.down); }
    press(&none.ok);
    ticks(5);
    report("rewound");
    ok &= g_rewinds == 1 && g_mapnum == map0 && fabsf(g_cam.x - sx) < 60.f && fabsf(g_cam.z - sz) < 60.f && front_playing();
    printf(ok ? "REWIND TEST PASSED\n" : "REWIND TEST FAILED\n");
    return ok ? 0 : 1;
}
