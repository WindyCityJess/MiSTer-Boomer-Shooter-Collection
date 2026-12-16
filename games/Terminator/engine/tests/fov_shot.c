/* the field-of-view setting (QOL.txt): the same view at 70 (the game's) and 100 degrees; two pictures (PPM).
 * usage: fov_shot <SkyNET GAMEDATA> <out prefix> */
#include "xn.h"
#include <stdio.h>
#include <string.h>
static void shot(const char *name) {
    FILE *f = fopen(name, "wb"); int i;
    game_draw();
    fprintf(f, "P6\n%d %d\n255\n", SCR_W, SCR_H);
    for (i = 0; i < SCR_W * SCR_H; i++) { uint32_t c = g_pal[g_fb[i]]; fputc((c >> 16) & 255, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); }
    fclose(f);
}
int main(int argc, char **argv) {
    input_t in; char name[256]; int k;
    memset(&in, 0, sizeof in);
    if (argc < 3 || !game_init(argv[1], GAME_SKYNET, 210)) return 1;
    for (k = 0; k < 5; k++) game_tick(&in, 1.f / 60.f);
    snprintf(name, sizeof name, "%s_70.ppm", argv[2]); shot(name);
    r_set_fov(100);
    snprintf(name, sizeof name, "%s_100.ppm", argv[2]); shot(name);
    r_set_fov(70); r_set_wide(1);   /* the widescreen view: a third more to the sides */
    snprintf(name, sizeof name, "%s_wide.ppm", argv[2]); shot(name);
    r_set_wide(0);
    printf("fov %d\n", g_fov);
    return 0;
}
