# Skilander maxbuild.exe through GhidraMCP (2026-11-17)

Program: `maxbuild.exe` (PE x86-64, image base 0x140000000, 1117 functions, 240 imports,
md5 e713134e45e1f073987b167c6f1ce175). Read through the `ghidra` MCP server (GhidraMCP), which
confirms the headless pass in `maxbuild_decomp.c`: the same 93 `lua_*` symbols (68 bindings +
25 Lua 5.3 API imports), the same registration order.

## The host loop (app_main, 0x140002037)

```c
L = luaL_newstate(); luaL_openlibs(L);
parse_cmdline(argc, argv);
asset::init(); asset::track(<program .lua>); asset::track(<board .map>);
addbuildluafuncs();                       // engine bindings, below
lua_register(L, "quit", lua_quit);  lua_register(L, "reloadboard", lua_reloadboard);
addsearchpath("data");
initengine(); initinput(); initmouse(); inittimer(240, NULL); initsingleplayers();
loadpics("tiles000.art", 0xa00000);
setgamemode(resf, resx, resy, resbpp); grabmouse(resf != 0); setview(0, 0, resx, resy);
initsb(1, 1, 0x5622 /*22050 Hz*/, 2, 2, 60, 1);     // Ken's SB-era sound library
while (!done) {
    handleevents(); if (quitevent) done = true;
    if (totalclock < nexttotalclock) { sleep_for(microseconds); continue; }   // 60 Hz: 4 ticks of 240
    nexttotalclock = totalclock + 4;
    if (escenabled && keystatus[1]) done = true;
    if (asset::check(programlua)) { addluafile(asset::getfn(programlua)); levelloaded |= 1; forceboardload = true; }  // hot reload
    lua_getglobal(L, "boardname"); if string and differs from the tracked board: retrack it, levelloaded &= ~2;
    if (board changed || forceboardload) { loadboard(fn, 0, &cposx, &cposy, &cposz, &cang, &csect); show2dsector/wall/sprite = 0xff; levelloaded |= 1; }
    if (levelloaded & 1) {                 // call init({x, y, z, ang, sect}, reloaded)
        lua_getglobal(L, "init"); if function: table {x=cposx, y=cposy, z=cposz/float, ang=cang, sect=csect}, boolean (levelloaded & 2); lua_pcall(L, 2, 0, 0); levelloaded = (levelloaded & ~1) | 2;
    }
    lua_pushcfunction(L, messageHandler);
    lua_getglobal(L, "frame"); if function: lua_pcall(L, 0, 1, msgh) else printext256(68, 84, 31, 0, "No LUA frame function!");
    on error: clearview(100); printext256(68, 84, 31, 0, err);
    nextpage();
}
```

So the whole game is `init()` and `frame()` in the shipped .lua files, called at 60 Hz, with
the engine's `keystatus[]` read through `getkeystatus(code)`. Z coordinates cross the
boundary divided by a float constant (DAT_14008e6f0 / DAT_14008e720: 16.0, Build's z units
are 16 per pixel), vectors in `clipmove` multiplied by DAT_14008e718 (16384.0 = 1<<14).

## Registration (addbuildluafuncs 0x1400078fb)

Direct: getkeystatus rotatesprite clearview drawrooms drawmasks drawmapview, then
addsectorfuncs(), addspritefuncs(), addwallfuncs(), then clipmove updatesector getzrange
setfov drawline printtext loadsong setmusic setvolume setsky wsay b_visibility
b_parallaxvisibility load_altpal. app_main adds quit (twice) and reloadboard.

addsectorfuncs (0x140004c18): sector_wallptr sector_wallnum sector_ceilingz sector_floorz
sector_ceilingpicnum sector_ceilingheinum sector_floorpicnum sector_floorstat
sector_floorheinum sector_floorshade sector_visibility sector_lotag sector_hitag sector_extra
sector_getflorzofslope numsectors.

addspritefuncs (0x140005b77): sprite_sectnum sprite_x sprite_y sprite_z sprite_pos sprite_cstat
sprite_picnum sprite_xrepeat sprite_yrepeat sprite_statnum sprite_find_by_picnum
sprite_find_by_sectnum sprite_find_by_statnum sprite_delete sprite_insert.

addwallfuncs (0x140006e40): wall_x wall_y wall_point2 wall_nextwall wall_nextsector wall_cstat
wall_picnum wall_overpicnum wall_yrepeat wall_ypanning wall_lotag wall_hitag wall_extra
printwalls numwalls wall_find_by_sector dragpoint.

## Binding shapes (verbatim from the decompiler, cleaned)

```c
int lua_getkeystatus(lua_State *L) {           // getkeystatus(scancode) -> boolean
    int code = lua_tointeger(L, 1), status = 0;
    if (code >= 0 && code < 256) status = keystatus[code];
    lua_pushboolean(L, status); return 1;
}

int lua_clipmove(lua_State *L) {               // clipmove(x,y,z,sect,xvect,yvect,walldist,ceildist,flordist,cliptype) -> x,y,z,sect,ret
    int x = lua_tonumber(L,-10), y = lua_tonumber(L,-9); int z = lua_tonumber(L,-8) * 16.0;
    short sect = lua_tointeger(L,-7);
    int xvect = lua_tonumber(L,-6) * 16384.0, yvect = lua_tonumber(L,-5) * 16384.0;
    int walldist = lua_tonumber(L,-4), ceildist = lua_tonumber(L,-3), flordist = lua_tonumber(L,-2);
    int cliptype = lua_tointeger(L,-1);
    int ret = clipmove(&x,&y,&z,&sect,xvect,yvect,walldist,ceildist,flordist,cliptype) & 0xffff;
    lua_pushnumber(L,x); lua_pushnumber(L,y); lua_pushnumber(L,(float)z/16.0); lua_pushinteger(L,sect); lua_pushinteger(L,ret);
    return 5;
}

int lua_rotatesprite(lua_State *L) {           // rotatesprite(sx,sy,z,ang,picnum,shade,pal,stat,cx1,cy1,cx2,cy2): sx,sy,z <<16; ang in degrees*2048/360; clip box as fractions of resx/resy
    sx = lua_tonumber(L,-12) * 65536.0; sy = lua_tonumber(L,-11) * 65536.0; z = lua_tonumber(L,-10) * 65536.0;
    ang = 2048.0 * (lua_tonumber(L,-9) / 360.0);
    picnum = lua_tointeger(L,-8); shade = lua_tonumber(L,-7); pal = lua_tointeger(L,-6); stat = lua_tointeger(L,-5);
    rotatesprite(sx, sy, z, ang, picnum, shade, pal, stat,
                 lua_tonumber(L,-4)*resx, lua_tonumber(L,-3)*resy, lua_tonumber(L,-2)*resx, lua_tonumber(L,-1)*resy);
    return 0;
}

int lua_sprite_pos(lua_State *L) {             // sprite_pos(i) -> x,y,z   |  sprite_pos(i,x,y,z) = setsprite
    if (lua_gettop(L) == 1) { i = lua_tointeger(L,-1); push sprite[i].x, sprite[i].y, (float)sprite[i].z/16.0; return 3; }
    if (lua_gettop(L) == 4) { setsprite(lua_tointeger(L,-4), lua_tonumber(L,-3), lua_tonumber(L,-2), lua_tonumber(L,-1)*16.0); }
    return 0;
}
```

`sizeof(spritetype)` is 0x2c = 44 bytes (classic Build), `sector[]` 0x28, `wall[]` 0x20: the
engine is stock JFBuild; the port can use jfbuild's "mister" branch unchanged and reimplement
these 70 thin wrappers over Lua 5.3 (see PORT_PLAN.md).
