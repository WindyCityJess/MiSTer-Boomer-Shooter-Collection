/* the volume rows of the Options page (QOL.txt "Per-category audio sliders", xn_volume.py): through the menu as a
 * player does: Start, three to the right (OPTIONS), A, six down (SOUND VOLUME), left twice (80), down (MUSIC
 * VOLUME), left five times (50), back; then both back up to 100 the same way, so that the settings file is left
 * as it was.
 * usage: volume <SkyNET GAMEDATA> */
#include "xn.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
static input_t none;
static void ticks(int n) { int k; for (k = 0; k < n; k++) front_tick(&none, 1.f / 60.f); }
static void press(int *field) { input_t in; memset(&in, 0, sizeof in); *(int *)((char *)&in + ((char *)field - (char *)&none)) = 1; front_tick(&in, 1.f / 60.f); ticks(2); }
int main(int argc, char **argv) {
    int k, ok = 1;
    float s0, m0;
    if (argc < 2 || !front_init(argv[1], GAME_SKYNET, 0)) return 1;
    ticks(5);
    press(&none.ok); press(&none.ok); ticks(30); press(&none.ok); ticks(10);   /* into mission 1 */
    s0 = g_sfx_volume; m0 = g_music_volume;
    printf("at the start: sound %.0f%%, music %.0f%%\n", s0 * 100, m0 * 100);
    press(&none.menu); press(&none.right); press(&none.right); press(&none.right); press(&none.ok);
    for (k = 0; k < 6; k++) press(&none.down);
    press(&none.left); press(&none.left);
    press(&none.down);
    for (k = 0; k < 5; k++) press(&none.left);
    printf("after the presses: sound %.0f%%, music %.0f%%\n", g_sfx_volume * 100, g_music_volume * 100);
    ok &= fabsf(g_sfx_volume - (s0 - .2f)) < .001f && fabsf(g_music_volume - (m0 - .5f)) < .001f;
    for (k = 0; k < 5; k++) press(&none.right);          /* and back: music, then sound */
    press(&none.up);
    press(&none.right); press(&none.right);
    ok &= fabsf(g_sfx_volume - s0) < .001f && fabsf(g_music_volume - m0) < .001f;
    press(&none.down); press(&none.down);                /* the rows wrap: two down from row 6 is row 0, difficulty */
    press(&none.back);
    ticks(5);
    printf("put back: sound %.0f%%, music %.0f%%\n", g_sfx_volume * 100, g_music_volume * 100);
    printf(ok ? "VOLUME TEST PASSED\n" : "VOLUME TEST FAILED\n");
    return ok ? 0 : 1;
}