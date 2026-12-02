// Rock'n Shaolin on the MiSTer: a small menu over the game (Esc or the pad's Menu): go on, save,
// load, back to the title, quit. The game's own choices (character, difficulty, sound) are rooms
// of the hub map. (WindyCityJess, written with AI assistance)
#include "lsp.h"
#include <stdio.h>

static int menuopen, item;
static const char *const items[] = { "Continue", "Save game", "Load game", "Back to the title", "Quit" };
#define NITEMS 5

void lsp_menu_open(void)
{
    if (lsp_screen != SCREEN_GAME) return;
    menuopen = 1;
    item = 0;
    lsp_music_pause(1);
}

int lsp_menu_isopen(void) { return menuopen; }

static void close_(void)
{
    menuopen = 0;
    lsp_music_pause(0);
    gameclock = totalclock;
}

void lsp_menu_frame(void)
{
    int i, y = 60, ok, back;
    char buf[64];

    if (!menuopen) return;
    ok = lsp_keypressed(0x1c) || lsp_keypressed(0x39) || lsp_padpressed(2) || lsp_padpressed(1);   // Enter, Space, the pad's Jump or Open
    back = lsp_keypressed(0x01) || lsp_padpressed(7);                                              // Esc, Menu
    if (lsp_keypressed(0xc8)) item = (item + NITEMS - 1) % NITEMS;
    if (lsp_keypressed(0xd0)) item = (item + 1) % NITEMS;
    if (back) { close_(); return; }
    if (ok) {
        switch (item) {
        case 0: close_(); return;
        case 1:
            if (lsp_savegame(0) == 0) viewSetMessage("Game saved");
            else viewSetMessage("Could not save");
            close_(); return;
        case 2:
            if (lsp_loadgame(0) == 0) viewSetMessage("Game loaded");
            else viewSetMessage("No saved game");
            close_(); return;
        case 3:
            menuopen = 0;
            lsp_music_pause(0);
            lsp_setscreen(SCREEN_INTRO);
            return;
        case 4:
            lsp_quit = 1;
            return;
        }
    }
    rotatesprite(160 << 16, 100 << 16, 65536, 0, 611, 64, 0, 1 | 2 | 8 | 32, 0, 0, xdim - 1, ydim - 1);
    lsp_textcenter(40, "Rock'n Shaolin", 70, 1);
    for (i = 0; i < NITEMS; i++) {
        sprintf(buf, "%s%s", i == item ? "> " : "  ", items[i]);
        lsp_text(110, y, buf, i == item ? 70 : 4, 0, 1);
        y += 12;
    }
    if (lsp_saveexists(0)) lsp_text(110, y + 8, "One saved game", 120, 0, 1);
}
