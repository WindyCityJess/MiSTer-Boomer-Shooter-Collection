/* the Options page's CROSSHAIR and RESTART MISSION rows (xn_opts2.py): through the menu. Start, OPTIONS (three
 * right, A), up twice from the first row = CROSSHAIR (row 8): A turns it off, A again on; down once = RESTART
 * MISSION: A restarts (play again, the mission clock from 0). Writes the page as a PPM with an out dir.
 * usage: opts2 <SkyNET GAMEDATA> [out dir] */
#include "xn.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
static input_t none;
static void ticks(int n) { int k; for (k = 0; k < n; k++) front_tick(&none, 1.f / 60.f); }
static void press(int *field) { input_t in; memset(&in, 0, sizeof in); *(int *)((char *)&in + ((char *)field - (char *)&none)) = 1; front_tick(&in, 1.f / 60.f); ticks(2); }
int main(int argc, char **argv) {
    int ok = 1, i;
    float x0, z0;
    if (argc < 2 || !front_init(argv[1], GAME_SKYNET, 0)) return 1;
    ticks(5);
    press(&none.ok); press(&none.ok); ticks(30); press(&none.ok); ticks(10);
    x0 = g_cam.x; z0 = g_cam.z;
    { input_t in = none; in.fwd = 1; for (i = 0; i < 120; i++) front_tick(&in, 1.f / 60.f); }   /* walk away from the start */
    printf("walked %.0f units from the start\n", (double)(fabsf(g_cam.x - x0) + fabsf(g_cam.z - z0)));
    ok &= fabsf(g_cam.x - x0) + fabsf(g_cam.z - z0) > 50.f;
    press(&none.menu); press(&none.right); press(&none.right); press(&none.right); press(&none.ok);
    press(&none.up); press(&none.up);
    front_draw();
    if (argc > 2) {
        char p[600]; FILE *f;
        snprintf(p, sizeof p, "%s/opts2.ppm", argv[2]);
        f = fopen(p, "wb");
        if (f) { fprintf(f, "P6\n%d %d\n255\n", SCR_W, SCR_H); for (i = 0; i < SCR_W * SCR_H; i++) { uint32_t c = g_pal[g_fb[i]]; fputc((c >> 16) & 255, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); } fclose(f); }
    }
    press(&none.ok); printf("crosshair after A: %d\n", g_crosshair); ok &= g_crosshair == 0;
    press(&none.ok); printf("crosshair after A again: %d\n", g_crosshair); ok &= g_crosshair == 1;
    press(&none.down); press(&none.ok); ticks(5);
    printf("after RESTART MISSION: playing %d, %.0f units from the start\n", front_playing(), (double)(fabsf(g_cam.x - x0) + fabsf(g_cam.z - z0)));
    ok &= front_playing() && fabsf(g_cam.x - x0) + fabsf(g_cam.z - z0) < 5.f;
    printf(ok ? "OPTIONS ROWS TEST PASSED\n" : "OPTIONS ROWS TEST FAILED\n");
    return ok ? 0 : 1;
}