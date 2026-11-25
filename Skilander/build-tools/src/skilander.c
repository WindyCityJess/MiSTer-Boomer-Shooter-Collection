// Skilander on the MiSTer (2026-11-19): the host program of "maxbuild" (Hackers, 2024)
// reimplemented from its Ghidra decompile (decompiled\lua_bindings.c: app_main,
// parse_cmdline, addluafile) on JonoF's jfbuild, the MiSTer branch of the jfSW ports.
// The game itself is the shipped Lua scripts; this runs them: engine up, tiles000.art,
// the video mode, Ken's KDM sound (waves.kwv), then 60 times a second the board the
// scripts name, their init() after a board load and their frame() every frame.
//
// "Build Engine & Tools" Copyright (c) 1993-1997 Ken Silverman
// Ken Silverman's official web site: "http://www.advsys.net/ken"
// See the included license file "BUILDLIC.TXT" for license info.

#include "build.h"
#include "baselayer.h"
#include "cache1d.h"
#include "mmulti.h"
#include "kdmsound.h"
#include "mister_port.h"
#include "luabind.h"

#include "lua.h"
#include "lualib.h"
#include "lauxlib.h"

#include <getopt.h>
#include <libgen.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

lua_State *L;
int resx = 320, resy = 200, resbpp = 8, resf = 1;
char scriptpath[1024] = ".";
int done = 0, escenabled = 1, forceboardload = 0;

static char *luafile;
static int levelloaded;     // 1: a board was just loaded (call init); 2: init ran for it (hotload)
static int cposx, cposy, cposz;
static short cang, csect;
static char curboard[1024];

// the engine calls this while it waits (loads, the OSD); nothing to do here
void faketimerhandler(void) {}
// the engine of the MiSTer branch has no voxels; the engine still refers to this
int nextvoxid = 0;

int addluafile(const char *path)
{
    int ret = -1;

    if (luaL_loadfile(L, path) == 0) {
        if (lua_pcall(L, 0, 0, 0) == 0)
            ret = 0;
        else
            printf("Error running lua: %s\n", lua_tostring(L, -1));
    } else
        printf("Error loading lua: %s\n", lua_tostring(L, -1));
    lua_settop(L, 0);
    return ret;
}

static int messageHandler(lua_State *L)
{
    const char *msg = lua_tostring(L, 1);
    luaL_traceback(L, L, msg ? msg : "(error object is not a string)", 1);
    return 1;
}

// maxbuild's command line: -e <dir> (added to package.path as <dir>/?.lua),
// -w <width> -h <height> -b <bpp> -f (fullscreen), then the script
static int parse_cmdline(int argc, char **argv)
{
    int c;
    char addpathcmd[512];

    optind = 1;
    while ((c = getopt(argc, argv, "e:w:h:b:f")) != -1) {
        switch (c) {
        case 'e':
            snprintf(addpathcmd, sizeof addpathcmd, "package.path = package.path.. \";%s/?.lua\"", optarg);
            fprintf(stderr, "going to add to path: %s\n", addpathcmd);
            if (luaL_dostring(L, addpathcmd) != 0) {
                fprintf(stderr, "Error: %s\n", lua_tostring(L, -1));
                return 1;
            }
            break;
        case 'w': resx = atoi(optarg); break;
        case 'h': resy = atoi(optarg); break;
        case 'b': resbpp = atoi(optarg); break;
        case 'f': resf = 1; break;
        default: return 1;
        }
    }
    if (optind < argc) {
        char full[PATH_MAX], *dir;
        luafile = strdup(argv[optind]);
        if (realpath(luafile, full) == NULL)
            strncpy(full, luafile, sizeof full - 1);
        dir = dirname(full);
        strncpy(scriptpath, dir, sizeof scriptpath - 1);
        fprintf(stderr, "script %s, root: %s\n", luafile, scriptpath);
        return 0;
    }
    fprintf(stderr, "usage: jfskilander [-e luadir] [-w width] [-h height] [-b bpp] [-f] script.lua\n");
    return 1;
}

int app_main(int argc, char const * const argv[])
{
    int scriptloaded = 0, nexttotalclock = 0;
    char fn[1100];

    MiSTer_Init();   // the launcher keeps what the game prints
    pathsearchmode = 1;
    L = luaL_newstate();
    luaL_openlibs(L);
    if (parse_cmdline(argc, (char **)argv))
        return -1;

    addbuildluafuncs();
    lua_pushcfunction(L, lua_quit);
    lua_setglobal(L, "quit");
    lua_pushcfunction(L, lua_reloadboard);
    lua_setglobal(L, "reloadboard");
    addsearchpath("data");

    MiSTer_Loading();
    MiSTer_PickGame();
    if (MiSTer_ScreenWidth() > 0) {
        resx = MiSTer_ScreenWidth();
        resy = MiSTer_ScreenHeight();
        resbpp = 8;
        resf = 0;   // the MiSTer SDL driver: windowed = its relaxed mode (as the Witchaven port)
    }

    if (initengine()) {
        wm_msgbox(NULL, "There was a problem initialising the engine: %s.\n", engineerrstr);
        return -1;
    }
    initinput();
    initmouse();
    inittimer(240, NULL);
    initsingleplayers();
    printf("loading art: %s\n", "tiles000.art");
    loadpics("tiles000.art", 0xa00000);
    if (setgamemode(resf, resx, resy, resbpp) < 0) {
        fprintf(stderr, "Error setting video mode.\n");
        return 2;
    }
    grabmouse(resf != 0);
    setview(0, 0, xdim - 1, ydim - 1);
    initsb(1, 1, 22050, 2, 2, 60, 1);

    while (!done) {
        if (handleevents() && quitevent) {
            done = 1;
            quitevent = 0;
        }
        if (totalclock < nexttotalclock) {
            usleep(1000);
            continue;
        }
        nexttotalclock = totalclock + 4;   // 60 frames a second of the 240 Hz clock
        if (escenabled && keystatus[1])
            done = 1;

        // the script, once (maxbuild also re-ran it when the file changed on disk)
        if (!scriptloaded) {
            scriptloaded = 1;
            if (addluafile(luafile) == 0) {
                levelloaded |= 1;
                forceboardload = 1;
            }
        }
        // the board the scripts want: a new name is a fresh level (init without hotload)
        lua_getglobal(L, "boardname");
        if (lua_isstring(L, -1)) {
            snprintf(fn, sizeof fn, "%s/%s", scriptpath, lua_tostring(L, -1));
            if (strcmp(fn, curboard) != 0) {
                fprintf(stderr, "boardfile changed!\n");
                strncpy(curboard, fn, sizeof curboard - 1);
                levelloaded &= ~2;
                forceboardload = 1;
            }
        }
        lua_pop(L, 1);
        if (forceboardload && curboard[0]) {
            int i;
            forceboardload = 0;
            fprintf(stderr, "loading board: %s \n", curboard);
            if (loadboard(curboard, 0, &cposx, &cposy, &cposz, &cang, &csect) == -1) {
                fprintf(stderr, "unable to load map??\n");
                return 1;
            }
            for (i = 0; i < (int)sizeof show2dsector; i++) show2dsector[i] = 0xff;
            for (i = 0; i < (int)sizeof show2dwall; i++) show2dwall[i] = 0xff;
            for (i = 0; i < (int)sizeof show2dsprite; i++) show2dsprite[i] = 0xff;
            levelloaded |= 1;
        }
        if (levelloaded & 1) {
            fprintf(stderr, "calling lua init!\n");
            lua_getglobal(L, "init");
            if (lua_isfunction(L, -1)) {
                lua_createtable(L, 0, 5);
                lua_pushstring(L, "x"); lua_pushinteger(L, cposx); lua_settable(L, -3);
                lua_pushstring(L, "y"); lua_pushinteger(L, cposy); lua_settable(L, -3);
                lua_pushstring(L, "z"); lua_pushnumber(L, (double)((float)cposz / 16.0f)); lua_settable(L, -3);
                lua_pushstring(L, "ang"); lua_pushinteger(L, cang); lua_settable(L, -3);
                lua_pushstring(L, "sect"); lua_pushinteger(L, csect); lua_settable(L, -3);
                lua_pushboolean(L, (levelloaded & 2) != 0);
                if (lua_pcall(L, 2, 0, 0) == 0) {
                    levelloaded = (levelloaded & ~1) | 2;
                } else {
                    fprintf(stderr, "Error: %s\n", lua_tostring(L, -1));
                    levelloaded &= ~1;
                }
            } else
                levelloaded &= ~1;
            lua_settop(L, 0);
        }
        {
            int msgh;
            lua_pushcfunction(L, messageHandler);
            msgh = lua_gettop(L);
            lua_getglobal(L, "frame");
            if (lua_isfunction(L, -1)) {
                if (lua_pcall(L, 0, 1, msgh) != 0) {
                    const char *msg = lua_tostring(L, -1);
                    clearview(100);
                    fprintf(stderr, "Error: %s\n", msg);
                    printext256(0x44, 0x54, 0x1f, 0, msg, 0);
                }
            } else {
                clearview(100);
                printext256(0x44, 0x54, 0x1f, 0, "No LUA frame function!", 0);
            }
            lua_settop(L, 0);
        }
        nextpage();
    }
    uninitsb();
    uninitengine();
    return 0;
}
