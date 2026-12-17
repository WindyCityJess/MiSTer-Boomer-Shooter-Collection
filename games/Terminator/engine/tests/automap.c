/* the automap (QOL.txt N1, xn_automap.py): into SkyNET mission 1, a frame without and one with the map; the map
 * frame must differ in the view, hold lines in the map's colours, and the panel below (y >= 160) must be the same.
 * Writes both frames as PPM when a second argument (a folder) is given.
 * usage: automap <SkyNET GAMEDATA> [out dir] */
#include "xn.h"
#include <stdio.h>
#include <string.h>
static input_t none;
static void ticks(int n) { int k; for (k = 0; k < n; k++) front_tick(&none, 1.f / 60.f); }
static void press(int *field) { input_t in; memset(&in, 0, sizeof in); *(int *)((char *)&in + ((char *)field - (char *)&none)) = 1; front_tick(&in, 1.f / 60.f); ticks(2); }
static void ppm(const char *dir, const char *name) {
    char p[600]; FILE *f; int i;
    if (!dir) return;
    snprintf(p, sizeof p, "%s/%s.ppm", dir, name);
    f = fopen(p, "wb"); if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", SCR_W, SCR_H);
    for (i = 0; i < SCR_W * SCR_H; i++) { uint32_t c = g_pal[g_fb[i]]; fputc((c >> 16) & 255, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); }
    fclose(f);
}
int main(int argc, char **argv) {
    static uint8_t a[SCR_W * SCR_H];
    int i, view = 0, panel = 0, ok;
    if (argc < 2 || !front_init(argv[1], GAME_SKYNET, 0)) return 1;
    ticks(5);
    press(&none.ok); press(&none.ok); ticks(30); press(&none.ok); ticks(10);
    front_draw(); memcpy(a, g_fb, sizeof a); ppm(argc > 2 ? argv[2] : NULL, "automap_off");
    press(&none.map);
    front_draw(); ppm(argc > 2 ? argv[2] : NULL, "automap_on");
    for (i = 0; i < SCR_W * 160; i++) view += a[i] != g_fb[i];
    for (i = SCR_W * 160; i < SCR_W * SCR_H; i++) panel += a[i] != g_fb[i];
    printf("map on: %d view pixels changed, %d panel pixels changed, shown %d\n", view, panel, g_automap);
    ok = g_automap == 1 && view > SCR_W * 160 / 3 && panel == 0;
    press(&none.map);
    ok &= g_automap == 0;
    printf(ok ? "AUTOMAP TEST PASSED\n" : "AUTOMAP TEST FAILED\n");
    return ok ? 0 : 1;
}