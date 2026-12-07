// Fate on the MiSTer: the saved games. The demo's save and load menus keep ten slot names
// (svgmnms.sav, 10 x 17 bytes) and a 320x200 picture of the view for each slot (sss.g00 ..
// sss.g09, 64000 bytes), but save nothing else ("UNTIL LOAD AND SAVE GAME ARE ENABLED"); its
// write_game_data/read_game_data dump the game's globals field by field. The port does the
// same with its own state: after the picture, "FATESAV1", the length and a checksum, then the
// board (sectors, walls, the sprites in use and the engine's sprite lists) and each file's state
// (the *_state functions). The same functions keep a copy of the state as it is before the
// first board, which a new game starts from. (WindyCityJess, written with AI assistance,
// 2026-12-07)

#include "fate.h"

#define SAVE_MAGIC "FATESAV1"
#define PREVIEW_SIZE 64000

static unsigned char *gBuf;
static unsigned char *gDefaults;   // the game's state before the first board (app_main), the start of every new game
static int gDefaultsLen;
static int gBufLen, gBufPos, gBufCap, gReading, gBad;

static void io_mem(void *p, int n)
{
    if (n <= 0) return;
    if (gReading) {
        if (gBufPos + n > gBufLen) { gBad = 1; gBufPos += n; return; }
        memcpy(p, gBuf + gBufPos, n);
    } else {
        if (gBufPos + n > gBufCap) {
            int cap = gBufCap ? gBufCap : 65536;
            unsigned char *b;
            while (cap < gBufPos + n) cap *= 2;
            b = (unsigned char *)realloc(gBuf, cap);
            if (!b) { gBad = 1; return; }
            gBuf = b; gBufCap = cap;
        }
        memcpy(gBuf + gBufPos, p, n);
        if (gBufPos + n > gBufLen) gBufLen = gBufPos + n;
    }
    gBufPos += n;
}

// the board: the engine's arrays as the game left them
static void engine_state(fate_io_t io)
{
    int i, n = 0;
    short idx;

    io(&numsectors, sizeof numsectors);
    io(&numwalls, sizeof numwalls);
    if (numsectors < 0 || numsectors > MAXSECTORS || numwalls < 0 || numwalls > MAXWALLS) { gBad = 1; return; }
    io(sector, numsectors * (int)sizeof(sectortype));
    io(wall, numwalls * (int)sizeof(walltype));
    if (!gReading)
        for (i = 0; i < MAXSPRITES; i++) if (sprite[i].statnum < MAXSTATUS) n++;
    io(&n, sizeof n);
    if (gReading) {
        if (n < 0 || n > MAXSPRITES) { gBad = 1; return; }
        for (i = 0; i < MAXSPRITES; i++) { sprite[i].statnum = MAXSTATUS; sprite[i].sectnum = MAXSECTORS; }
        for (i = 0; i < n; i++) {
            io(&idx, sizeof idx);
            if (idx < 0 || idx >= MAXSPRITES) { gBad = 1; return; }
            io(&sprite[idx], sizeof(spritetype));
        }
    } else
        for (i = 0; i < MAXSPRITES; i++)
            if (sprite[i].statnum < MAXSTATUS) { idx = (short)i; io(&idx, sizeof idx); io(&sprite[i], sizeof(spritetype)); }
    io(headspritesect, sizeof headspritesect);
    io(headspritestat, sizeof headspritestat);
    io(prevspritesect, sizeof prevspritesect);
    io(prevspritestat, sizeof prevspritestat);
    io(nextspritesect, sizeof nextspritesect);
    io(nextspritestat, sizeof nextspritestat);
    io(show2dsector, sizeof show2dsector);
    io(show2dwall, sizeof show2dwall);
    io(show2dsprite, sizeof show2dsprite);
    io(&randomseed, sizeof randomseed);
}

static void game_state(fate_io_t io)
{
    fseq_state(io);
    fsector_state(io);
    fboard_state(io);
    factor_state(io);
    fweapon_state(io);
    fplayer_state(io);
}

// the layout of the state: a save of another build of the port with other fields is refused
static unsigned int state_layout(void)
{
    return (unsigned int)gDefaultsLen * 4096u + (unsigned int)(sizeof(sectortype) + sizeof(walltype) * 64 + sizeof(spritetype) * 4096);
}

static unsigned int checksum(const unsigned char *p, int n)
{
    unsigned int h = 2166136261u;
    while (n-- > 0) h = (h ^ *p++) * 16777619u;
    return h;
}


void fate_snapshot_defaults(void)
{
    gReading = 0; gBad = 0; gBufPos = gBufLen = 0;
    game_state(io_mem);
    free(gDefaults);
    gDefaults = (unsigned char *)malloc(gBufLen);
    if (gDefaults) { memcpy(gDefaults, gBuf, gBufLen); gDefaultsLen = gBufLen; }
}

void fate_restore_defaults(void)
{
    unsigned char *keep = gBuf;
    int keeplen = gBufLen;
    if (!gDefaults) return;
    gBuf = gDefaults; gBufLen = gDefaultsLen; gBufPos = 0; gReading = 1; gBad = 0;
    game_state(io_mem);
    gBuf = keep; gBufLen = keeplen; gReading = 0;
}

static void slot_filename(char *buf, int size, int slot) { snprintf(buf, size, "sss.g%02d", slot); }

// the slot's picture: the preview tile (fmenu.c renders the view into it), 200 x 320 as the
// engine renders into a tile, 64000 bytes as the demo's files
int fate_save_game(int slot, const char *name)
{
    char path[32];
    FILE *f;
    unsigned int len, sum, clock = (unsigned int)totalclock, layout = state_layout();
    const unsigned char *pic = (const unsigned char *)fate_preview_pixels();
    static const unsigned char blank[PREVIEW_SIZE];
    (void)name;

    gReading = 0; gBad = 0; gBufPos = gBufLen = 0;
    io_mem(&clock, sizeof clock);
    io_mem(&layout, sizeof layout);
    engine_state(io_mem);
    game_state(io_mem);
    if (gBad) return 0;
    slot_filename(path, sizeof path, slot);
    f = fopen(path, "wb");
    if (!f) { buildprintf("fate: save: cannot write %s\n", path); return 0; }
    len = (unsigned int)gBufLen;
    sum = checksum(gBuf, gBufLen);
    fwrite(pic ? pic : blank, 1, PREVIEW_SIZE, f);
    fwrite(SAVE_MAGIC, 1, 8, f);
    fwrite(&len, 4, 1, f);
    fwrite(&sum, 4, 1, f);
    fwrite(gBuf, 1, gBufLen, f);
    if (fclose(f) != 0) return 0;
    buildprintf("fate: saved slot %d to %s (%u bytes of state)\n", slot, path, len);
    return 1;
}

int fate_save_exists(int slot)
{
    char path[32], magic[8];
    FILE *f;
    int ok;
    slot_filename(path, sizeof path, slot);
    f = fopen(path, "rb");
    if (!f) return 0;
    ok = fseek(f, PREVIEW_SIZE, SEEK_SET) == 0 && fread(magic, 1, 8, f) == 8 && !memcmp(magic, SAVE_MAGIC, 8);
    fclose(f);
    return ok;
}

// the slot's picture into buf (64000 bytes); 0 without one
int fate_read_preview(int slot, unsigned char *buf)
{
    char path[32];
    FILE *f;
    int ok;
    slot_filename(path, sizeof path, slot);
    f = fopen(path, "rb");
    if (!f) return 0;
    ok = fread(buf, 1, PREVIEW_SIZE, f) == PREVIEW_SIZE;
    fclose(f);
    return ok;
}

int fate_load_game(int slot)
{
    char path[32], magic[8];
    FILE *f;
    unsigned int len = 0, sum = 0, clock, layout = 0;
    unsigned char *data;
    int i;

    slot_filename(path, sizeof path, slot);
    f = fopen(path, "rb");
    if (!f) return 0;
    if (fseek(f, PREVIEW_SIZE, SEEK_SET) != 0 || fread(magic, 1, 8, f) != 8 || memcmp(magic, SAVE_MAGIC, 8) ||
        fread(&len, 4, 1, f) != 1 || fread(&sum, 4, 1, f) != 1 || len > (64u << 20)) {
        fclose(f);
        buildprintf("fate: load: %s is not a saved game of the port\n", path);
        return 0;
    }
    data = (unsigned char *)malloc(len ? len : 1);
    if (!data || fread(data, 1, len, f) != len || checksum(data, (int)len) != sum) {
        fclose(f); free(data);
        buildprintf("fate: load: %s is damaged\n", path);
        return 0;
    }
    fclose(f);
    {
        unsigned char *keep = gBuf;
        int keeplen = gBufLen;
        gBuf = data; gBufLen = (int)len; gBufPos = 0; gReading = 1; gBad = 0;
        io_mem(&clock, sizeof clock);
        io_mem(&layout, sizeof layout);
        if (layout == state_layout()) {
            engine_state(io_mem);
            game_state(io_mem);
        } else
            gBad = 2;
        gBuf = keep; gBufLen = keeplen; gReading = 0;
    }
    free(data);
    if (gBad) { buildprintf("fate: load: %s %s\n", path, gBad == 2 ? "is of another build of the port" : "is damaged"); return 0; }
    // the step's interpolation starts where the sprites are
    for (i = 0; i < MAXSPRITES; i++) { gOldSpritePos[i][0] = sprite[i].x; gOldSpritePos[i][1] = sprite[i].y; gOldSpritePos[i][2] = sprite[i].z; }
    totalclock = (int)clock;
    buildprintf("fate: loaded slot %d from %s (%s)\n", slot, path, gBoardFilename);
    return 1;
}
