/* the Options page's INVERT LOOK and STICK DEAD ZONE rows (QOL.txt C6, xn_invert_deadzone.py): through the menu.
 * Start, OPTIONS (three right, A), down five times = INVERT LOOK: A turns it on; down once = STICK DEAD ZONE: right
 * makes it 25, left twice 15. The page scrolls: with the cursor on the last row the first two rows are off the page.
 * usage: opts3 <SkyNET GAMEDATA> [out dir] */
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
    static uint8_t a[SCR_W * SCR_H];
    const char *dir = argc > 2 ? argv[2] : NULL;
    int k, ok = 1, i, diff = 0, i0, z0;
    if (argc < 2 || !front_init(argv[1], GAME_SKYNET, 0)) return 1;
    ticks(5);
    press(&none.ok); press(&none.ok); ticks(30); press(&none.ok); ticks(10);
    i0 = g_invert_look; z0 = g_dead_zone;
    press(&none.menu);
    for (k = 0; k < 3; k++) press(&none.right);
    press(&none.ok);
    front_draw(); memcpy(a, g_fb, sizeof a);
    for (k = 0; k < 5; k++) press(&none.down);
    press(&none.ok);
    printf("invert look: %d -> %d\n", i0, g_invert_look); ok &= g_invert_look == !i0;
    press(&none.down); press(&none.right);
    printf("dead zone: %d -> %d", z0, g_dead_zone); ok &= g_dead_zone == (z0 < 40 ? z0 + 5 : 40);
    press(&none.left); press(&none.left);
    printf(" -> %d\n", g_dead_zone); ok &= g_dead_zone == (z0 >= 10 ? z0 - 5 : 5);
    front_draw(); shot(dir, "opts3a");
    for (k = 0; k < 5; k++) press(&none.down);   /* to the last row: the page has scrolled */
    front_draw(); shot(dir, "opts3b");
    for (i = SCR_W * 50; i < SCR_W * 70; i++) diff += a[i] != g_fb[i];
    printf("the page's first rows differ in %d pixels with the cursor on the last row (it scrolled)\n", diff); ok &= diff > 100;
    g_invert_look = i0; g_dead_zone = z0;
    printf(ok ? "INVERT AND DEAD ZONE TEST PASSED\n" : "INVERT AND DEAD ZONE TEST FAILED\n");
    return ok ? 0 : 1;
}
