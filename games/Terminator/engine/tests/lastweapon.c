/* the last-weapon swap (QOL.txt quick-swap, xn_lastweapon.py): in SkyNET's mission 1 with three guns owned, the
 * next weapon twice, then the swap goes back to the gun before, and again forward; a gun no longer owned is not
 * swapped to.
 * usage: lastweapon <SkyNET GAMEDATA> */
#include "xn.h"
#include <stdio.h>
#include <string.h>
static input_t none;
static void ticks(int n) { int k; for (k = 0; k < n; k++) front_tick(&none, 1.f / 60.f); }
static void press(int *field) { input_t in; memset(&in, 0, sizeof in); *(int *)((char *)&in + ((char *)field - (char *)&none)) = 1; front_tick(&in, 1.f / 60.f); ticks(2); }
int main(int argc, char **argv) {
    int a, b, c, ok = 1;
    if (argc < 2 || !front_init(argv[1], GAME_SKYNET, 0)) return 1;
    ticks(5);
    press(&none.ok); press(&none.ok); ticks(30); press(&none.ok); ticks(10);   /* into mission 1 */
    g_pl.owned[0] = g_pl.owned[1] = g_pl.owned[2] = g_pl.owned[3] = 1;
    a = g_pl.primary;
    press(&none.last_weapon);                       /* nothing held before: no change */
    ok &= g_pl.primary == a && g_last_swaps == 0;
    press(&none.next_weapon); b = g_pl.primary;
    press(&none.next_weapon); c = g_pl.primary;
    printf("guns: start %d, next %d, next %d\n", a, b, c);
    ok &= b != a && c != b;
    press(&none.last_weapon);
    printf("last weapon: %d (expected %d)\n", g_pl.primary, b);
    ok &= g_pl.primary == b;
    press(&none.last_weapon);
    printf("again: %d (expected %d)\n", g_pl.primary, c);
    ok &= g_pl.primary == c && g_last_swaps == 2;
    g_pl.owned[b] = 0;                              /* the other gun gone: the swap does nothing */
    press(&none.last_weapon);
    ok &= g_pl.primary == c && g_last_swaps == 2;
    printf(ok ? "LAST WEAPON TEST PASSED\n" : "LAST WEAPON TEST FAILED\n");
    return ok ? 0 : 1;
}