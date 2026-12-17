/* development: SkyNET mission 1's first map: its gates (entities with action 0xEF), and with XN_PLACE=<entity> the
 * automap there as a PPM. usage: place <GAMEDATA> [out dir] */
#include "xn.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static input_t none;
static void ticks(int n) { int k; for (k = 0; k < n; k++) front_tick(&none, 1.f / 60.f); }
static void press(int *field) { input_t in; memset(&in, 0, sizeof in); *(int *)((char *)&in + ((char *)field - (char *)&none)) = 1; front_tick(&in, 1.f / 60.f); ticks(2); }
int main(int argc, char **argv) {
    int i;
    if (argc < 2 || !front_init(argv[1], GAME_SKYNET, 0)) return 1;
    ticks(5);
    press(&none.ok); press(&none.ok); ticks(30); press(&none.ok); ticks(10);
    if (!getenv("XN_PLACE")) {
        for (i = 0; i < g_map->nent; i++) if (g_map->ent[i].act == 0xEF)
            printf("gate entity %d variant %d at %d %d %d next %d\n", i, g_map->ent[i].variant, g_map->ent[i].x, g_map->ent[i].y, g_map->ent[i].z, g_map->ent[i].next);
        return 0;
    }
    ticks(90);
    printf("map %d, eye at %.0f %.0f %.0f, status: %s\n", g_mapnum, g_cam.x, g_cam.y, g_cam.z, game_status());
    press(&none.map);
    front_draw();
    if (argc > 2) {
        char p[600]; FILE *f;
        snprintf(p, sizeof p, "%s/place_%s.ppm", argv[2], getenv("XN_PLACE"));
        f = fopen(p, "wb");
        if (f) { fprintf(f, "P6\n%d %d\n255\n", SCR_W, SCR_H); for (i = 0; i < SCR_W * SCR_H; i++) { uint32_t c = g_pal[g_fb[i]]; fputc((c >> 16) & 255, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); } fclose(f); }
    }
    return 0;
}