/* the damage direction marker (QOL.txt): a hit from the right, then one from behind; two pictures (PPM).
 * usage: hitdir_shot <SkyNET GAMEDATA> <out prefix> */
#include "xn.h"
#include <stdio.h>
#include <string.h>
void level_load(int map, int set);
static void shot(const char *name) {
    FILE *f = fopen(name, "wb"); int i;
    game_draw();
    fprintf(f, "P6\n%d %d\n255\n", SCR_W, SCR_H);
    for (i = 0; i < SCR_W * SCR_H; i++) { uint32_t c = g_pal[g_fb[i]]; fputc((c >> 16) & 255, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); }
    fclose(f);
}
int main(int argc, char **argv) {
    input_t in; char name[256]; int k; float sy, cy;
    memset(&in, 0, sizeof in);
    if (argc < 3 || !game_init(argv[1], GAME_SKYNET, 210)) return 1;
    for (k = 0; k < 5; k++) game_tick(&in, 1.f / 60.f);
    sy = sinf(g_cam.yaw); cy = cosf(g_cam.yaw);
    player_hit_from(g_cam.x + cy * 500.f, g_cam.z - sy * 500.f);     /* 500 to the right */
    player_damage(10.f, 0);
    printf("from the right: angle %.2f rad, health %.0f\n", g_hit_angle, g_pl.health);
    snprintf(name, sizeof name, "%s_right.ppm", argv[2]); shot(name);
    player_hit_from(g_cam.x + sy * 500.f, g_cam.z + cy * 500.f);     /* 500 behind */
    player_damage(10.f, 0);
    printf("from behind: angle %.2f rad\n", g_hit_angle);
    snprintf(name, sizeof name, "%s_behind.ppm", argv[2]); shot(name);
    for (k = 0; k < 90; k++) game_tick(&in, 1.f / 60.f);
    printf("after 1.5 s: marker time %.2f\n", g_hit_t);
    return 0;
}
