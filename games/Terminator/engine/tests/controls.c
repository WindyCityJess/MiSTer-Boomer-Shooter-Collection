/* the CONTROLS page (QOL.txt C1, xn_controls.py): through the menu. Start, OPTIONS (three right, A), down seven
 * times = CONTROLS, A opens the page; right on the first row gives R the next action (OPEN / USE instead of FIRE),
 * down and left gives B the action before its own (FIRE); up twice from the first row = RESET, A puts the house
 * layout back; Start returns to the Options page.
 * usage: controls <SkyNET GAMEDATA> [out dir] */
#include "xn.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static input_t none;
static void ticks(int n) { int k; for (k = 0; k < n; k++) front_tick(&none, 1.f / 60.f); }
static void press(int *field) { input_t in; memset(&in, 0, sizeof in); *(int *)((char *)&in + ((char *)field - (char *)&none)) = 1; front_tick(&in, 1.f / 60.f); ticks(2); }
static void shot(const char *dir, const char *name) {
    char p[600]; FILE *f; int i;
    if (!dir) return;
    snprintf(p, sizeof p, "%s/%s.ppm", dir, name);
    f = fopen(p, "wb");
    if (f) { fprintf(f, "P6\n%d %d\n255\n", SCR_W, SCR_H); for (i = 0; i < SCR_W * SCR_H; i++) { uint32_t c = g_pal[g_fb[i]]; fputc((c >> 16) & 255, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); } fclose(f); }
}
int main(int argc, char **argv) {
    static const int house[8] = { 1, 2, 3, 4, 5, 6, 7, 1 };
    const char *dir = argc > 2 ? argv[2] : NULL;
    int k, ok = 1, kept[8];
    if (argc < 2 || !front_init(argv[1], GAME_SKYNET, 0)) return 1;
    ticks(5);
    press(&none.ok); press(&none.ok); ticks(30); press(&none.ok); ticks(10);
    memcpy(kept, g_bind, sizeof kept);
    memcpy(g_bind, house, sizeof house);
    press(&none.menu);
    for (k = 0; k < 3; k++) press(&none.right);
    press(&none.ok);
    for (k = 0; k < 7; k++) press(&none.down);
    front_draw(); shot(dir, "controls0");
    press(&none.ok);
    press(&none.right);
    printf("R: action %d (2 = open / use)\n", g_bind[0]); ok &= g_bind[0] == 2;
    press(&none.down); press(&none.left);
    printf("B: action %d (1 = fire)\n", g_bind[1]); ok &= g_bind[1] == 1;
    front_draw(); shot(dir, "controls1");
    press(&none.up); press(&none.up);
    press(&none.ok);
    printf("after RESET: %d %d %d %d %d %d %d %d\n", g_bind[0], g_bind[1], g_bind[2], g_bind[3], g_bind[4], g_bind[5], g_bind[6], g_bind[7]);
    ok &= !memcmp(g_bind, house, sizeof house);
    front_draw(); shot(dir, "controls2");
    press(&none.menu);
    memcpy(g_bind, kept, sizeof kept);
    printf(ok ? "CONTROLS TEST PASSED\n" : "CONTROLS TEST FAILED\n");
    return ok ? 0 : 1;
}
