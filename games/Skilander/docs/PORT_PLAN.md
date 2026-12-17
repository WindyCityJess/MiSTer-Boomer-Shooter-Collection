# Skilander on the MiSTer: what the decompile says (2026-11-17)

Skilander (Hackers + Hiihtoliitto, 2024) is a skiing game on "maxbuild": a
JFBuild-based host (`engine\maxbuild.exe`, x86-64 Windows, SDL2, Lua 5.3) whose
whole game logic is the shipped Lua scripts (`top.lua` → `menu.lua`, `skiland.lua`,
`intro.lua`, the level scripts, `engine\lualibs\`). The host only provides the
engine to Lua. No engine source is public, but the binary was shipped with its
symbols, so Ghidra (headless, `decompiled\`) gives readable C with the original
names:

- `decompiled\maxbuild_decomp.c`     every function (80k lines)
- `decompiled\lua_bindings.c`        the 84 functions a port must rewrite: the
                                     `lua_*` wrappers, `addbuildluafuncs`,
                                     `addsectorfuncs`, `addspritefuncs`,
                                     `addwallfuncs`, `addluafile`, `app_main`
- `decompiled\lua_registered_globals.txt`  the 68 globals the scripts call,
                                     mapped to their wrapper
- `decompiled\maxbuild_functions.txt`, `maxbuild_strings.txt`

## The host, as decompiled (`app_main`)

`luaL_newstate` + `luaL_openlibs`; `addbuildluafuncs()` registers the engine
globals; `addsearchpath("data")`; `initengine()`, `initinput()`, `initmouse()`,
`inittimer(240, NULL)`, `initsingleplayers()`, `loadpics("tiles000.art")`,
`setgamemode(resf, resx, resy, resbpp)`, `setview`, `initsb(...)` (Ken's sound);
then the loop: `handleevents()`, a 4-tick frame pacer on `totalclock`
(`nexttotalclock = totalclock + 4`, sleep otherwise), Esc quits, `asset::check`
hot-reloads changed .lua files, and the Lua `frame` entry of the current screen
runs (the scripts define `menu_init/menu_frame`, `game_init/game_frame`,
`intro_*`, `admire_*`, `members_*`, `shareware_*`, the per-level `game_*`).

Everything it calls is JFBuild's public API (initengine, loadpics, setgamemode,
drawrooms, drawmasks, rotatesprite, clipmove, getzrange, updatesector,
printext256-style text, the OSD) plus Ken's sound (`initsb`, `wsay`, `loadsong`,
`setmusic`: the KDM/KWV music and wave formats of the original Build release:
`music\*.kdm`, `waves.kwv`).

## The binding layer (what Lua sees)

68 globals, three families, all thin wrappers over the engine arrays:

- **sector_*** (19): `sector_wallptr/wallnum/ceilingz/floorz/ceilingpicnum/
  ceilingheinum/floorpicnum/floorstat/floorheinum/floorshade/visibility/lotag/
  hitag/extra/getflorzofslope`, `numsectors` — get with one argument, set with two.
- **wall_*** (16) and **sprite_*** (15): the same pattern (`wall_x/y/point2/
  nextwall/nextsector/cstat/picnum/overpicnum/yrepeat/ypanning/lotag/hitag/extra`,
  `numwalls`, `wall_find_by_sector`, `dragpoint`; `sprite_sectnum/x/y/z/pos/cstat/
  picnum/xrepeat/yrepeat/statnum`, `sprite_find_by_picnum/sectnum/statnum`
  (iterators with a `_next` closure), `sprite_delete/insert`).
- **engine/host** (18): `getkeystatus(scancode)`, `rotatesprite`, `clearview`,
  `drawrooms`, `drawmasks`, `drawmapview`, `clipmove`, `updatesector`,
  `getzrange`, `setfov`, `drawline`, `printtext`, `loadsong`, `setmusic`,
  `setvolume`, `setsky`, `b_visibility`, `b_parallaxvisibility`, `load_altpal`,
  `reloadboard`, `quit`.

## How to make the MiSTer set

1. **Engine**: JonoF's jfbuild on Danik's MiSTer branch (the one under TekWar,
   Witchaven, Witchaven II, Corridor 8), so the pad, rumble, OSD resolution and
   Cheats-page plumbing come for free (`build-tools\patch_*.py`).
2. **Lua**: Lua 5.3 built into the ARM binary (the distribution's `lua53.dll`
   is the same version; the scripts use 5.3 features only through `lualibs`).
3. **Host**: a new `skilander.c` with `app_main` rewritten from the decompile
   (above), and `lua_bindings.c` retyped from `decompiled\lua_bindings.c`: each
   wrapper is 10-30 lines of `luaL_checkinteger` / `lua_pushinteger` over
   `sector[]`, `wall[]`, `sprite[]` and the engine calls. The three iterator
   families need their `_next` closures (upvalue = the running index).
4. **Sound**: `initsb`/`wsay`/`loadsong`/`setmusic` are Ken's `kdmeng` (KDM
   music, KWV waves) from the original Build source (BUILDLIC); it compiles as
   plain C and jfaudiolib can take its mixed output, or use the jfSW ports'
   jfaudiolib path with the KWV samples extracted by `kwvtool.exe` (shipped).
5. **Input**: `getkeystatus(scancode)` reads `keystatus[]`; the scripts use the
   arrow keys, Space (jump), Backspace (restart) and Esc. The pad maps through
   the jfSW ports' `patch_padkeys.py` key table (d-pad/left stick = arrows,
   B = Space, Start = Esc, Select = Backspace).
6. **Data**: everything in the game folder as-is (`tiles000.art`, `palette.dat`,
   the `.map` and `.lua` files, `music\`, `waves.kwv`, `lualibs\`); `run.bat`
   shows the invocation (`-e engine/ -w W -h H top.lua`).
7. **Rights**: `legal\hackerslic.txt` (the game) and `legal\buildlic.txt`
   (the engine). The port would be a clean reimplementation of the host from
   its decompile, not a redistribution of maxbuild.exe; ask the authors (the
   scene.org release lists the contact) before publishing.

Effort estimate: 2-3 days, most of it the wrappers (mechanical) and the sound
path; the scripts themselves need no change.

Note: the GhidraMCP server in this Claude session still had the Divoom library
loaded (a `/mcp` reconnect switches it to `maxbuild.exe` via
`~\ghidra-mcp\target.txt`), so this decompile was made with headless Ghidra
(`scratchpad\ghidra\scripts\DecompileAll.java`) instead; the result is the same
Ghidra 12.1.4 decompiler output.

## Done (2026-11-19)

The plan above was carried out as written: `build-tools\src\skilander.c` + `luabind.c` on the
Witchaven port's jfbuild, Lua 5.3.6 built in, kenbuild's KDM sound with `setvolume` groups
(`patch_kdmvol.py`), the pad as keys (`patch_skipad.py`), `q_skilander.sh` to build. Set
`games\dnk\jfSW_SKILANDER` runs on the SS1 (intro, menu, tutorial level). See the set's README.
