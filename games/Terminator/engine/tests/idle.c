/* idle at the start of SkyNET's mission 1: the health every five seconds for a minute, nobody playing.
 * usage: idle <SkyNET GAMEDATA> */
#include "xn.h"
#include <stdio.h>
#include <string.h>
static input_t none;
static void ticks(int n) { int k; for (k = 0; k < n; k++) front_tick(&none, 1.f / 60.f); }
static void press(int *field) { input_t in; memset(&in, 0, sizeof in); *(int *)((char *)&in + ((char *)field - (char *)&none)) = 1; front_tick(&in, 1.f / 60.f); ticks(2); }
int main(int argc, char **argv) {
    int k;
    if (argc < 2 || !front_init(argv[1], GAME_SKYNET, 0)) return 1;
    ticks(5);
    press(&none.ok); press(&none.ok); ticks(30); press(&none.ok); ticks(10);
    printf("difficulty %d, map %d\n", g_difficulty, g_mapnum);
    for (k = 0; k <= 12; k++) { printf("%2d s: health %.0f armour %.2f\n", k * 5, g_pl.health, g_pl.armour); ticks(300); }
    return 0;
}