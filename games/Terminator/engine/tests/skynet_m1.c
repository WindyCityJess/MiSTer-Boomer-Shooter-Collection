/* mission 1's objectives through their real chains: MAP.215's pad (objective 1), its door to MAP.217 (objective 2),
 * the jeep's gates on MAP.217 (objective 3), then the mission's end */
#include "xn.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
int level_load(int, int);
void player_place(float x, float eye_y, float z, float yaw);
static void ticks(input_t *in, int n) { int k; for (k = 0; k < n; k++) game_tick(in, 1.f / 60.f); }
static void report(const char *what) {
    hud_t h; memset(&h, 0, sizeof h); msg_hud(&h);
    printf("%-34s MAP.%03d counter %d won %d  box: %s %s %s %s\n", what, g_mapnum, g_mission.counter, g_mission.won, h.msg[0], h.msg[1], h.msg[2], h.msg[3]);
}
static void go_ent(int e, float up) {
    const ent_t *t = &g_map->ent[e];
    player_place((float)t->x, (float)-t->y + up, (float)-t->z, 0);
}
int main(int argc, char **argv) {
    input_t in; memset(&in, 0, sizeof in);
    if (!game_init(argv[1], GAME_SKYNET, 210)) return 1;
    g_pl.god = 1;
    report("mission 1 begins");
    level_load(215, 0); ticks(&in, 5);
    go_ent(44, 75.f); ticks(&in, 200);           /* the pad: stand on it */
    report("MAP.215 pad 44 stood on");
    go_ent(29, 40.f); ticks(&in, 5); in.use = 1; ticks(&in, 1); in.use = 0;
    ticks(&in, 60 * 25);                         /* the silo rises */
    report("MAP.215 silo switch 29 used");
    go_ent(138, 40.f); ticks(&in, 5);
    in.use = 1; ticks(&in, 1); in.use = 0; ticks(&in, 200);
    report("MAP.215 door 138 used");
    { int k; for (k = 0; k < g_map->nent; k++) if (g_map->ent[k].act == 0xEF && g_map->ent[k].next == 327) break;
      if (k < g_map->nent) { go_ent(k, 40.f); ticks(&in, 5); in.use = 1; ticks(&in, 1); in.use = 0; } }
    ticks(&in, 600);
    report("MAP.217 jeep gate used");
    ticks(&in, 300);
    report("later");
    return 0;
}
