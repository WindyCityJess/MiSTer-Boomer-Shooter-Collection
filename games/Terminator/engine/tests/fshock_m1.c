/* Future Shock mission 1 through its chains: three walk-on pads and a ring of gates */
#include "xn.h"
#include <stdio.h>
#include <string.h>
void player_place(float x, float eye_y, float z, float yaw);
static void ticks(input_t *in, int n) { int k; for (k = 0; k < n; k++) game_tick(in, 1.f / 60.f); }
static void report(const char *what) {
    hud_t h; memset(&h, 0, sizeof h); msg_hud(&h);
    printf("%-26s counter %d won %d  box: %s %s %s %s\n", what, g_mission.counter, g_mission.won, h.msg[0], h.msg[1], h.msg[2], h.msg[3]);
}
static void on_mesh(int ent) {   /* stand on the middle of an entity's mesh */
    int i;
    for (i = 0; i < g_ninst; i++) if (g_inst[i].ent == ent) {
        const mesh_t *m = g_inst[i].m;
        player_place(g_inst[i].x, g_inst[i].y + (m ? m->maxy : 0) + 75.f, g_inst[i].z, 0);
        return;
    }
}
int main(int argc, char **argv) {
    input_t in; memset(&in, 0, sizeof in);
    if (!game_init(argv[1], GAME_FSHOCK, 10)) return 1;
    g_pl.god = 1;
    report("mission 1 begins");
    on_mesh(854); ticks(&in, 400); report("pad 854");
    on_mesh(940); ticks(&in, 400); report("pad 940");
    { const ent_t *e = &g_map->ent[964]; player_place((float)e->x, (float)-e->y + 40.f, (float)-e->z, 0); }
    ticks(&in, 5); in.use = 1; ticks(&in, 1); in.use = 0; ticks(&in, 400); report("gate 964 used");
    on_mesh(979); ticks(&in, 600); report("pad 979");
    ticks(&in, 600); report("later");
    return 0;
}
