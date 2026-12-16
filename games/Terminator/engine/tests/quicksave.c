/* the quick save (QOL.txt): SkyNET's mission 1 through the front end; a quick save after the first objective, the
 * second objective done, a quick load (the second objective is open again, the soldier back at the save's place),
 * then objective 2 done again and the door to the next map taken from the loaded state.
 * usage: quicksave <SkyNET GAMEDATA> [noload]   (the game data folder is written to: use a copy) */
#include "xn.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
void player_place(float x, float eye_y, float z, float yaw);
int level_load(int mapnum, int set);
static input_t none;
static void ticks(int n) { int k; for (k = 0; k < n; k++) front_tick(&none, 1.f / 60.f); }
static void press(int *field) { input_t in; memset(&in, 0, sizeof in); *(int *)((char *)&in + ((char *)field - (char *)&none)) = 1; front_tick(&in, 1.f / 60.f); ticks(2); }
static void report(const char *what) {
    printf("%-44s MAP.%03d counter %d won %d health %.0f at %.0f,%.0f\n", what, g_mapnum, g_mission.counter, g_mission.won, g_pl.health, g_cam.x, g_cam.z);
}
static void go_ent(int e, float up) { const ent_t *t = &g_map->ent[e]; player_place((float)t->x, (float)-t->y + up, (float)-t->z, 0); }
int main(int argc, char **argv) {
    float sx, sz; int counter_at_save, ok = 1;
    if (argc < 2 || !front_init(argv[1], GAME_SKYNET, 0)) return 1;
    ticks(5);
    press(&none.ok);            /* title -> menu */
    press(&none.ok);            /* NEW GAME -> the briefing */
    ticks(30);
    press(&none.ok);            /* the briefing -> the mission */
    ticks(10);
    g_pl.god = 1;
    report("mission 1 begins");
    level_load(215, 0); ticks(5);
    go_ent(44, 75.f); ticks(200);
    report("objective 1 (pad 44)");
    press(&none.quick_save);
    sx = g_cam.x; sz = g_cam.z; counter_at_save = g_mission.counter;
    report("quick saved");
    go_ent(29, 40.f); ticks(5); press(&none.use); ticks(60 * 25);
    report("objective 2 (silo switch 29)");
    ok &= g_mission.counter == counter_at_save - 1;
    g_pl.health = 300.f;
    if (argc < 3) press(&none.quick_load);   /* a third argument: the same run without the load (to compare) */
    ticks(5);
    g_pl.god = 1;
    report("quick loaded");
    ok &= g_mapnum == 215 && g_mission.counter == counter_at_save && fabsf(g_cam.x - sx) < 40.f && fabsf(g_cam.z - sz) < 40.f && g_pl.health > 900.f;
    go_ent(29, 40.f); ticks(5); press(&none.use); ticks(60 * 25);
    report("objective 2 again");
    go_ent(138, 40.f); ticks(5); press(&none.use); ticks(200);
    report("door 138 used");
    ok &= g_mapnum == 217 && g_mission.counter == counter_at_save - 1;   /* the loaded state plays on: objective 2, the next map */
    printf(ok ? "QUICK SAVE TEST PASSED\n" : "QUICK SAVE TEST FAILED\n");
    return ok ? 0 : 1;
}
