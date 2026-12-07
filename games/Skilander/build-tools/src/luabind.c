// Skilander on the MiSTer (2026-11-19): the 68 engine globals the game's Lua scripts call,
// retyped from the Ghidra decompile of maxbuild.exe (decompiled\lua_bindings.c, functions
// lua_*, addbuildluafuncs, addsectorfuncs, addspritefuncs, addwallfuncs). Conventions of the
// original kept: z values cross the boundary divided by 16 (Build's z is in 16ths of a
// map unit), angles to rotatesprite in radians, its clipping box as fractions of the screen,
// the find_* families are iterators (closure, state, first) for Lua's generic for.
//
// "Build Engine & Tools" Copyright (c) 1993-1997 Ken Silverman
// Ken Silverman's official web site: "http://www.advsys.net/ken"
// See the included license file "BUILDLIC.TXT" for license info.

#include "build.h"
#include "baselayer.h"
#include "kdmsound.h"
#include "luabind.h"

#include "lua.h"
#include "lauxlib.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NUM(i)  lua_tonumber(L, (i))
#define INT(i)  ((int)lua_tointeger(L, (i)))
#define I_NUM(i) ((int)lua_tonumber(L, (i)))   // the original truncates doubles to int

// ---- host ----
int lua_quit(lua_State *L)
{
    if (lua_gettop(L) == 1)
        escenabled = lua_toboolean(L, 1);
    else
        done = 1;
    return 0;
}

int lua_reloadboard(lua_State *L)
{
    (void)L;
    forceboardload = 1;
    return 0;
}

// ---- engine ----
static int lua_getkeystatus(lua_State *L)
{
    int code = INT(1), status = 0;
    if (code >= 0 && code < 256)
        status = keystatus[code];
    lua_pushboolean(L, status);
    return 1;
}

static int lua_clearview(lua_State *L)
{
    if (lua_gettop(L) == 1)
        clearview(I_NUM(1));
    return 0;
}

static int lua_drawrooms(lua_State *L)
{
    drawrooms(I_NUM(1), I_NUM(2), (int)(NUM(3) * 16.0), (short)I_NUM(4), I_NUM(5), (short)INT(6));
    return 0;
}

static int lua_drawmasks(lua_State *L)
{
    (void)L;
    drawmasks();
    return 0;
}

static int lua_drawmapview(lua_State *L)
{
    drawmapview(I_NUM(1), I_NUM(2), I_NUM(3), (short)I_NUM(4));
    return 0;
}

static int lua_setfov(lua_State *L)
{
    setaspect((int)((float)NUM(1) * 65536.0f), pixelaspect);
    return 0;
}

static int lua_rotatesprite(lua_State *L)
{
    // sx sy z (map units, 320x200 space) a (radians) picnum shade pal stat cx1 cy1 cx2 cy2 (fractions)
    double sx = NUM(-12), sy = NUM(-11), z = NUM(-10), a = NUM(-9);
    short picnum = (short)INT(-8);
    int shade = I_NUM(-7);
    int pal = INT(-6), stat = INT(-5);
    int cx1 = (int)(NUM(-4) * (double)resx), cy1 = (int)(NUM(-3) * (double)resy);
    int cx2 = (int)(NUM(-2) * (double)resx), cy2 = (int)(NUM(-1) * (double)resy);
    if (cx2 > xdim - 1) cx2 = xdim - 1;
    if (cy2 > ydim - 1) cy2 = ydim - 1;
    rotatesprite((int)(sx * 65536.0), (int)(sy * 65536.0), (int)(z * 65536.0),
                 (short)(int)((a / 3.141592653589793) * 1024.0), picnum, (signed char)shade,
                 (unsigned char)pal, (unsigned short)stat, cx1, cy1, cx2, cy2);
    return 0;
}

static int lua_clipmove(lua_State *L)
{
    int x = I_NUM(-10), y = I_NUM(-9), z = (int)(NUM(-8) * 16.0);
    short sect = (short)INT(-7);
    int xvect = (int)(NUM(-6) * 16384.0), yvect = (int)(NUM(-5) * 16384.0);
    int walldist = I_NUM(-4), ceildist = I_NUM(-3), flordist = I_NUM(-2);
    unsigned int cliptype = (unsigned int)INT(-1);
    int ret = clipmove(&x, &y, &z, &sect, xvect, yvect, walldist, ceildist, flordist, cliptype) & 0xffff;
    lua_pushnumber(L, (double)x);
    lua_pushnumber(L, (double)y);
    lua_pushnumber(L, (double)((float)z / 16.0f));
    lua_pushinteger(L, sect);
    lua_pushinteger(L, ret);
    return 5;
}

static int lua_getzrange(lua_State *L)
{
    int x = I_NUM(-6), y = I_NUM(-5), z = (int)(NUM(-4) * 16.0);
    short sect = (short)INT(-3);
    int walldist = I_NUM(-2);
    unsigned int cliptype = (unsigned int)INT(-1);
    int ceilz, ceilhit, florz, florhit;
    getzrange(x, y, z, sect, &ceilz, &ceilhit, &florz, &florhit, walldist, cliptype);
    lua_pushinteger(L, (lua_Integer)((float)ceilz / 16.0f));
    lua_pushinteger(L, ceilhit);
    lua_pushinteger(L, (lua_Integer)((float)florz / 16.0f));
    lua_pushinteger(L, florhit);
    return 4;
}

static int lua_updatesector(lua_State *L)
{
    int x = I_NUM(-3), y = I_NUM(-2);
    short sect = (short)INT(-1);
    updatesector(x, y, &sect);
    lua_pushinteger(L, sect);
    return 1;
}

static int lua_drawline(lua_State *L)
{
    drawline256((int)(NUM(-5) * 65536.0), (int)(NUM(-4) * 65536.0), (int)(NUM(-3) * 65536.0),
                (int)(NUM(-2) * 65536.0), (unsigned char)INT(-1));
    return 0;
}

static int lua_printtext(lua_State *L)
{
    const char *txt = lua_tostring(L, -2);
    printext256(I_NUM(-6), I_NUM(-5), (short)INT(-4), (short)INT(-3), txt ? txt : "", (char)INT(-1));
    return 0;
}

// ---- sprites ----
static int lua_sprite_find_by_picnum_next(lua_State *L)
{
    int picnum = INT(-2), cur = INT(-1);
    for (;;) {
        cur++;
        if (cur > 0x3fff) return 0;
        if (sprite[cur].statnum <= 0x3ff && sprite[cur].picnum == picnum) break;
    }
    lua_pushinteger(L, cur);
    lua_pushinteger(L, cur);
    return 2;
}

static int lua_sprite_find_by_picnum(lua_State *L)
{
    int picnum = INT(-1);
    lua_pushcfunction(L, lua_sprite_find_by_picnum_next);
    lua_pushinteger(L, picnum);
    lua_pushinteger(L, -1);
    return 3;
}

static int lua_sprite_find_by_sectnum_next(lua_State *L)
{
    int cur = INT(-1);
    if (cur == -1) return 0;
    lua_pushinteger(L, nextspritesect[cur]);
    lua_pushinteger(L, cur);
    return 2;
}

static int lua_sprite_find_by_sectnum(lua_State *L)
{
    int sectnum = INT(-1);
    lua_pushcfunction(L, lua_sprite_find_by_sectnum_next);
    lua_pushinteger(L, sectnum);
    lua_pushinteger(L, (sectnum >= 0 && sectnum < MAXSECTORS) ? headspritesect[sectnum] : -1);
    return 3;
}

static int lua_sprite_find_by_statnum_next(lua_State *L)
{
    int cur = INT(-1);
    if (cur == -1) return 0;
    lua_pushinteger(L, nextspritestat[cur]);
    lua_pushinteger(L, cur);
    return 2;
}

static int lua_sprite_find_by_statnum(lua_State *L)
{
    int statnum = INT(-1);
    lua_pushcfunction(L, lua_sprite_find_by_statnum_next);
    lua_pushinteger(L, statnum);
    lua_pushinteger(L, (statnum >= 0 && statnum < MAXSTATUS) ? headspritestat[statnum] : -1);
    return 3;
}

static int lua_sprite_delete(lua_State *L)
{
    deletesprite((short)INT(-1));
    return 0;
}

static int lua_sprite_insert(lua_State *L)
{
    lua_pushinteger(L, insertsprite((short)INT(-2), (short)INT(-1)));
    return 1;
}

static int lua_sprite_pos(lua_State *L)
{
    if (lua_gettop(L) == 1) {
        int i = INT(-1);
        lua_pushinteger(L, sprite[i].x);
        lua_pushinteger(L, sprite[i].y);
        lua_pushnumber(L, (double)((float)sprite[i].z / 16.0f));
        return 3;
    }
    if (lua_gettop(L) == 4)
        setsprite((short)INT(-4), I_NUM(-3), I_NUM(-2), (int)(NUM(-1) * 16.0));
    return 0;
}

// get with one argument (the index), set with two: the field's type is the cast
#define ACCESSOR(name, arr, field, pushfn, cast, getexpr, setexpr) \
static int name(lua_State *L) \
{ \
    if (lua_gettop(L) == 1) { \
        int i = INT(-1); \
        pushfn(L, getexpr); \
        return 1; \
    } \
    if (lua_gettop(L) == 2) { \
        int i = INT(-2); \
        double v = NUM(-1); \
        arr[i].field = (cast)(setexpr); \
    } \
    return 0; \
}
#define PLAIN(v) (v)
#define NUMBER(x) lua_pushnumber(L, (double)(x))
#define INTEGER(x) lua_pushinteger(L, (lua_Integer)(x))

ACCESSOR(lua_sprite_x, sprite, x, lua_pushnumber, int, (double)sprite[i].x, (int)v)
ACCESSOR(lua_sprite_y, sprite, y, lua_pushnumber, int, (double)sprite[i].y, (int)v)
ACCESSOR(lua_sprite_z, sprite, z, lua_pushnumber, int, (double)((float)sprite[i].z / 16.0f), (int)(v * 16.0))
ACCESSOR(lua_sprite_cstat, sprite, cstat, lua_pushnumber, short, (double)sprite[i].cstat, (int)v)
ACCESSOR(lua_sprite_picnum, sprite, picnum, lua_pushnumber, short, (double)sprite[i].picnum, (int)v)
ACCESSOR(lua_sprite_xrepeat, sprite, xrepeat, lua_pushnumber, unsigned char, (double)sprite[i].xrepeat, (int)v)
ACCESSOR(lua_sprite_yrepeat, sprite, yrepeat, lua_pushnumber, unsigned char, (double)sprite[i].yrepeat, (int)v)

static int lua_sprite_sectnum(lua_State *L)
{
    if (lua_gettop(L) == 1) { lua_pushinteger(L, sprite[INT(-1)].sectnum); return 1; }
    return 0;
}

static int lua_sprite_statnum(lua_State *L)
{
    if (lua_gettop(L) == 1) { lua_pushinteger(L, sprite[INT(-1)].statnum); return 1; }
    return 0;
}

// ---- sectors ----
ACCESSOR(lua_sector_wallptr, sector, wallptr, lua_pushnumber, short, (double)sector[i].wallptr, (int)v)
ACCESSOR(lua_sector_wallnum, sector, wallnum, lua_pushnumber, short, (double)sector[i].wallnum, (int)v)
ACCESSOR(lua_sector_ceilingz, sector, ceilingz, lua_pushnumber, int, (double)((float)sector[i].ceilingz / 16.0f), (int)(v * 16.0))
ACCESSOR(lua_sector_floorz, sector, floorz, lua_pushnumber, int, (double)((float)sector[i].floorz / 16.0f), (int)(v * 16.0))
ACCESSOR(lua_sector_floorstat, sector, floorstat, lua_pushnumber, short, (double)sector[i].floorstat, (int)v)
ACCESSOR(lua_sector_ceilingpicnum, sector, ceilingpicnum, lua_pushnumber, short, (double)sector[i].ceilingpicnum, (int)v)
ACCESSOR(lua_sector_ceilingheinum, sector, ceilingheinum, lua_pushnumber, short, (double)sector[i].ceilingheinum, (int)v)
ACCESSOR(lua_sector_floorpicnum, sector, floorpicnum, lua_pushnumber, short, (double)sector[i].floorpicnum, (int)v)
ACCESSOR(lua_sector_floorheinum, sector, floorheinum, lua_pushnumber, short, (double)sector[i].floorheinum, (int)v)
ACCESSOR(lua_sector_floorshade, sector, floorshade, lua_pushnumber, signed char, (double)sector[i].floorshade, (int)v)
ACCESSOR(lua_sector_visibility, sector, visibility, lua_pushnumber, unsigned char, (double)sector[i].visibility, (int)v)
ACCESSOR(lua_sector_lotag, sector, lotag, lua_pushnumber, short, (double)sector[i].lotag, (int)v)
ACCESSOR(lua_sector_hitag, sector, hitag, lua_pushnumber, short, (double)sector[i].hitag, (int)v)
ACCESSOR(lua_sector_extra, sector, extra, lua_pushnumber, short, (double)sector[i].extra, (int)v)

static int lua_sector_getflorzofslope(lua_State *L)
{
    int z = getflorzofslope((short)INT(-3), INT(-2), INT(-1));
    lua_pushnumber(L, (double)z / 16.0);
    return 1;
}

static int lua_numsectors(lua_State *L)
{
    lua_pushinteger(L, numsectors);
    return 1;
}

// ---- walls ----
ACCESSOR(lua_wall_x, wall, x, lua_pushinteger, int, wall[i].x, (int)v)
ACCESSOR(lua_wall_y, wall, y, lua_pushinteger, int, wall[i].y, (int)v)
ACCESSOR(lua_wall_point2, wall, point2, lua_pushinteger, short, wall[i].point2, (int)v)
ACCESSOR(lua_wall_nextwall, wall, nextwall, lua_pushinteger, short, wall[i].nextwall, (int)v)
ACCESSOR(lua_wall_nextsector, wall, nextsector, lua_pushinteger, short, wall[i].nextsector, (int)v)
ACCESSOR(lua_wall_cstat, wall, cstat, lua_pushinteger, short, wall[i].cstat, (int)v)
ACCESSOR(lua_wall_picnum, wall, picnum, lua_pushinteger, short, wall[i].picnum, (int)v)
ACCESSOR(lua_wall_overpicnum, wall, overpicnum, lua_pushinteger, short, wall[i].overpicnum, (int)v)
ACCESSOR(lua_wall_yrepeat, wall, yrepeat, lua_pushinteger, unsigned char, wall[i].yrepeat, (int)v)
ACCESSOR(lua_wall_ypanning, wall, ypanning, lua_pushinteger, unsigned char, wall[i].ypanning, (int)v)
ACCESSOR(lua_wall_lotag, wall, lotag, lua_pushinteger, short, wall[i].lotag, (int)v)
ACCESSOR(lua_wall_hitag, wall, hitag, lua_pushinteger, short, wall[i].hitag, (int)v)
ACCESSOR(lua_wall_extra, wall, extra, lua_pushinteger, short, wall[i].extra, (int)v)

static int lua_wall_find_by_sector_next(lua_State *L)
{
    int last = INT(-2), cur = INT(-1) + 1;
    if (cur < last) {
        lua_pushinteger(L, cur);
        lua_pushinteger(L, cur);
        return 2;
    }
    return 0;
}

static int lua_wall_find_by_sector(lua_State *L)
{
    int s = INT(-1);
    lua_pushcfunction(L, lua_wall_find_by_sector_next);
    lua_pushinteger(L, (int)sector[s].wallnum + (int)sector[s].wallptr);
    lua_pushinteger(L, (int)sector[s].wallptr - 1);
    return 3;
}

static int lua_printwalls(lua_State *L)
{
    int s = INT(-1), i;
    for (i = 0; i < sector[s].wallnum; i++)
        printf("sector %d wall %d/%d: %d\n", s, i, (int)sector[s].wallnum, i + sector[s].wallptr);
    return 0;
}

static int lua_numwalls(lua_State *L)
{
    lua_pushinteger(L, numwalls);
    return 1;
}

static int lua_dragpoint(lua_State *L)
{
    dragpoint((short)I_NUM(-3), I_NUM(-2), I_NUM(-1));
    return 0;
}

// ---- sound, sky, palettes ----
static int lua_loadsong(lua_State *L)
{
    const char *name = lua_tostring(L, -1);
    if (name) loadsong(name);
    return 0;
}

static int lua_setmusic(lua_State *L)
{
    if (lua_toboolean(L, -1)) musicon(); else musicoff();
    return 0;
}

static int lua_setvolume(lua_State *L)
{
    setvolume(INT(1), INT(2));
    return 0;
}

static int lua_setsky(lua_State *L)
{
    int n = lua_gettop(L), i;
    for (i = 0; i < n && i < MAXPSKYTILES; i++)
        pskyoff[i] = (short)INT(i + 1);
    switch (n) {
    case 1: pskybits = 0; break;
    case 2: pskybits = 1; break;
    case 4: pskybits = 2; break;
    case 8: pskybits = 3; break;
    case 16: pskybits = 4; break;
    default: printf("ERROR in setsky\n");
    }
    return 0;
}

static int lua_wsay(lua_State *L)
{
    const char *name = lua_tostring(L, 1);
    // MiSTer: the pad rumbles with the scripts' sounds, the take-off of a jump and a crash (2026-12-02)
    if (name && !Bstrcasecmp(name, "JUMP"))
        misterrumble(0, 120, 120);
    else if (name && !Bstrcasecmp(name, "DEATH.WAV"))
        misterrumble(255, 120, 450);
    if (name)
        wsay(name, I_NUM(2), (int)(NUM(3) * 256.0), (int)(NUM(4) * 256.0));
    return 0;
}

static int lua_b_visibility(lua_State *L)
{
    if (lua_gettop(L) == 1) { visibility = I_NUM(1); return 0; }
    if (lua_gettop(L) == 0) { lua_pushnumber(L, (double)visibility); return 1; }
    return 0;
}

static int lua_b_parallaxvisibility(lua_State *L)
{
    if (lua_gettop(L) == 1) { parallaxvisibility = I_NUM(1); return 0; }
    if (lua_gettop(L) == 0) { lua_pushnumber(L, (double)parallaxvisibility); return 1; }
    return 0;
}

// load_altpal(index, "grayhack" | file): a 256-entry colour remap for palette number
// `index`. The original kept the bare 256 bytes; the engine looks shades up as
// palookup[pal][shade*256+colour], so here the remap is composed with every shade
// of palette 0 (what the original would have hit as uninitialised memory).
static int lua_load_altpal(lua_State *L)
{
    unsigned char base[256];
    int idx, i, j, s;
    const char *name;

    if (lua_gettop(L) != 2) return 0;
    idx = I_NUM(1);
    name = lua_tostring(L, 2);
    if (!name || idx < 0 || idx >= MAXPALOOKUPS) return 0;
    if (strcmp(name, "grayhack") == 0) {
        for (i = 0; i < 256; i++) {
            int gr = (int)(((float)palette[i * 3] * 0.299f + (float)palette[i * 3 + 1] * 0.587f +
                            (float)palette[i * 3 + 2] * 0.114f) * 3.0f);
            int bestd = 210000, bi = 255;
            for (j = 0; j < 256; j++) {
                int dr = (int)palette[j * 3] - gr, dg = (int)palette[j * 3 + 1] - gr, db = (int)palette[j * 3 + 2] - gr;
                int d = dr * dr + dg * dg + db * db;
                if (d < bestd) { bestd = d; bi = j; }
            }
            base[i] = (unsigned char)bi;
        }
    } else {
        FILE *f = fopen(name, "rb");
        if (!f) { printf("load_altpal: cannot open %s\n", name); return 0; }
        if (fread(base, 1, 256, f) != 256) { fclose(f); return 0; }
        fclose(f);
    }
    if (!palookup[0]) return 0;
    if (palookup[idx] && palookup[idx] != palookup[0]) free(palookup[idx]);
    palookup[idx] = (unsigned char *)malloc((size_t)numpalookups * 256);
    if (!palookup[idx]) return 0;
    for (s = 0; s < numpalookups; s++)
        for (i = 0; i < 256; i++)
            palookup[idx][s * 256 + i] = palookup[0][s * 256 + base[i]];
    return 0;
}

// ---- registration, in the original's order ----
#define REG(name, fn) do { lua_pushcfunction(L, fn); lua_setglobal(L, name); } while (0)

static void addsectorfuncs(void)
{
    REG("sector_wallptr", lua_sector_wallptr);
    REG("sector_wallnum", lua_sector_wallnum);
    REG("sector_ceilingz", lua_sector_ceilingz);
    REG("sector_floorz", lua_sector_floorz);
    REG("sector_ceilingpicnum", lua_sector_ceilingpicnum);
    REG("sector_ceilingheinum", lua_sector_ceilingheinum);
    REG("sector_floorpicnum", lua_sector_floorpicnum);
    REG("sector_floorstat", lua_sector_floorstat);
    REG("sector_floorheinum", lua_sector_floorheinum);
    REG("sector_floorshade", lua_sector_floorshade);
    REG("sector_visibility", lua_sector_visibility);
    REG("sector_lotag", lua_sector_lotag);
    REG("sector_hitag", lua_sector_hitag);
    REG("sector_extra", lua_sector_extra);
    REG("sector_getflorzofslope", lua_sector_getflorzofslope);
    REG("numsectors", lua_numsectors);
}

static void addspritefuncs(void)
{
    REG("sprite_sectnum", lua_sprite_sectnum);
    REG("sprite_x", lua_sprite_x);
    REG("sprite_y", lua_sprite_y);
    REG("sprite_z", lua_sprite_z);
    REG("sprite_pos", lua_sprite_pos);
    REG("sprite_cstat", lua_sprite_cstat);
    REG("sprite_picnum", lua_sprite_picnum);
    REG("sprite_xrepeat", lua_sprite_xrepeat);
    REG("sprite_yrepeat", lua_sprite_yrepeat);
    REG("sprite_statnum", lua_sprite_statnum);
    REG("sprite_find_by_picnum", lua_sprite_find_by_picnum);
    REG("sprite_find_by_sectnum", lua_sprite_find_by_sectnum);
    REG("sprite_find_by_statnum", lua_sprite_find_by_statnum);
    REG("sprite_delete", lua_sprite_delete);
    REG("sprite_insert", lua_sprite_insert);
}

static void addwallfuncs(void)
{
    REG("wall_x", lua_wall_x);
    REG("wall_y", lua_wall_y);
    REG("wall_point2", lua_wall_point2);
    REG("wall_nextwall", lua_wall_nextwall);
    REG("wall_nextsector", lua_wall_nextsector);
    REG("wall_cstat", lua_wall_cstat);
    REG("wall_picnum", lua_wall_picnum);
    REG("wall_overpicnum", lua_wall_overpicnum);
    REG("wall_yrepeat", lua_wall_yrepeat);
    REG("wall_ypanning", lua_wall_ypanning);
    REG("wall_lotag", lua_wall_lotag);
    REG("wall_hitag", lua_wall_hitag);
    REG("wall_extra", lua_wall_extra);
    REG("printwalls", lua_printwalls);
    REG("numwalls", lua_numwalls);
    REG("wall_find_by_sector", lua_wall_find_by_sector);
    REG("dragpoint", lua_dragpoint);
}

void addbuildluafuncs(void)
{
    REG("getkeystatus", lua_getkeystatus);
    REG("rotatesprite", lua_rotatesprite);
    REG("clearview", lua_clearview);
    REG("drawrooms", lua_drawrooms);
    REG("drawmasks", lua_drawmasks);
    REG("drawmapview", lua_drawmapview);
    addsectorfuncs();
    addspritefuncs();
    addwallfuncs();
    REG("clipmove", lua_clipmove);
    REG("updatesector", lua_updatesector);
    REG("getzrange", lua_getzrange);
    REG("setfov", lua_setfov);
    REG("drawline", lua_drawline);
    REG("printtext", lua_printtext);
    REG("loadsong", lua_loadsong);
    REG("setmusic", lua_setmusic);
    REG("setvolume", lua_setvolume);
    REG("setsky", lua_setsky);
    REG("wsay", lua_wsay);
    REG("b_visibility", lua_b_visibility);
    REG("b_parallaxvisibility", lua_b_parallaxvisibility);
    REG("load_altpal", lua_load_altpal);
}
