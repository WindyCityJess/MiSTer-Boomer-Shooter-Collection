/* the save slots page (QOL.txt "Multiple save slots with metadata", xn_slots.py): through the menu as a player
 * does. Into mission 1, Start, SAVE (two right, A), down twice (slot 3), A; then LOAD (Start, one right, A): slot 3
 * is still chosen, A loads it and the briefing follows. The file written is xnskynet3.sav next to the game data,
 * the first slot's file is not touched; the test removes its file.
 * usage: slots <SkyNET GAMEDATA> */
#include "xn.h"
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
static input_t none;
static void ticks(int n) { int k; for (k = 0; k < n; k++) front_tick(&none, 1.f / 60.f); }
static void press(int *field) { input_t in; memset(&in, 0, sizeof in); *(int *)((char *)&in + ((char *)field - (char *)&none)) = 1; front_tick(&in, 1.f / 60.f); ticks(2); }
int main(int argc, char **argv) {
    char p3[600], p1[600];
    struct stat a, b;
    int ok = 1, had1, has1;
    if (argc < 2 || !front_init(argv[1], GAME_SKYNET, 0)) return 1;
    snprintf(p3, sizeof p3, "%s/../xnskynet3.sav", argv[1]);
    snprintf(p1, sizeof p1, "%s/../xnskynet.sav", argv[1]);
    remove(p3);
    had1 = !stat(p1, &a);
    ticks(5);
    press(&none.ok); press(&none.ok); ticks(30); press(&none.ok); ticks(10);   /* into mission 1 */
    ok &= front_playing();
    printf("playing: %d\n", front_playing());
    press(&none.menu); press(&none.right); press(&none.right); press(&none.ok);   /* SAVE: the slots page */
    press(&none.down); press(&none.down); press(&none.ok);                         /* slot 3 */
    ok &= !stat(p3, &b);
    printf("slot 3's file written: %d (%ld bytes)\n", !stat(p3, &b), !stat(p3, &b) ? (long)b.st_size : 0L);
    has1 = !stat(p1, &b);
    ok &= had1 == has1 && (!had1 || (a.st_mtime == b.st_mtime && a.st_size == b.st_size));
    printf("slot 1's file as before: %d\n", had1 == has1 && (!had1 || (a.st_mtime == b.st_mtime && a.st_size == b.st_size)));
    press(&none.menu);                                                              /* back to the game */
    ok &= front_playing();
    ticks(120);
    press(&none.menu); press(&none.right); press(&none.ok);                        /* LOAD: the slots page */
    ok &= !front_playing();
    press(&none.ok);                                                                /* slot 3 still chosen: load, briefing */
    ticks(30); press(&none.ok); ticks(10);
    ok &= front_playing();
    printf("playing after the load: %d\n", front_playing());
    remove(p3);
    printf(ok ? "SLOTS TEST PASSED\n" : "SLOTS TEST FAILED\n");
    return ok ? 0 : 1;
}