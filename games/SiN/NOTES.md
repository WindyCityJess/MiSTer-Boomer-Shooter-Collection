# SiN on the MiSTer (work notes, WindyCityJess, started 2026-12-10)

Local only for now: the game code is Nightdive's sin-ex-game, whose license allows non-commercial use with the game
only, so nothing of it goes into a public repository without Jess's OK.

## Sources (WSL ~/sin)
- `sin-engine/` (https://github.com/shavargo/sin-engine, GPL-2, id's Quake II source plus SiN formats; branch
  `mister`): Linux SDL2 client + ref_gl. Changes: `sin/glu/` (gluBuild2DMipmaps/gluScaleImage, no libGLU on the
  targets), a desktop GL compatibility context in `sdl/glimp_sdl.c` (EGL drivers hand out GLES otherwise).
- `sin-ex-game/` (https://github.com/NightDive-Studio/sin-ex-game, SiN Gold game DLL; branch `mister`): builds with
  GCC by `~/sin/game-build/build.sh <outdir>` (compat.h forced include, lowercase header aliases in inc/). Source
  changes: Container_Error/Warning (two-phase lookup), const copy constructors and const reference parameters
  (MSVC bound temporaries to non-const references), Path_New/Path_AddNode (Path incomplete in navigate.h's
  template), friend functions declared at namespace scope, Actor methods not `inline` in actor.cpp,
  `extern "C" GetGameAPI`, archive sizes read and written as 32 bits (the files hold 32-bit size_t).
- Data: Jess's GOG SiN Gold, C:\Users\Jess\Home\Games\Sin Gold (base/pak0.sin, pak1.sin, pak3.sin: SPAK;
  `build-tools/spak.py`). SiN: Reloaded's packs (SRPK, `build-tools/srpk.py`) hold the same original-format data in
  pak0.sin plus Nightdive's HD extras; not needed.

## State (2026-12-10 evening)
- PC, Linux x86-64: `sin_client +map bank` with ref_gl (SDL_VIDEODRIVER=offscreen,
  SDL_VIDEO_GL_DRIVER=libGL.so.1): the first level plays (Blade, weapon, HUD), screenshots by `screenshot`.
- Software rendering (the hybrid core's need): sin-engine's ref_soft is plain Quake II. SiN's own software
  renderer data is in the paks: `maps/<map>.pal` (148,224 bytes = 768 palette + 16 KB colormap 64x256 + two 64 KB
  blend tables) and pics/default.pal. Plan: ref_soft with RBSP loading, SWL textures remapped to the map palette,
  SINMDL models through the alias-model rasterizer, TGA pics remapped; then ARM, the hybrid core from the template.

## Software renderer (ref_soft) progress, 2026-12-10 night
Working on the PC (320 x 240, SDL backend `sdl/rw_sdl.c`, `+set vid_ref soft`; the player config
`base/players/blade/config.cfg` also holds vid_ref): bank renders with SiN's palette and lighting, the HUD complete.
- `ref_soft/r_sin.c`: .pal palettes (colormap at 0, blend table at 16384 = vid.alphamap, a third of the source as
  `t[src + dst*256]`, two thirds the other way round; the second 64 KB table is NOT a blend), a 5-5-5 inverse table,
  SWL / TGA images keep their source and are mapped again at every palette change.
- `ref_soft/r_sin2d.c`: the "3D" 2D calls (fractions of the screen, y up; Pic3D scale = a fraction of the screen a
  texel, 1/320), tints and blends by tables, Draw_FadeScreenSiN, Draw_FillSiN (float colour), `sin_drawlog 1`.
- r_model.c: RBSP, 180-byte texinfo (translucence float @0x7c; SiN's 0x10/0x20/0x40 = not lit / not filtered /
  conveyor, not Quake II's trans/flowing), 36-byte faces, MAX_MOD_KNOWN 1024 (bank has 406 submodels), unknown model
  types skipped (SiN .def models and SPRT sprites: TODO).
- Big surfaces: extents to 2048, blocklights 128x128, cache width 2048, 4 MB surface cache; "not lit" = full bright.
- LoadTGA from ref_gl (type 1 colour-mapped: 90 of SiN's pics).
Patches are kept as scripts in the session scratchpad (scratchpad/sin/src) until committed.

## On the SS1 (2026-12-10, 21:50)
- Installed as the set `jfSW_SIN` on the jfSW hybrid core (as Terminator's sets): `games/dnk/jfSW_SIN/` with `sin`
  (the engine, ref_soft linked in), `base/gamearm.so` (the game library), `base/mister.cfg` (pad bindings),
  `danik_hybrid_launch.sh` (SkyNET's with the names changed; `SIN_ARGS` in `eduke32_env.sh` adds to the command
  line, e.g. `+map bank` for a test), `mh_message`, and SiN Gold's base/ data (pak0/1/3.sin, default.cfg,
  autoexec.cfg, global/, locale/). Menu entry `_Other/dnk-SiN.mgl`.
- Measured: the logon screen and the first level (bank) at 60 fps, 300 of 300 frames on time, a frame done within
  13-16 ms of its field; 217 MB resident in the level.
- Build: `~/sin/build_mister.sh` in WSL (cross toolchain ~/ionfury/bin): ref_soft + its helpers linked into one
  object with only GetRefAPI global (ld -r, objcopy -G), the engine with mister/{vid,rw,in,snd,main}_mister.c and the
  hybrid library's sources, -no-pie, dynamic glibc (2.27 at most; the SS1 has 2.31); the game library with
  -static-libstdc++ -shared-libgcc -DNDEBUG.
- The engine and game patches (not public: the game code is Nightdive's, non-commercial licence):
  C:\Users\Jess\Home\Claude\sin-port\ (engine-patches, game-patches, build scripts).

## Open
- A playtest with a pad (the bindings in base/mister.cfg; the logon screen takes Menu OK = Enter).
- SiN's SPRT sprites (explosions, smoke) and the sky (env/*.tga) in ref_soft; model skins/poses against ref_gl.
- HUD margins (the 240-line rule), the jfSW core's OSD pages, logos and the README per Danik's rules.

## Playtest fixes (2026-12-10/11)
- Start-up crash "Couldn't load pics/colormap.pcx": the renderer restarted and the palette counted as not loaded.
- Menus unreadable: the console font was mapped before the palette existed (now remapped after it loads).
- No sound: SiN's .wav files are IMA ADPCM (format 0x11), decoded in `client/snd_adpcm.c`; stereo files mixed
  down; and Quake II's C 8-bit mixer used `snd_scaletable[vol >> 11]` (always the zero row) - now `>> 3`.
  SS1: 81,640 non-silent frames from two test sounds.
- Right stick: an 8BitDo pad in D-input mode has it on Linux's Z / RZ, which Main_MiSTer does not pass to the
  core (analog_rx stays 0 in every port); the hybrid library's new `MH_ReadRightStick()` reads it, SiN uses it
  when analog_rx / analog_ry are 0.
- Crash firing in bank: R_DrawAlphaSurfaces read past a surface cache; SiN's translucent surfaces are drawn opaque
  for now (open), and the poly span code clamps its rows and texels.
- The opening cinematic (map intro_start, New Game) draws black: sin-engine's client has no camera view (cuecamera)
  or script fades; the game runs on behind it and hands over to the next map. Open.
- Test hooks: `SIN_SVLOG=1` (server clock, pause, client loadmap/pause, SDL sound ring), `SIN_SCRIPTLOG=1` (every
  script command, player ready), and every 10 s "mister input:" in the MiSTer log (pad and sound output).
- Sticks ignored: SiN's default.cfg sets `in_joystick 0`; mister.cfg sets it to 1 (2026-12-11, Jess: both sticks
  work, sound works).
- Crash at the opening cinematic's hand-over (map change): `Archiver::WriteEvent(*animDoneEvent)` with a null
  pointer, whose `&ev == NULL` test GCC deletes; the game library is built with `-fno-delete-null-pointer-checks`.
  Found with the crash handler in mister/main_mister.c (the stack in the log; addr2line against sin.sym and
  gamearm.so.sym). Also `-DNDEBUG` for the engine (a stock BoxOnPlaneSide assert fired).
- A pause left from the menu after a map change: cleared while the game has the input (in_mister.c).
- The loading console is drawn full screen (Quake II's top half looked cut off).
- Own core since 2026-12-11: `_Other/dnk/dnk-SiN_20261211.rbf` (hybrid template, Quartus 17.0 on the PC, no MIDI,
  HUD edge bottom only, J1 Fire/Use/Jump/Crouch/Next Weapon/Use Item/Inventory/Menu on R B A L Y X Select Start),
  `games/dnk/SiN/` (program `SiN`, logo from SiN's title art, OLED icon Blade's HUD face). The core's sources
  (template output) are kept privately with the port; the jfSW_SIN set is replaced (data moved, not copied).
- Training froze: using a wall terminal puts Blade in console mode (camera on it) until the client sends
  `exitcon`; sin-engine sends no console states, so the client had no such console and never left. The client
  now leaves at once. In-world terminals (SURF_CONSOLE faces, layouts and menus) are still not shown: TODO.
- Rumble: heavy motor on damage (by health lost), light motor per shot; off outside play.
- World consoles (terminals) are shown (2026-12-11):
  - The client never received its console commands. With `SIN_MP` the text of `svc_console_command` went to the
    command buffer, where sin-engine's stubs swallowed fades, screen prints, overlays and pickups, and "use con_x" went
    to the server as the game's own use. It now goes to the 3D console parser (`CONSOLE_ParseCommandString`).
  - The server sent no console state; now each frame it sends the changes of the game's consoles (create, layout,
    menu file, scrolling text, colors, focus, active) as those commands.
  - The client draws each visible console into a 256x192 picture (one a frame, unchanged ones skipped); the software
    renderer puts it on the console's screen face (SURF_CONSOLE 0x4000, made 16 times denser at load, fullbright).
  - "No draw" faces (0x80, the use triggers in front of every console and door) were drawn by ref_soft; skipped now.
  - The overlays (mission computer, generic overlay, scores, spectator) are drawn only when STAT_LAYOUTS asks.
  - Test hooks, by environment only: `SIN_TELEPORT="x y z"` (server, once), `SIN_VIEW="x y z yaw pitch"` (client
    view), `SIN_CONDUMP=<dir>` (console pictures as PPM), `SIN_SVLOG=1` (console commands both ways).
- Opening cinematic shown (2026-12-11): sin-engine never set `cls.renderFrametime`, which the 3D console's fades,
  dialog text and center prints count down with, so the opening's fade-in ("fo 0.1", then "fi 3.1") never ended and
  the screen stayed black (levels' typed captions never ran either). Set each frame now. In camera views the gun no
  longer hangs in view (the view weapon only while the game marks it RF_VIEWERMODEL), and the HUD is drawn only with
  DRAW_STATS (hidden in cinematics). `SIN_NOPAUSE=1` keeps an unfocused PC window from pausing, for tests.
- Sprites at SiN's size (2026-12-11): the sprite script's `scale` and the entity's scale (explosions, effects) are applied in R_DrawSprite (a texel was a world unit before).
- Glass see-through again (2026-12-11): SiN's texinfo translucence gives TRANS33 (0.5 and up) or TRANS66; glass wider
  than 256 texels stays solid. Found with the AddressSanitizer build (sin-engine/build-asan) on bank, intro,
  intro_start and training, all clean for 45 s now:
  - polygon spans off the screen (and the end marker of an empty span list) are skipped before any address is made;
  - a model's texel reads stay inside its skin (SiN models step slightly past the skin's edges), and its texture
    coordinates are scaled to the skin it is drawn with;
  - console screens are made denser per texinfo (16/8/4/2, biggest face within 256 texels): a fixed 16 made a 336x256
    surface on intro ("D_SCAlloc: bad cache size").
