/* the autosave (QOL.txt S2, xn_autosave.py): mission 1 won (XN_AUTOWIN), the WELL DONE screen left with A: the
 * file xnskynetauto.sav must exist and hold mission 2; LOAD's fifth line then loads it (briefing, play).
 * The test removes its file. usage: autosave <SkyNET GAMEDATA> */
#include "xn.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static input_t none;
static void ticks(int n) { int k; for (k = 0; k < n; k++) front_tick(&none, 1.f / 60.f); }
static void press(int *field) { input_t in; memset(&in, 0, sizeof in); *(int *)((char *)&in + ((char *)field - (char *)&none)) = 1; front_tick(&in, 1.f / 60.f); ticks(2); }
int main(int argc, char **argv) {
    char p[600], tag[4]; FILE *f; int mission = -1, ok = 1, k;
    setenv("XN_AUTOWIN", "1", 1); setenv("XN_WONHOLD", "1", 1);
    if (argc < 2 || !front_init(argv[1], GAME_SKYNET, 0)) return 1;
    snprintf(p, sizeof p, "%s/../xnskynetauto.sav", argv[1]);
    remove(p);
    ticks(5);
    press(&none.ok); press(&none.ok); ticks(30); press(&none.ok);   /* into mission 1 */
    ticks(60 * 8);                                                   /* the objectives done, WELL DONE */
    printf("playing %d (0: the WELL DONE screen)\n", front_playing());
    ok &= !front_playing();
    ticks(90); press(&none.ok);                                      /* on to mission 2's briefing: the autosave */
    f = fopen(p, "rb");
    if (f) { if (fread(tag, 1, 4, f) == 4 && !memcmp(tag, "XNSV", 4)) fread(&mission, sizeof mission, 1, f); fclose(f); }
    printf("autosave file: %s, mission index %d (expected 1)\n", f ? "written" : "missing", mission);
    ok &= mission == 1;
    unsetenv("XN_AUTOWIN");
    ticks(40); press(&none.ok); ticks(10);                           /* mission 2 */
    ok &= front_playing();
    press(&none.menu); press(&none.right); press(&none.ok);          /* LOAD's page */
    for (k = 0; k < 4; k++) press(&none.down);                       /* the fifth line: AUTO */
    press(&none.ok); ticks(40); press(&none.ok); ticks(10);
    printf("playing after loading AUTO: %d\n", front_playing());
    ok &= front_playing();
    remove(p);
    printf(ok ? "AUTOSAVE TEST PASSED\n" : "AUTOSAVE TEST FAILED\n");
    return ok ? 0 : 1;
}