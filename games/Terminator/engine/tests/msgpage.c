/* the menu page's message pages (QOL.txt N6): three radio messages are kept; the fire button on the menu page steps
 * from the newest to the older two and round again. Three messages are put in the box by hand, the menu opened, and
 * the page drawn after each press of fire: the heading must say MESSAGE n OF 3 and the box must change.
 * usage: msgpage <SkyNET GAMEDATA> [out dir] */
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
    static uint8_t a[3][SCR_W * SCR_H];
    int i, k, ok = 1, d01 = 0, d12 = 0, d20 = 0;
    const char *dir = argc > 2 ? argv[2] : NULL;
    if (argc < 2 || !front_init(argv[1], GAME_SKYNET, 0)) return 1;
    ticks(5);
    press(&none.ok); press(&none.ok); ticks(30); press(&none.ok); ticks(10);
    msg_box("FIRST MESSAGE: THE OLDEST OF THE THREE.");
    msg_box("SECOND MESSAGE: THE ONE IN THE MIDDLE.");
    msg_box("THIRD MESSAGE: THE NEWEST, SHOWN FIRST.");
    ok &= !strncmp(msg_last(0), "THIRD", 5) && !strncmp(msg_last(1), "SECOND", 6) && !strncmp(msg_last(2), "FIRST", 5);
    printf("kept: \"%.20s\" / \"%.20s\" / \"%.20s\"\n", msg_last(0), msg_last(1), msg_last(2));
    press(&none.menu);
    for (k = 0; k < 3; k++) {
        char nm[32];
        front_draw(); memcpy(a[k], g_fb, sizeof a[k]);
        snprintf(nm, sizeof nm, "msgpage%d", k + 1); shot(dir, nm);
        press(&none.fire);
    }
    front_draw();
    for (i = SCR_W * 116; i < SCR_W * 158; i++) { d01 += a[0][i] != a[1][i]; d12 += a[1][i] != a[2][i]; d20 += a[2][i] != a[0][i]; }
    for (i = SCR_W * 116, k = 0; i < SCR_W * 158; i++) k += g_fb[i] != a[0][i];
    printf("message box pixels that differ: page 1/2 %d, 2/3 %d, 3/1 %d; after the third press against page 1: %d\n", d01, d12, d20, k);
    ok &= d01 > 50 && d12 > 50 && d20 > 50 && k == 0;
    printf(ok ? "MESSAGE PAGES TEST PASSED\n" : "MESSAGE PAGES TEST FAILED\n");
    return ok ? 0 : 1;
}
