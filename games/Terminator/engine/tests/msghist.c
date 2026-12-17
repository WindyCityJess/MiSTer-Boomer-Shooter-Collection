/* the message history (QOL.txt N6, xn_msghist.py): at gate 403 of SkyNET mission 1 the radio message "Found the
 * complex..." is typed into the panel box; it must be kept as the last message (the menu page shows it: see the
 * picture written with an out dir).
 * usage: XN_PLACE=403 msghist <SkyNET GAMEDATA> [out dir] */
#include "xn.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static input_t none;
static void ticks(int n) { int k; for (k = 0; k < n; k++) front_tick(&none, 1.f / 60.f); }
static void press(int *field) { input_t in; memset(&in, 0, sizeof in); *(int *)((char *)&in + ((char *)field - (char *)&none)) = 1; front_tick(&in, 1.f / 60.f); ticks(2); }
int main(int argc, char **argv) {
    static uint8_t a[SCR_W * SCR_H];
    int i, diff = 0, ok;
    setenv("XN_PLACE", "403", 1);
    if (argc < 2 || !front_init(argv[1], GAME_SKYNET, 0)) return 1;
    ticks(5);
    press(&none.ok); press(&none.ok); ticks(30); press(&none.ok); ticks(10);
    press(&none.menu); front_draw(); memcpy(a, g_fb, sizeof a); press(&none.menu);   /* the menu page before any message */
    printf("before: last message \"%.40s\"\n", msg_last(0));
    ok = 1;   /* (the message comes as soon as the player stands at the gate, so it may already be there) */
    ticks(120);
    printf("after:  last message \"%.60s\"\n", msg_last(0));
    ok &= strstr(msg_last(0), "complex") != NULL;
    press(&none.menu); front_draw();
    for (i = SCR_W * 116; i < SCR_W * 158; i++) diff += a[i] != g_fb[i];
    printf("menu page: %d pixels of the message box differ\n", diff);
    if (argc > 2) {
        char p[600]; FILE *f;
        snprintf(p, sizeof p, "%s/msghist.ppm", argv[2]);
        f = fopen(p, "wb");
        if (f) { fprintf(f, "P6\n%d %d\n255\n", SCR_W, SCR_H); for (i = 0; i < SCR_W * SCR_H; i++) { uint32_t c = g_pal[g_fb[i]]; fputc((c >> 16) & 255, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); } fclose(f); }
    }
    printf(ok ? "MESSAGE HISTORY TEST PASSED\n" : "MESSAGE HISTORY TEST FAILED\n");
    return ok ? 0 : 1;
}