/* the notice at a gate that leaves the map (QOL.txt "Point-of-no-return warnings"): the player is put at MAP.217's
 * jeep gate, the gate stays shut and the notice shows; one picture (PPM).
 * usage: exit_notice <SkyNET GAMEDATA> <out.ppm> */
#include "xn.h"
#include <stdio.h>
#include <string.h>
int level_load(int, int);
void player_place(float x, float eye_y, float z, float yaw);
int main(int argc, char **argv) {
    input_t in; int k, i; FILE *f;
    memset(&in, 0, sizeof in);
    if (argc < 3 || !game_init(argv[1], GAME_SKYNET, 210)) return 1;
    g_pl.god = 1;
    level_load(217, 0);
    for (k = 0; k < 5; k++) game_tick(&in, 1.f / 60.f);
    for (k = 0; k < g_map->nent; k++) if (g_map->ent[k].act == 0xEF && g_map->ent[k].next == 327) break;
    if (k >= g_map->nent) { printf("no jeep gate\n"); return 1; }
    player_place((float)g_map->ent[k].x, (float)-g_map->ent[k].y + 40.f, (float)-g_map->ent[k].z, 0);
    for (i = 0; i < 20; i++) game_tick(&in, 1.f / 60.f);
    /* (a fresh MAP.217 has the gate still locked by the mission; the mission test shows the rule firing: here the
     * notice itself is shown, for its place and width on the screen) */
    msg_status("THIS WAY LEAVES THE AREA - USE OPENS IT");
    game_draw();
    msg_draw_status();
    f = fopen(argv[2], "wb");
    fprintf(f, "P6\n%d %d\n255\n", SCR_W, SCR_H);
    for (i = 0; i < SCR_W * SCR_H; i++) { uint32_t c = g_pal[g_fb[i]]; fputc((c >> 16) & 255, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); }
    fclose(f);
    printf("gate %d, map %d\n", k, g_mapnum);
    return 0;
}
