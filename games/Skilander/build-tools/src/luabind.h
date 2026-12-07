// Skilander on the MiSTer: what the Lua scripts see of the engine (see luabind.c)
#ifndef LUABIND_H
#define LUABIND_H

#include "lua.h"

extern lua_State *L;
extern int resx, resy;
extern int done, escenabled, forceboardload;

void addbuildluafuncs(void);
int lua_quit(lua_State *L);
int lua_reloadboard(lua_State *L);

#endif
