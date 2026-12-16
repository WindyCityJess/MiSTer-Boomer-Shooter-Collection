/* the aim assist (QOL.txt "Target lock-on / aim assist"): for each live robot of SkyNET's first map the player is put
 * 500 to 2500 units from it, looking 5 degrees beside it, and fires once: with the assist on the shot is turned to the
 * robot wherever it is in sight; with it off no shot is turned.
 * usage: aim_assist <SkyNET GAMEDATA> */
#include "xn.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
void player_place(float x, float eye_y, float z, float yaw);
static int round_of_shots(void) {
    static const float DIST[4] = { 500.f, 1000.f, 1500.f, 2500.f };
    input_t in; int i, n = actors_n(), k, q, tried = 0, before = g_aim_assists;
    memset(&in, 0, sizeof in);
    for (i = 0; i < n; i++) for (q = 0; q < 4; q++) {
        float x, y, z, yaw; int ent;
        if (!actor_root_alive(i)) continue;
        actor_get(i, &x, &y, &z, &yaw, &ent);
        player_place(x, y + 75.f, z + DIST[q], 0.09f);         /* the robot ahead (yaw 0 looks along -z), 5 degrees off */
        for (k = 0; k < 3; k++) game_tick(&in, 1.f / 60.f);
        in.fire = 1; game_tick(&in, 1.f / 60.f); in.fire = 0;
        for (k = 0; k < 40; k++) game_tick(&in, 1.f / 60.f);   /* past the weapon's pause */
        tried++;
    }
    printf("%d shots tried, %d turned\n", tried, g_aim_assists - before);
    return g_aim_assists - before;
}
int main(int argc, char **argv) {
    int on, off;
    if (argc < 2 || !game_init(argv[1], GAME_SKYNET, 210)) return 1;
    g_pl.god = 1; g_pl.god_ammo = 1;
    g_aim_assist = 0; off = round_of_shots();
    g_aim_assist = 1; on = round_of_shots();
    printf(on > 0 && off == 0 ? "AIM ASSIST TEST PASSED\n" : "AIM ASSIST TEST FAILED\n");
    return !(on > 0 && off == 0);
}
