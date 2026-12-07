// Fate on the MiSTer: the inventory panel. draw_inventory_panel (0x11628: tile 0x82d at the top
// of the screen, a six-by-six grid of the parts the player picked up seen one row at a time
// through the panel's window, the scroll arrows, the cell under the cursor lit, a part held at
// the cursor, two parts of one group put together) and the release of a held part out of the
// panel into the world (update_mouse_held_sprite 0x111a1). The demo drives it with the mouse
// (cursor_mode, toggled by Enter; the left button picks up and puts down, D held takes a part
// off, the right button closes); on the pad the d-pad moves the cursor from cell to cell and
// the rows scroll through the window as the mouse at its edge did. (WindyCityJess, written with
// AI assistance, 2026-12-07)

#include "fate.h"

// the groups of parts (item_groups 0x3e14): each holds up to seven tiles at the bit masks of
// the parts they are made of, 1, 2 and 4 the single parts; the whole of group 0 is the third gun
static const short kItemGroups[6][8] = {
    { 0, 644, 645, 0, 643, 0, 646, 671 },
    { 0, 394, 396, 395, 388, 0, 0, 399 },
    { 0, 394, 388, 0, 389, 402, 0, 401 },
    { 0, 474, 458, 511, 442, 0, 490, 527 },
    { 0 }, { 0 },
};

static short invScroll = 68;            // inventory_scroll: -0x5c..0x44, the row in the window
static short heldItem;                  // held_item (held_sprite_type): the part at the cursor
static short origRow, origCol, origItem; // original_row/column/item: where it came from
static short curRow, curCol;            // the pad's cursor: the cell it is on
static int okWas, backWas, takeWas, moveWas, selectDown, selectClock, selectHeld;

// the cursor of the demo (map_x, map_scale_or_y: 79..247, 91..110); the row in the window is at 99
static int cursor_x(void) { return 0x54 + 0x1f * curCol; }
static int cursor_y(void) { return 99; }

// the tile two parts make: the held part and the part of a cell of the same group, no bit of
// one in the other (.check_highlight_group)
static short combine_parts(short held, short cell)
{
    int g, a, b;
    if (!held || !cell) return 0;
    for (g = 0; g <= 5; g++)
        for (a = 1; a <= 7; a++) {
            if (kItemGroups[g][a] != held) continue;
            for (b = 1; b <= 7; b++)
                if (kItemGroups[g][b] == cell && (a | b) == (a ^ b) && kItemGroups[g][a | b])
                    return kItemGroups[g][a | b];
        }
    return 0;
}

// The panel is drawn in the coordinates of a 320x200 screen (stat 2 + 8); on the MiSTer at the top
// of a screen of more than 200 lines, as the demo has it at the top of its 640x480 one
#ifdef MISTER_HYBRID
#define PANELSTAT (2 + 8 + ROTATESPRITE_TOP)
#else
#define PANELSTAT (2 + 8)
#endif
static void draw_panel_tile(int x, int y, short tile)
{
    rotatesprite(x << 16, y << 16, 65536, 0, tile, 0, 0, PANELSTAT + 16, 0, 0, xdim - 1, ydim - 1);
}

// the grid's window: x 60..253, y 12..44 of the 320x200 screen (.default_width). The demo's
// stat-2 coordinates are relative to the middle of the clip window (157.5, 29), so a cell at
// (x, y) of the demo is at (x - 2.5, y - 71) of the screen
static void grid_window(int *x1, int *y1, int *x2, int *y2)
{
    *x1 = scale(60, xdim, 320); *x2 = scale(254, xdim, 320) - 1;
#ifdef MISTER_HYBRID
    *y1 = 12; *y2 = 44;   // a line of the 320x200 picture is a line of the screen
#else
    *y1 = scale(12, ydim, 200); *y2 = scale(45, ydim, 200) - 1;
#endif
}

static void draw_grid_tile(int x, int y, int zoom, short tile)
{
    int x1, y1, x2, y2;
    grid_window(&x1, &y1, &x2, &y2);
    rotatesprite((x << 16) - (5 << 15), (y - 71) << 16, zoom, 0, tile, 0, 0, PANELSTAT, x1, y1, x2, y2);
}

void draw_inventory_panel(void)
{
    int r, c, rowy, hovered = 0, up = 0, down = 0, scrollrow;
    unsigned char mask = 0;

    if (!gCursorMode) return;
    draw_panel_tile(0x3d, 4, 0x82d);
    // a mask of the occupied rows, the scroll arrows
    for (r = 0; r <= 5; r++)
        for (c = 0; c <= 5; c++)
            if (gInventoryGrid[r][c]) mask |= (unsigned char)(1 << r);
    scrollrow = klabs((invScroll + 0x5c) / 5 - 0x20) / 6;
    if (mask) {
        int bit = 1 << scrollrow, rest = ~bit & mask;
        down = rest > bit;
        up = (rest << scrollrow) > 1 && scrollrow != 0;
    }
    if (up) draw_panel_tile(0x98, 4, 0x17d);
    if (down) draw_panel_tile(0x98, 0x2d, 0x17e);
    // the cells: the one under the cursor lit (0x186 where the held part goes with its part)
    for (r = 0, rowy = 0x1f; r <= 5; r++, rowy += 0x20) {
        int colx;
        for (c = 0, colx = 0x54; c <= 5; c++, colx += 0x1f) {
            short item = gInventoryGrid[r][c], tile = 0x190;
            if (klabs(cursor_y() - (rowy + invScroll)) < 0x11 && klabs(cursor_x() - colx) < 0x10) {
                tile = combine_parts(heldItem, item) ? 0x186 : 0x17c;
                hovered = 1;
            }
            draw_grid_tile(colx, rowy + invScroll, 65536, tile);
            if (item) draw_grid_tile(colx, rowy + invScroll, 0x7fff, item);
        }
    }
    (void)hovered;
    if (heldItem) draw_grid_tile(cursor_x(), cursor_y(), 0x7fff, heldItem);
    draw_grid_tile(cursor_x(), cursor_y(), 0x7fff, 0x174);
}

// .check_held_item: the button pressed over a cell takes its part; with D held (the pad's X) a
// part comes off a part made of several, the rest staying in the cell
static void pick_up(int takeapart)
{
    short *cell = &gInventoryGrid[curRow][curCol];
    int g, a, j;

    play_sound(0xb, 0, 0, 0);
    origRow = curRow; origCol = curCol; origItem = *cell;
    if (!takeapart) { heldItem = *cell; *cell = 0; return; }
    if (!*cell) return;
    for (g = 0; g <= 5; g++)
        for (a = 1; a <= 7; a++) {
            if (kItemGroups[g][a] != *cell) continue;
            if (a == 1 || a == 2 || a == 4) return;       // a single part
            for (j = a - 1; j > 0; j--)                    // the largest part below it
                if (kItemGroups[g][j] && (j | a) == a) {
                    *cell = kItemGroups[g][j];
                    heldItem = kItemGroups[g][j ^ a];
                    return;
                }
            return;
        }
}

// .release_button: into an empty cell; onto its other part, the two become one (the third
// gun, 0x29f, goes into the hand: fifty shots); elsewhere back where it came from
static void put_down(void)
{
    short *cell = &gInventoryGrid[curRow][curCol];
    short made = combine_parts(heldItem, *cell);

    if (!heldItem) return;
    if (!*cell) { *cell = heldItem; play_sound(0xd, 0, 0, 0); }
    else if (made == 0x29f) {
        *cell = 0;
        gItemStock[3] += 0x32;
        gItemEnabled[3] = 1;
        gSelection = 3;
        select_item(3);
    } else if (made) { play_sound(0xc, 0, 0, 0); *cell = made; }
    else {
        play_sound(0xe, 0, 0, 0);
        gInventoryGrid[origRow][origCol] = origItem;
    }
    heldItem = 0;
}

// a held part goes back to its cell (the pad's Back)
static void put_back(void)
{
    if (!heldItem) return;
    play_sound(0xe, 0, 0, 0);
    if (!gInventoryGrid[origRow][origCol]) gInventoryGrid[origRow][origCol] = heldItem;
    else gInventoryGrid[origRow][origCol] = origItem;
    heldItem = 0;
}

// update_mouse_held_sprite: the panel closed with a part held drags it out in front of the
// player; let go, it flies on with the motion it had (zvel -220) and falls (the moving sprites).
// The pad lets go at once: the part is thrown a step ahead.
static void throw_out(void)
{
    fateplayer_t *pl = &gPlayer[gLocalPlayer];
    int type = lookup_type_index(heldItem), pos[3], ox, oy, dx, dy;
    short s;

    heldItem = 0;
    if (type < 0 || pl->sect < 0) return;
    pos[0] = pl->x; pos[1] = pl->y; pos[2] = pl->z;
    s = spawn_template_sprite((short)type, pos, pl->sect);
    if (s < 0) return;
    move_sprite(s, sintable[(pl->ang + 512) & 2047] << 8, sintable[pl->ang & 2047] << 8, 0, 1024, 1024, 0);
    ox = sprite[s].x; oy = sprite[s].y;
    dx = pl->x + ((sintable[(pl->ang + 512) & 2047] * 0x400) >> 14) - ox;
    dy = pl->y + ((sintable[pl->ang & 2047] * 0x400) >> 14) - oy;
    move_sprite(s, dx << 13, dy << 13, 0, 1024, 1024, 0);
    sprite[s].xvel = (short)((sprite[s].x - ox) << 4);
    sprite[s].yvel = (short)((sprite[s].y - oy) << 4);
    sprite[s].zvel = -220;
    add_listed_sprite(s);
}

static void close_panel(void)
{
    if (heldItem) throw_out();
    gCursorMode = 0;
}

// the panel's buttons and the d-pad, every frame of the game (fate.c). The MiSTer's Menu OK picks
// up and puts down, X takes a part off, Menu Back puts a held part back or closes the panel,
// Select (a tap) opens and closes it; on the PC Space, Left Alt (or D held), Backspace and Enter.
// Select held is the map (the demo's Tab), so the pad's eight buttons keep the demo's map too.
void inventory_input(void)
{
    int ok, back, take, move = 0, sel;

    // Select: scan code 0x5c (patch_fatepad.py): a tap opens or closes the panel, held 0.4 s the map
    sel = keystatus[0x5c] != 0;
    if (sel && !selectDown) { selectDown = 1; selectClock = totalclock; selectHeld = 0; }
    if (sel && selectDown && !selectHeld && totalclock - selectClock >= FATE_TICRATE * 2 / 5) {
        selectHeld = 1;
        keystatus[gKeys[15]] = 1;          // K_MAPMODE (Tab): collect_input's edge cycles the map
    }
    if (!sel && selectDown) {
        selectDown = 0;
        if (selectHeld) keystatus[gKeys[15]] = 0;
        else if (gCursorMode) close_panel();
        else gCursorMode = 1;
    }
    // the demo's Enter (K_INVENTORY)
    if (keystatus[gKeys[20]]) {
        keystatus[gKeys[20]] = 0;
        if (gCursorMode) close_panel(); else gCursorMode = 1;
    }
    if (!gCursorMode) { okWas = backWas = takeWas = 1; moveWas = 0xf; return; }
    if (gPlayer[gLocalPlayer].health < 0) { close_panel(); return; }

    ok = keystatus[0x39] != 0;
    back = keystatus[0x0e] != 0;
    take = keystatus[0x38] != 0;
#ifdef MISTER_HYBRID
    // the MiSTer menu's OK and Back (joyb bits 0 and 1): on most pads the A and B the game also
    // jumps and uses with, so Space (B) is not the confirm here
    ok = (joyb & 1) != 0;
    back = (joyb & 2) != 0;
#endif
    if (keystatus[0xcb]) move |= 1;
    if (keystatus[0xcd]) move |= 2;
    if (keystatus[0xc8]) move |= 4;
    if (keystatus[0xd0]) move |= 8;
    if ((move & 1) && !(moveWas & 1) && curCol > 0) { curCol--; play_sound(2, 0, 0, 0); }
    if ((move & 2) && !(moveWas & 2) && curCol < 5) { curCol++; play_sound(2, 0, 0, 0); }
    if ((move & 4) && !(moveWas & 4) && curRow > 0) { curRow--; play_sound(2, 0, 0, 0); }
    if ((move & 8) && !(moveWas & 8) && curRow < 5) { curRow++; play_sound(2, 0, 0, 0); }
    moveWas = move;
    if (ok && !okWas) {
        if (heldItem) put_down();
        else pick_up(keystatus[gKeys[23]] != 0);   // K_DISASSEMBLE (D) held
    }
    if (take && !takeWas && !heldItem) pick_up(1);
    if (back && !backWas) {
        if (heldItem) put_back();
        else gCursorMode = 0;
    }
    okWas = ok; backWas = back; takeWas = take;
    // the rows scroll through the window to the cursor's (the demo: two units a frame with the
    // mouse at the window's edge; the pad's rows are a whole row at a time, so a little faster)
    {
        int target = 68 - 32 * curRow;
        if (invScroll < target) { invScroll += 4; if (invScroll > target) invScroll = (short)target; }
        if (invScroll > target) { invScroll -= 4; if (invScroll < target) invScroll = (short)target; }
    }
}

// the keys the panel takes from the play while it is open (fplayer.c): the arrows move its cursor
int inventory_owns_key(int scancode)
{
    if (!gCursorMode) return 0;
    return scancode == 0xc8 || scancode == 0xd0 || scancode == 0xcb || scancode == 0xcd;
}

// a new game, a loaded one: the panel closed, nothing held
void inventory_reset(void)
{
    gCursorMode = 0;
    heldItem = 0;
    curRow = curCol = 0;
    invScroll = 68;
}

// the host build's test hook: FATE_GIVE_PARTS="643,644,645" puts parts into the first cells
void inventory_debug_give(void)
{
    const char *p = getenv("FATE_GIVE_PARTS");
    int n = 0;
    while (p && *p && n < 36) {
        gInventoryGrid[n / 6][n % 6] = (short)strtol(p, (char **)&p, 0);
        n++;
        if (*p == ',') p++;
        else break;
    }
}
