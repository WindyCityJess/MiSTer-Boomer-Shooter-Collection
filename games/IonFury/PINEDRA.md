# Ion Fury on the Pinedra GPU core

A second build of Ion Fury (EDuke32 `FURY=1`) for [Pinedra](https://pinedra.ai)'s fixed-function GPU core: the hybrid
build's game (the house pad layout, rumble, L4/R4 quick save and load, the cheats, saved games) with the picture drawn
by EDuke32's OpenGL renderer, Polymost, through Pinedra's OpenGL 1.x driver instead of the ARM's 8-bit classic renderer.
The hybrid build (`games/dnk/EDuke32_FURY/fury` on the EDuke32 core) is unchanged and stays the default.

Started from `_Other/Ion Fury (Pinedra).mgl` through Pinedra Collection's `cores.d`
(`pinedra/cores.d/boomer_shooter_collection.txt`: `Ion Fury (Pinedra)|/media/fat/games/dnk/EDuke32_FURY/pinedra/run.sh`).

## Why a new renderer path

Pinedra Collection's own Duke Nukem 3D runs EDuke32 at revision `d4bf1af2` (2018-02-15), the last one whose Polymost
was fixed-function. Ion Fury, and Aftershock above all, needs a 2026 EDuke32: about 4,000 commits later, by which time
Polymost draws everything through GLSL (`polymost1Vert.glsl`, `polymost1Frag.glsl`), persistent mapped buffers and
sampler objects, none of which Pinedra's driver has (no `glUseProgram`, `glMapBufferRange`, `glGenSamplers`). So this
build gives the current Polymost a fixed-function path, `POLYMOST_GL1`.

### What the shader did, and how GL 1.x does it

With indexed-colour textures off (`r_useindexedcolortextures 0`: a true-colour texture for each tile and palette, as
Polymost made them before the shader), polymost1's fragment shader reduces to:

| Shader | GL 1.x |
|---|---|
| `color = texture * v_color` | `GL_MODULATE`, the shade as `glColor` (Polymost already computes it, `getshadefactor`) |
| fog factor `(gl_Fog.end - z) * gl_Fog.scale` when `u_fogEnabled` | `GL_FOG` linear, on and off by `polymost_setFogEnabled` (start and end as Polymost sets them) |
| `u_useColorOnly`: no texture | `GL_TEXTURE_2D` off (`polymost_useColorOnly`) |
| `u_clamp`: `fract()` or `clamp()` of the coordinates | the bound texture's wrap modes, after every bind and every `polymost_setClamp`; a texture made clamped (sprites) stays clamped |
| vertex shader: `gl_ModelViewProjectionMatrix * u_rotMatrix * gl_Vertex` | the rotation multiplied into the modelview matrix after every load (`glbuild.h`: `glLoadIdentity`, `glLoadMatrixf`, `glPushMatrix`, `glPopMatrix`, `glMatrixMode` wrapped; `buildgl_gl1SetRotation`) |
| detail and glow maps, palette emulation, NPOT emulation, colour correction, shade interpolation | off |

The polymost1 program stays as an id that is never given to `glUseProgram`, so every setter's "is the program current"
check passes and each does its fixed-function part; uniforms are no-ops. The tile sheets and palette textures (indexed
mode only) are not made. Any GL function the driver lacks gets a stub that logs once (`buildgl_gl1StubMissing`), never a
NULL pointer.

One bug the shader path never hit: `polymost_glreset()` (a texture cache reset) deletes and remakes the stream buffer, and
deleting a buffer resets the vertex arrays that point into it to client memory at 0; fixed function then read address 0
(the shader path, with persistent buffers on a PC, took another way). The arrays are pointed at the new buffer.

### The game on Pinedra (`MISTER_PINEDRA`)

`MISTER_PINEDRA=1` (`Common.mak`) is the hybrid build (`MISTER_HYBRID`, everything of the game's MiSTer code) with
OpenGL on, Polymer off, the Pinedra runtime's SDL2 (shared) for the window, GL context and sound, and the hybrid library
(`shared/Hybrid_MiSTer`, built with `-DMISTER_PINEDRA`) on its Pinedra bridge for the pad, OSD, rumble and messages.

- `MISTER_SCREEN()` (`mister.h`) is the hybrid core's screen: 0 here, `MH_IsOpen()` there. The 15 kHz modes, the field
  clock, 8-bit frames, 2D art at 240 lines, the render thread and the OSD's menu mask use it; the pad, OSD options,
  cheats, rumble and quick save use `MH_IsOpen()` as before.
- The game is the first of the table found (`MH_PickGame()`'s list needs the hybrid screen; the menu entry names it).
- The pad: `misterPndJoyUpdate()` (`sdlayer.cpp`) reads the library's input words in Pinedra Collection's J order (A, B,
  X, Y, L, R, Select, Start, L2, R2, L3, R3) and gives the game the same buttons as on the hybrid core.
- Sound: the game's SDL sound (the runtime's mraudio) is the one writer of `/dev/MrAudio` (`MISTER_HYBRID_PND_AUDIO=off`);
  MIDI on the emulated OPL3 (Ion Fury's music is OGG).
- Before each swap `MH_PndOverlay()` draws the library's FPS counter, messages and info box.
- glad asks for every GL name whatever version the driver reports (it says 1.4, and has `glGenBuffers` and the like
  under their core names); what it lacks stays a logging stub.

### What made it fast enough (measured on the SS1, level 2 "Trouble in Paradise", 640 x 480)

| Step | ms a frame | Why |
|---|---|---|
| first build | 450 | (and an out-of-memory kill at a level's start) |
| precache off, art cache 224 MB | 450 | memory: ~210 MB used, ~210 MB left; every texture of a level at its load had taken 211 MB more |
| polygons from client arrays, wrap modes cached | 443 | a stream buffer rewritten per polygon; few state changes saved |
| voxels off | 364 | the voxel models' meshes: ~657,000 vertices a frame of the 664,000 |
| fog by texture unit 1 | 78-95 | the driver built a 255-step fog table (7,600 `fog_at` calls) for each new start and end, about 1,000 times a frame: 59 % of its thread |

Where the frame goes now (the driver's `PND_PROF`): the game's thread is the limit, about 67 ms of drawing (Polymost's
CPU work for ~1,800 draws, the CON VM's display events) and about 14 ms a game tic; the driver thread ~21-29 ms, the
GPU ~36-42 ms (two samples a pixel; `PND_MSAA=0` saves ~6 ms). A PGO build with the hybrid set's profile gave nothing
(95 ms both). Next steps, not done: Polymost's drawing on a thread of its own (core 1 has room beside the driver), fewer
draws (walls batched by texture), the voxel meshes made smaller.

## The pad

The house layout (`tools/MiSTer_Tools/tools/mappings/Gamepad_Mapping.py`):

| Button | Does |
|---|---|
| Left stick | walk, strafe; the menus |
| Right stick | turn, look up and down |
| D-pad | walk and strafe; the menus |
| A | jump; Menu OK |
| B | open, use; Menu Back |
| X | use the pocket item (held + d-pad left / right: previous / next item) |
| Y | next weapon |
| L | crouch |
| R, R2 | fire |
| L2 | quick kick (Ion Fury: quick swap baton) |
| L3 | aim down the barrel (on / off; the hybrid build has it on R3, its L3 run toggle does nothing in Ion Fury, which always runs) |
| R3 | center the view (the house layout) |
| Select | map |
| Start | menu (on release) |
| Start + L3 / Start + R3 | quick save / quick load |
| L4 / R4 (8BitDo Pro 2, D-input) | quick save / quick load |

Either player's pad plays (a pad Main_MiSTer made player 2 or later: another pad or the Companion's virtual
controller came first): the game reads players 1 and 2, and `MISTER_HYBRID_PND_ANYPAD=1` (`run.sh`) has the bridge fold
players 3 to 6 into player 2. The D-input 8BitDo needs a button map for the set name on Pinedra's core:
`/media/fat/config/inputs/Ion Fury (Pinedra)_input_2dc8_6006_v3.map` (in this folder): the d-pad from the hat
(KEY_EMU 0x300 + ABS code x 2 + direction: HAT0X 16, HAT0Y 17, so 0x321 0x320 0x323 0x322), then Pinedra's J order as
Q3 Team Arena's map has it. Q3's own map takes the d-pad from the left stick (0x300-0x303). Without a map Main_MiSTer
passed nothing but L2/R2, L3/R3 and L4/R4, which the library reads from Linux.

### The playtest (SS1, 2026-12-12)

From the installed menu entry (Pinedra Collection's daemon starting `run.sh`), with a virtual copy of the 8BitDo
(`games/AlienResurrection/build-tools/pad_8bitdo_test.py`, created before the core like a connected pad) and
`MISTER_HYBRID_PADLOG=1` / `MISTER_HYBRID_RUMBLELOG=1`, screenshots by `MISTER_PND_SHOTS_MS`:

- A through New Game, the episode and the difficulty into E1L1 ("Entering: The All-Seeing Eye");
- the left stick Move Forward, d-pad up Move Forward and d-pad left Strafe Left (the hat map), the walk on screen;
- the right stick looked up, R3 `gamefunc_Center_View`;
- R `gamefunc_Fire`, ammo 60 to 59, rumble "255/255 to the pads: a pad with rumble" (the level's own effects rumble
  at about 100 too);
- L4: the save menu with the captured picture (the first quick save of a session asks for a slot), A and A: "Saved:
  save0086.esv"; L4 again: the quick save at once ("Saved: save0086.esv", "Game Saved"); R4 in play: the quick load
  (the level faded in again from the save);
- earlier, under the test set name: B Use/Open, X Activate Pocket Item, Y Next Weapon, L Crouch, Select Map, R2 Fire,
  L2 Quick Swap Baton, Start the menu, L3 aim down the barrel.

Three bugs it found, fixed:

- **The bridge read no input at all** after the core restarted its event ring (`shared/Hybrid_MiSTer` 04542b36cd): the
  reader's position wrapped past the count and no entry's sequence number matched again.
- **A save stopped the core:** the core keeps at most 4,096 state snapshots a frame, and a save draws the view twice in
  one frame for its picture (5,270). The capture now ends its own frame (`game.cpp`, after `G_ReadGLFrame()`).
- **Heavy views reach that limit by themselves** (about 4,200 draws a frame in E1L1's opening area): the GL1 layer
  counts the draws of a frame and drops those past 3,950, the 3D view's past 3,500 (the farthest polygons), so the HUD
  and the menus keep room (`glbuild.cpp`, `GL1_FRAME_BUDGET`; logged as "GL1: a frame of N draws"). No visible holes in
  the screenshots; fewer draws (batching walls of one texture) would be the real cure.

The main menu's painted background was black: the title sequence sets it up, and `MISTER_HYBRID_NOINTRO=1` (taken
from the hybrid set) skipped it; `run.sh` lets it play now (the hybrid set's menu is black for the same reason).
`MISTER_GL1_NOWRAPCACHE=1` and `MISTER_GL1_NOBUDGET=1` switch the wrap-mode cache and the draw budget off for a test.

Testing notes: the daemon puts every program it did not start into `SCHED_IDLE` while a game runs, so a test's pad
script must be put back by something the daemon started (the test `env.sh`, which `run.sh` sources); a virtual pad
created after the core became player 3 (the real 8BitDo and the Companion's virtual controller come first).

Rumble: the game's (weapons, damage) through `MH_Rumble()`, scaled by nothing on Pinedra Collection's OSD (100 %).

## The OSD

Pinedra Collection's own string (`pinedra-gpu/fpga/confstr/pinedra.txt`): its Video page (held by Collection's settings),
Quit to Pinedra Collection, and its Cheats page, which `run.sh` maps onto the EDuke32 build's cheat bits
(`MISTER_HYBRID_BITMAP`): God mode and No clipping on / off by each press, Give all (the hybrid OSD's "Everything"),
Next level. Full health and Infinite ammo have no EDuke32 bit and do nothing.

## Building

In WSL, no Docker (the collection's toolchain in `~/ionfury/bin`, the Pinedra runtime's dev bundle in `~/pinedra`):

```sh
games/IonFury/pinedra/build.sh arm    # -> ~/fury-pinedra/out/arm/fury (stripped) + fury.debug
games/IonFury/pinedra/build.sh host   # -> ~/fury-pinedra/out/host/fury (this PC, Mesa: the renderer's test bed)
```

The source tree is `~/fury-pinedra/eduke32`: the EDuke32_MiSTer tree's `eduke32` (dce2c7823 with its uncommitted
MiSTer work, as built for the hybrid `fury`) plus `eduke32-pinedra.patch` (this folder).

`tools/patch_*.py` are the scripts that made parts of the patch (idempotent); the patch itself is the source of truth.
`build.sh arm pgo` builds with the hybrid set's profile (no gain measured).

## On the SS1 (installed 2026-12-12)

| Where | What |
|---|---|
| `games/dnk/EDuke32_FURY/pinedra/fury` | the program (`out/arm/fury`; this folder's `pinedra/fury`, md5 66ccdd78 since 2026-12-17) |
| `games/dnk/EDuke32_FURY/pinedra/run.sh`, `ashock.def` | from this folder (`run.sh` writes `fury.cfg` and `autoexec.cfg` at every start) |
| `_Other/Ion Fury (Pinedra).mgl` | the menu entry (Pinedra Collection's core, set name `Ion Fury (Pinedra)`) |
| `pinedra/cores.d/boomer_shooter_collection.txt` | the line `Ion Fury (Pinedra)\|/media/fat/games/dnk/EDuke32_FURY/pinedra/run.sh` (the file before it: `ss1tool_backups/fury_pinedra/`) |
| `config/inputs/Ion Fury (Pinedra)_input_2dc8_6006_v3.map` | the D-input 8BitDo's buttons on Pinedra's core (a copy of Q3 Team Arena's) |

Started from the menu entry, Pinedra Collection's daemon runs `run.sh` (seen in `/tmp/pinedrad.log`), the game reaches its
main menu, and loading another core ends it (SIGTERM, "the core went away"). The game data, the hybrid set's saved
games (listed in the save and load menus) and its sounds come from the set folder through `-j`; this build's settings
and its own saves stay in `pinedra/`.

While a game runs, the daemon puts every other program at the lowest priority (`pinedra_idle.py`): ssh and scripts
crawl, as with every Pinedra game. `run.sh` runs the game at normal priority (`FURY_PND_NICE`); at -20, as the other
ports have it, the game never idles (it is CPU-bound) and starved everything for minutes.

## Enemies popping in and out (2026-12-19)

Jess: "the enemies pop in and out". The log of that session (E1L1) showed the draw budget dropping 86 to 1,169 draws
a frame ("GL1: a frame of 3549 draws: ... past the core's budget not drawn"). Polymost draws the walls nearest first
and the sprites last, farthest first, so a heavy view spent the world budget on walls and the sprites were the draws
dropped: the enemies, the nearest of them last of all. Now (`glbuild.cpp`, `buildgl_gl1SetMasks` from
`renderDrawMasks`) the walls may use the world budget (3,500) less a reserve and the sprites all of it; the reserve is
the last frame's sprite draws and those it had to drop, plus a quarter and 32, at most 1,500. What gives way in a heavy
view is the farthest walls. A dropped draw no longer counts against the budget (it used to, which ate it the faster).
Seen on the SS1 (E1L1, the log now says "sprites: N drawn, N dropped, N held for them"): in ordinary views no sprite
was dropped, but the opening area's heaviest view has about 1,830 sprite draws plus up to 479 more, over the first
reserve's 1,500. Second step: the reserve may reach 2,500, and a sprite pass (each `renderDrawMasks` of a frame keeps
its own count from the last frame) that will not fit in what is left skips its first draws, the farthest (sprites are
drawn back to front). After it, in the same run: 0 sprites dropped in every logged frame but one changeover frame (75,
the farthest); the walls gave up to about 1,970 draws in the heaviest frames, with no hole visible in the
screenshots (the far skyline at most a little sparser).

Also reported: "sometimes a grey box is drawn over the whole enemy" (a death animation?). **Fixed 2026-12-19**
(`tools/patch_gl1_tileload.py`). Live enemies too were drawn as a box the sprite's size filled with another picture:
horizontal streaks of other textures on the SS1, noise on the PC. Reproduced on the PC build (Mesa) and traced there
(a logging build: what drawpoly binds for the cultists' tiles, and each texture dumped):

- `renderDrawMasks` asks `polymost_spriteHasTranslucency` (with `usehightile` on) whether a sprite has translucent
  texels before it is drawn; that fetches the sprite's texture (`DAMETH_MASK | DAMETH_CLAMPED`, method 5) without
  loading the tile. Upstream gets away with it because a map's tiles are precached; this build has `r_precache 0`
  and reads ART on demand, so the first sight of an enemy's frame made its texture from a tile not in memory
  (logged: palette 102, `waloff` 0; the shadow's texture, made a moment later, found the tile loaded).
- `gloadtile_art`'s placeholder for a tile not loaded fills one texel but kept the tile's size: the upload was a
  full-size texture from an uninitialized buffer (on the Pinedra driver other textures' rows, streaked), opaque in
  places, and cached for good (`tileLoad` invalidates only indexed textures, which the GL1 build does not use).

Now both translucency checks (sprites and masked walls) load the tile before the fetch, and the placeholder is a real
1 x 1 texture. Seen after the fix: the cultists whole on the PC and on the SS1 (`fury` md5 ff0e16ca). Ruled out on
the way: the driver's non-power-of-two path, the view thread, ART on demand by itself, texture unit 1.

### The play test's hook (2026-12-19)

`MISTER_TEST_SPAWN="label[,count[,distance[,after_s]]]"` (game.cpp, `pndTestSpawn`, off without the variable):
`after_s` seconds after a level is first in play, `count` actors of that CON label (`A_CULTIST`) or tile number,
spread across about 45 degrees in front of the player, at the farthest open floor up to `distance` that holds the
player's height and is in sight. It logs each ("MISTER_TEST_SPAWN: A_CULTIST (tile 12096) at x y z, sector s"),
each hit on one ("hit k (health a to b)") and its death ("killed k"). Ion Fury's level openings have no enemy in
reach of a blind player; the play test's profile (`pinedra/agent_ionfury.json`) uses
`A_CULTIST,2,1100,12` in E1L2.

## Where E1L1's opening view spends its time (2026-12-19)

Measured on the SS1 (`fury` md5 ff0e16ca, E1L1 from the start, no input, 640 x 480; `PND_STATS=30`,
`MISTER_GL1_STATS=30`, then `PND_PROF` and the driver's `profsym.py` over the last 37 s):

- 220-273 ms a frame (about 4 frames a second); the core 31 ms a frame; the driver's own thread 32 ms of CPU a frame.
- A frame: about 2,680 draws, 2,340 texture binds (nearly one a draw), 15,400 fog calls (half of them unchanged
  values), at most about 2,000 state snapshots.
- **The game's thread is the limit**: 28.7 s of CPU in 37.3 s (77 %). The CON scripts' interpreter (`VM_Execute`)
  27 %, their variables (`Gv_GetVar`, `Gv_GetArrayOrStruct`) 11 %, collision (`getzrange` 10.6 %, `inside` 8.7 %,
  `getzsofslopeptr` 2.9 %) 22 %, `G_MoveWorld`, `A_InsertSprite`, `hitscan` a few % each.
- The view's thread (Polymost: `domost`, `drawpoly`, `drawalls`, the scan) 9.5 s in 37.3 s (25 %): the walls are not
  what holds the frame rate. Merging walls of one texture into fewer draws would cut the GPU's work and the draw
  budget's dropped far walls, but not make this view faster; it was not done.
- Next, by the numbers: the scripts' tic (as the 2026-12-17 notes found for level 2). `inside()` walks every wall of
  a sector; a per-sector bounding box would cut it, but Ion Fury moves walls (doors, lifts), so the box would need
  keeping up to date; worth it only with a call graph showing who calls `inside` (the profile's callers are
  unknown for 92 % of its samples).

## The game's tic: call graph and shortcuts (2026-12-20)

**Result** (SS1, E1L1 from the start, no input, `MISTER_PND_PHASELOG=1`, the installed `fury` md5 f339cf5c and
`run.sh`):

| | before (ff0e16ca) | now |
|---|---|---|
| game tics a second (30 = real speed) | 19.3 | 24.3 |
| frames a second | 3.4 (294 ms) | 4.0 (249 ms) |
| a tic | 44.6 ms | 38.8 ms |

**The call graph.** The PC build under Valgrind's callgrind (`--toggle-collect='G_DoMoveThings*'`: only the tics),
E1L1 with the view on the game's thread, 81 and 216 tics; `callgrind_annotate --tree=both` gives every function's
callers and callees with counts. The game's tic, inclusive:
- `G_MoveWorld` 100 %: the two world events (`EVENT_PREWORLD`, `EVENT_WORLD`) 55 %, the actors' scripts 31 %
  (`A_Execute`, ~920 actors a tic), the player's script 11 %, the effectors 1.4 %.
- Under the scripts: the interpreter (`VM_Execute`) 26 % of the tic by itself, the variables (`Gv_GetVar`,
  `Gv_GetArrayOrStruct`, `Gv_SetVar`) 26 %; `getzrange` 11 % (from `fall` through `A_GetZLimits`, ~350 a tic, and
  `A_MoveSpriteClipdist`); `getsectordist` 7-15 % (from `clipmove`'s wall test, the scripts' `getflorzofslope`, and
  `getzrange`); `updatesectorz` 7 % (the scripts' rain: `sectors.con` line 5479 drops raindrops at random points
  around the player, and each point outside the map makes the engine try all ~2,200 sectors); `S_StopEnvSound`
  8.7 % in two calls; loguru's crash-log context ~2 %.
- By script (the hybrid build's `MISTER_HYBRID_CONPROFILE=1`, the PC with the view on its thread): `EVENT_WORLD`
  2.6 ms a tic (the rain), the actors 3 ms (`A_CULTIST`, `APLAYER`, `A_CLOCK`, `A_BIGASSFAN`, the bottles and
  roaches), `EVENT_PREWORLD` 0.7 ms (a loop over every actor), `EVENT_DISPLAYROOMS` 2.6 ms a frame.
- On the SS1 (`PND_PROF`, this build): the game's thread 92 % busy - `VM_Execute` 31 %, `getzrange` 10.5 %, the
  variables ~16 %, `inside` 6 % (8.7 % before), `getzsofslopeptr` 3.6 %; the view's thread only 28 % busy.

**What changed** (all `MISTER_PINEDRA`, in `eduke32-pinedra.patch`):
- `S_StopEnvSound` (`sounds.cpp`) stops each matching voice once and returns: it scanned again after each stop until
  the sound's playing bits were clear, and a voice the mixer had finished but not yet handed back kept its bit, so
  the game's thread spun until the audio thread's next round.
- loguru's `ERROR_CONTEXT` per actor and per event (`gameexec.cpp`) is left out (two thread-local entries an actor).
- Flat sectors (`build.h` `PND_SECTOR_SLOPED`, `getcorrectceilzofslope` / `getcorrectflorzofslope`, seven sites in
  `clip.cpp`): the engine clamps a point into a sector (`getsectordist`, all its walls through `inside()`) before
  reading the sector's height there; a flat ceiling and floor have the same height everywhere, so the clamp is
  skipped. Exact: the height readers return the stored height for a flat surface without looking at the point.
- Floor sprites in `getzrange`'s sprite loop: a floor sprite farther than its corners can reach is passed over
  before the corners are worked out (`sintable` is +-16384, so each rotated offset is at most a quarter of its
  length; the push adds `walldist + 4`; `get_floorspr_clipyou` is 0 outside the corners' box). Checked with
  `MISTER_PND_CHECKFAST=1` on the PC: 2.66 million skips, none where the sprite would have clipped.
- `run.sh`: `MISTER_PND_SHOWVIEWTHREAD=1`. The scripts' skybox view (18 ms a frame) went to the game's thread when
  the last view took 30 ms or more, which in Ion Fury is always; but here the game's thread is the one that is full
  (a tic alone takes ~40 ms, 30 are due a second) and the view's thread has room. 19.7 -> 20.8 tics a second.

**Measured inside one run** (`MISTER_PND_ABTEST=1`: the shortcuts on and off by turns of 64 tics, a line every 512
tics with each half's average tic; two runs of the same build differ by +-1.5 ms, more than some of the gains):
the flat-sector shortcut 1.1-1.7 ms a tic (about 4 %), with the floor sprites 1.1-2.6 ms (about 4.6 %); in the
first 512 tics (the level's start) 8-11 ms. On the PC the same switch shows 4-14 %.

**Tried and not kept:**
- The scripts' plain variable reads inlined into the interpreter (instead of a call to `Gv_GetVar` each): its own
  A/B still showed 2 ms, but both halves were ~3.5 ms slower than without it - 86 KB more code in `VM_Execute` and
  the Cortex-A9's 32 KB instruction cache (the same reason LTO gave nothing on 2026-12-14).
- A bounding box per sector for `inside()` and the rain's full scans: walls move through generic pointers (the
  sliding doors' animations, the view's interpolations, the scripts' structure writes), so the boxes cannot be kept
  exact cheaply; checking a copy of every wall before each use reads as much memory as the scan it would save.
- The divisions (`tabledivide64`, 2.3 % on the SS1): already the hybrid build's FPU division.

**Next, by the numbers:** the rest is the scripts themselves (the interpreter and its variables ~47 % of the game's
thread) and `getzrange`'s loops over the sprites near each falling actor. The rain (`EVENT_WORLD`) is the largest
single script in this view; Ion Fury has no setting for it.

**Memory while the game runs (garbage collection's counterparts, 2026-12-20):** nothing to gain.
- The art cache (`cache1d`, 224 MB; `MISTER_HYBRID_CACHELOG=1`): after the level's start (91 tiles read) no block
  allocated, evicted or read again in 140 s of E1L1; 57 MB locked, 158-165 MB free. `ageBlocks` is 0.01 %.
- `malloc` / `free`: none among the SS1 profile's hot spots (the game's thread's libc time is `memcpy`); on the PC
  nearly all calls come from Mesa, which the SS1 does not have.
- The GL state cache's hash (`inthash_add` / `delete` on each texture bind) allocates nothing (open addressing) and
  runs on the view's thread, which has time to spare.
- The view's copy of the world (`mister_port.cpp` `RenderWorldCopy`, the game's thread, every frame): 7.7 ms -
  sectors and walls 3.5 ms (2,878 and 16,369, 640 KB), the sector lists 0.5 ms, the sprites in sectors 3.7 ms
  (~5,800). Copying the sprites in one `memcpy` up to the highest in use was no quicker: the rain's sprites take
  ever higher numbers (11,400 to 14,500 of 16,384 within two minutes), so the copy grows to nearly the whole array.

**Textures that were never drawn (2026-12-21):** half of the textures were indexed-colour copies nobody used.
- The Pinedra driver's texture dump (`PND_TEXDUMP`, with `PND_STATS`) showed 975 of 1,661 textures never drawn,
  969 of them created at the level's start, kept as RGBA copies on the ARM (48 MB) or uploaded to the core (~43 MB).
- Not Polymost's true-colour uploads: those all reach the driver with a filter without mipmaps and go straight
  into the core's memory (setting the filter before the image changed nothing measurable, so it was not kept).
  A wrapper around `glTexImage2D` logging the caller found them: `uploadtextureindexed`, 8-bit `GL_RED` images,
  two for every tile read (`tiles.cpp` `tileLoad`: a masked and a clamped indexed texture, whatever the renderer).
  Fixed-function Polymost never draws indexed textures (`polymost_glinit` sets `r_useindexedcolortextures` 0),
  and the driver keeps an RGBA copy of a `GL_RED` image on the ARM.
- Now not made under `POLYMOST_GL1`. E1L1 at 150 s: 739 textures instead of 1,661; on the ARM 13.3 MB instead of
  78.2 MB; in the core 60.9 MB instead of 104.3 MB; the ARM's available memory 89 MB instead of 58 MB; the game's
  resident memory 191 MB instead of 223 MB. Frame rate and game speed the same.

**`getzrange` once more (2026-12-21):** line-level costs (callgrind on a `FORCEDEBUG=1` PC build): the sprite loop's
walk over the sector lists and the `cstat` test that turns away non-blocking sprites (all the rain's) is about
0.5 % of a tic, the clip-shape check on blocking ones 0.4 %; most of `getzrange`'s own time is its wall loop, exact
geometry. A shortcut for the rain's sprites would save at most 0.5 %, below what the SS1 can measure: not made.

**Test switches** (off by default): `MISTER_PND_ABTEST=1`, `MISTER_PND_CHECKFAST=1` (above). The PC test bed needs
`SDL_AUDIODRIVER=disk SDL_DISKAUDIOFILE=/dev/null` for E1L1: its intro screen waits for the intro sound to end,
which SDL's dummy driver never plays.

## The scripts' time: a profile by script line, three shortcuts (2026-12-22)

**Result** (SS1, `MISTER_PND_ABTEST=1`: the new shortcuts on and off by turns inside one run, 12 pairs of 256-tic
halves each, from the level's start with no input; installed `fury` md5 79bb79ae):

| | new shortcuts on | off | gain |
|---|---|---|---|
| level 21 "Inhospitable Hospitality", a tic | 21.6 ms | 25.7 ms | -4.1 ms (-16 %) |
| level 2 "Trouble in Paradise", a tic | 21.9 ms | 23.0 ms | -1.1 ms (-5 %) |

The phase log now shows level 21 at 21.9 ms a tic and 30 frames a second (22.5 before), level 2 at 22.3 ms and 11.4
frames a second (10.8). Part of that drop is the phase log's own cost, now gone (below); the table is the real gain.

**The profiler** (`MISTER_PND_CONSAMPLE=<microseconds>`, with `MISTER_PND_PHASELOG=1`; `gameexec.cpp`): a CPU-time
timer of the game's thread (`timer_create(CLOCK_THREAD_CPUTIME_ID)`, `SIGPROF` to that thread only) notes at each tick
the program counter, the script instruction being run (`insptr`, and its source line from the instruction word), whose
script it is (the event, or the actor's tile) and `G_MoveWorld`'s phase. A sample inside an engine call keeps the
script line that made it. Written to `/tmp/fury_consample.bin` every 300 frames; `/tmp/fury_consample.txt` has the
script's file table, the event, opcode, variable and array names and `/proc/self/maps`, and `/tmp/fury_script.bin`
the compiled script. `pinedra/tools/consample.py` prints the tables below (with the scripts unpacked from `fury.grp`
for the source lines, a `-g` build's `fury.debug` for the engine's lines: `-g` in `OPTOPT` gives the same `.text`, and
copies of the SS1's libc for samples there). Costs nothing without the switch. 1 kHz on the SS1, 200 s a level.

`MISTER_HYBRID_CONPROFILE=1` works again: it crashed because it printed tile names through `g_tileLabels`, which
points into the label table the script compiler shrinks (reallocates) when it ends; the names now come from the
script's defines (`MiSTer_TileName`).

**The profile before** (SS1, ms of a tic; "own" = the interpreter and its variables, the rest engine calls):
- Level 2 (25.4 ms): `EVENT_WORLD` 9.0 (the items lying about: `fall` in `pickups.con` line 165 for each, 3.6 ms,
  nearly all `getzrange`; the rain: `updatesectorz` in `sectors.con` 5479 1.5 ms, its `fall` and `movesprite` 1.1),
  `EVENT_PREWORLD` 3.8 (all own; its countdown loop, `main.con` 748-759, 1.8), no script 4.5 (`G_RecordOldSpritePos`
  1.2; the phase log's clock 1.2), actors `A_CULTIST` 1.2, `APLAYER` 1.1, `A_ROACH` 0.8, `I_SHOTGUN_AMMO` 0.6.
  By function: `VM_Execute` 8.1, `getzrange` 4.0, `Gv_GetVar` 2.1, `Gv_GetArrayOrStruct` 1.3, `inside` 1.0,
  `getzsofslopeptr` 0.9, `tabledivide64` 0.5.
- Level 21 (27.7 ms): `EVENT_WORLD` 9.6 (the items' `fall` 4.4; the sliding-wall effectors' scan of every wall,
  `sectors.con` 7204-7217, 3.4, all own), `EVENT_PREWORLD` 3.9, no script 4.1 (the phase log's clock 1.5,
  `G_RecordOldSpritePos` 0.7), actors `I_MEDPACK` 0.8, `A_DRONE` 0.7, `APLAYER` 0.7, `I_BOWLINGBOMB` 0.5,
  `A_CRACKSWITCH_1` 0.4 (`findnearspritezvar` in `switches.con` 2452). By function: `VM_Execute` 10.9, `getzrange`
  3.9, `Gv_GetVar` 3.4, `Gv_GetArrayOrStruct` 2.4.
- `getzrange` (PC counts): ~440 calls a tic, each ~3 sectors, ~40 walls and ~37 sprites, half of them blocking. On the
  ARM the walk over the sectors' sprites (a cache miss each) is the largest part, then the wall loop.

**What changed** (`eduke32-pinedra.patch`; `pndFastPaths` bit 1 = the scan and the loop, bit 2 = the clip shapes;
`MISTER_PND_ABMASK` picks the bits `MISTER_PND_ABTEST` flips, default all; `MISTER_PND_CHECKFAST=1` checks them):
- **Scans of every wall or sector for one tag** (`gameexec.cpp` `pndScanMatch` / `pndScanNext`): a `for ... allwalls`
  or `allsectors` loop whose compiled body is exactly `{ ife wall[<loop variable>].<member> <variable> { ... } }`
  passes over the walls whose member differs (for them the interpreter only sets the loop variable, reads two values
  and jumps to the closing brace); the others run through the interpreter as before; the variable ends as the
  interpreter leaves it. Level 21: -2.8 ms a tic. Checked: 20.8 million passed-over walls, no disagreement.
- **The countdown loop** (`pndRangeMatch` / `pndRangeRun`): `EVENT_PREWORLD`'s `for temp range 3072 { ... }` that
  counts down half of `sound_enemy_buffer` each tic (15,000 interpreted instructions) runs natively when its compiled
  body has exactly that shape (any plain global variables, all different; any array and constants), with the same
  array reads and writes and the variables left as the interpreter leaves them; an index outside the array goes to
  the interpreter. Level 2: -1.1 ms, level 21 -1.3 ms. Checked each tic: worked out natively, everything put back, the
  interpreter's run compared.
- **Clip shapes** (`clip.cpp` `PND_CLIPSPRITE_TRY`): no tile in Ion Fury has one, so `clipsprite_try` is not called
  for each blocking sprite in `getzrange` and `clipmove` when the tile's `pictoidx` is -1 (it returns 0 then).
  0.1-0.2 ms, at the edge of what the SS1 can measure; kept for its size (one test).
- **The phase log's cost** (`actors.cpp`): it timed each actor's script with two clock reads; on the SS1
  `clock_gettime` is a system call (no vDSO: the samples sat on libc's `svc`), ~920 actors a tic, 1.2-1.5 ms a tic
  counted as the actors'. Only the CON profiler times them now. Normal play never had this cost.

**Tried and not kept:** prefetching the next sprite in `getzrange`'s sprite walk and in `G_RecordOldSpritePos`
(`__builtin_prefetch`): level 2 A/B -0.05 ms on average, inside the noise; removed.

**Left, by the numbers** (after): the items' `fall` (3.6-4.4 ms: `getzrange` for each item every tic; Ion Fury's
`VM_Fall` asks for it every tic, unlike the original game's every few tics, and a cache of its result would need
every write to sectors, walls and sprites tracked, which go through generic pointers); the interpreter itself
(~11 ms of `VM_Execute` and the variable helpers, spread over all opcodes: the taken branches' jumps through the
bytecode, the dispatch); `EVENT_PREWORLD`'s loop over the actors (~2 ms, all interpreted); the rain's `updatesectorz`
(1.5 ms in level 2: each raindrop point outside the map tries every sector's heights and walls).

## Open

- Checked 2026-12-13 (Unreal Tournament's Pinedra build found that Main_MiSTer sends R as Tab and Start as Enter
  through the core's keyboard): not a problem here. Three R presses in E1L1 fired (ammo 60 to 58) and never opened
  the map, and Start opened the menu without the Enter picking Resume Game (`pinedra_shot`-style screenshots each second).
- **Speed:** about 10 to 13 fps in level 2 at 640 x 480 (78-95 ms a frame), the hybrid build's range at 320 x 200.
  The game's thread is the limit (see above).
- **By hand:** everything above was pressed by a virtual copy of the 8BitDo; the real pad (its feel, the sticks'
  sensitivity, rumble's strength) wants Jess's hands. Saves from the game's own menu want a second A for the name.
- **Voxel models** are off (their meshes are far too heavy for the driver); `FURY_PND_VOXELS=1` turns them on.
- The game's own OSD lines (resolution, stick sensitivity, the hybrid build's cheat page) are not on Pinedra
  Collection's OSD; Collection's Cheats page drives God mode, No clipping, Give all and Next level.

## Testing on the PC

`out/host/fury` with the system's SDL2 and Mesa (`LD_LIBRARY_PATH=/usr/lib/x86_64-linux-gnu`; WSLg's display), in a
folder with the game's files: `MISTER_PND_SHOTS=150,400,800` saves those frames as `screenshots/pndshotNNNN.png`
(`glReadPixels` before the overlay), `MISTER_PND_QUIT=850` ends the program there. `GALLIUM_DRIVER=softpipe` (no JIT)
gives gdb a backtrace through Mesa.

---

This build was developed with the assistance of AI.

## The Cheats page, auto aim, the Duke build (2026-12-13)

- The run script asks for Pinedra Collection's Cheats page (`MISTER_HYBRID_PND_HIDE=1`; the bridge wrote the game's
  empty menu mask over it before). Tested with `MISTER_HYBRID_PND_TESTPULSE`: "god mode on", "very happy ammo
  added" in the log. The page itself needs our patched Pinedra core, which is not installed on the SS1.
- Auto aim on (`cl_autoaim 1` in autoexec.cfg; `FURY_PND_AUTOAIM=0` turns it off).
- `GAME=duke build.sh arm` builds the Duke Nukem 3D game (eduke32) the same way, for the EDuke32 sets.

## The profile, the sky, the view on another thread (2026-12-13, later)

- **Profile** (`PND_PROF`, level 2, 84 ms a frame; game thread 91 % busy): the CON VM 12 % (`VM_Execute`) with its
  variable reads 5 %, `getzrange` 6 %, `inside` 2 %: about a third is the game's tics, a fixed cost a second. Polymost
  (`drawpoly`, `domost`, `drawalls`, the scan) about a quarter, the driver's calls on the game thread 10 %. The driver
  thread is 19 % of the second CPU; the GPU needs 37 ms a frame.
- **The parallaxed sky** was black on the SS1: its vertices lie past the far plane and Pinedra has no
  `GL_ARB_depth_clamp`. `polymost_bufferVert` puts them on the far plane (`MISTER_GL1_SKYFAR=0` turns it off;
  `MISTER_GL1_NODEPTHCLAMP=1` shows the fault on a PC).
- **The view on another thread** (`MISTER_PND_RENDERTHREAD=1`, off by default): the hybrid build's render thread
  with the OpenGL context handed between the threads. It runs, but on the SS1 it is no faster (87-95 ms a frame
  against 84, whichever CPU has the view, with the game's tics running meanwhile), and the picture is dark (the
  game's full-screen mask stays on). Likely the hand-over makes each thread wait for Pinedra's driver thread. Not
  for use; a version with all OpenGL calls on one thread would be the next try. (Done differently on 2026-12-17: see "The game's speed" below; the hand-over itself costs nothing.)
- Turok at `-O3` against `-O2`: the same 50-51 ms.

- Link-time optimization (`LTO=1`): 86.8 ms a frame against 86.0 without, level 2 (2026-12-14): nothing. With PGO,
  the render thread and `-O3` (Turok) that makes four build-level tries without a gain: what is left is in the
  work itself (the CON scripts' tics, about 1,800 draws a frame), and the GPU's own 39 ms a frame is the next wall.
- The first quick save (L4) with no saved game yet saves at once instead of opening the Save menu.

## The game's speed: the view on its own thread (2026-12-17)

A new profile (`MISTER_PND_PHASELOG=1`, level 2 on the SS1) showed what the frame rate had hidden: the game ran at
less than half its speed.

| | frames a second | game tics a second (30 = real speed) |
|---|---|---|
| before (one thread) | 13 | 13 (43 %) |
| now, the heaviest view of level 2's start | 13 | 27 (90 %) |
| now, a light view (facing a wall) | 14 | 28-29 (95 %) |
| now with `MISTER_HYBRID_MAXTICS=3`, the heavy view | 10.8 | 30 (100 %) |

- **Where the time goes.** A game tic alone takes 25-31 ms (the scripts: actors 9-14 ms, `EVENT_GAME` /
  `EVENT_WORLD` 9-11 ms, `EVENT_PREWORLD` / `EVENT_PREGAME` 4.7 ms) and 30 are due a second: nearly a whole CPU. A
  frame takes 46 ms more (the scripts' skybox, a second view drawn by `showview` in `EVENT_DISPLAYROOMS`, 13-17 ms;
  the view 31 ms; the HUD 2 ms). On one thread the loop ran one tic and one frame in turn and dropped the tics it
  owed. The second CPU has Pinedra's driver thread (25 %), SDL's audio thread (18 %), the bridge (4 %) and
  MiSTer_ConsoleMode at low priority.
- **Now** (`MISTER_PND_RENDERTHREAD=1`, set by `run.sh`; `=0` is the old way): the view is drawn by its own thread
  on the second CPU from a copy of the world while the game's thread runs the tics.
  - A frame's display events run back to back on the game's thread, as without the thread: `EVENT_DISPLAYSTART`,
    `EVENT_DISPLAYROOMS`, `EVENT_DISPLAYROOMSEND`, the HUD (`G_DisplayRest`). The HUD's 2D drawing is only noted
    (`engine.cpp`: `misterPndCap...`: rotatesprite, lines, text, clears, the aspect and viewable-area changes
    between them) and drawn over the view when the view thread is done. The first try (2026-12-13) let tics run
    between those events: Ion Fury's scripts keep player state across them, so the palette fade stayed at 63 and the
    pitch never came back (a black or tilted picture).
  - The scripts' skybox is drawn by the view thread when its last view alone took under 30 ms
    (`MISTER_PND_SHOWVIEWMS`), by the game's thread otherwise (`MISTER_PND_SHOWVIEWTHREAD=0` / `1` fixes it): with a
    heavy view both CPUs are full either way; with a light one the game's thread needs the time for the tics.
  - No frame is started from inside a tic (the CON VM's preemption): the loop runs the tics that are due, at most
    `MISTER_HYBRID_MAXTICS` (2) a round, then shows the view. `MISTER_HYBRID_MAXTICS=3` keeps full speed in the
    heaviest views at fewer frames.
  - The loop waits for the view without going round (it reads the pad once a round), and the menu button's pulse
    lasts until two frames were shown with it.
  - Frames with a menu, the overhead map, the help screens or the pause are drawn the old way.
- **The view's return to center** (`player.cpp`, `P_UpdateAngles`): the per-frame step overshot when frames are more
  than a tic and a half apart, and the nine tics of the countdown ended with the view 8 to 50 units off level. Now
  the exact decay for the time passed, and the countdown's end leaves the view level.
- Seen on the SS1 from the menu entry with the virtual pad: walk, fire, the menu opened and closed with Start, quick
  save (L4), quick load (R4), fire after the load; screenshots with the HUD, the level's timer near real time
  (1:03 on the clock at 80 s, 0:28 before).
- Test switches (off by default): `MISTER_PND_PHASELOG=1` (every 300 frames: frames and tics a second, a tic's
  parts, the view thread's times, the game thread's share of `G_DrawRooms`), `MISTER_PND_VARLOG=name,name`
  (`MISTER_PND_VARLOG_EVERY=n` frames: those script variables, the player's pitch, fade, input bits, ammo, mode).
  `MISTER_HYBRID_CONPROFILE=1` crashes this build (not looked into).
- **The Duke-family sets** (the same source, `GAME=duke`, `shared/EDuke32/pinedra/run.sh`) use
  `MISTER_PND_RENDERTHREAD=auto`: the game starts on one thread; the view goes to its thread when a tic and a
  frame's drawing together take 28 ms or more (or three tics are dropped in two seconds), and comes back when a tic
  and a view together take under 24 ms (looked at every two seconds, at least five seconds after the last change).
  The program is `shared/EDuke32/pinedra/eduke32`, on the SS1 as `games/dnk/EDuke32_PND/eduke32`. It has been
  md5 c9e2225a since 2026-12-21, which leaves out the never-drawn indexed textures; it was 485a8906 before.
  - NAM, E1L1 at 150 s: 461 textures before, 169 now; 13.6 MB on the CPU before, 3.8 MB now; 29.1 MB in the core
    before, 9.3 MB now. About 30 % more frames, and the screenshots are the same.
  - In play after the install: NAM, WWII GI, Duke Plus and Duke in D.C.
  - The old program is in git: the same path before commit a8c6762d6. The SS1's backup `eduke32.b1221` was deleted
    on 2026-12-22.
- **On one thread too** a frame was started inside every tic (the CON VM's preemption) even with another tic
  already due: two tics with a frame each took longer than two tics' time, and the tics still owed were dropped.
  Now no frame is started inside a tic while another tic is due.
- Measured on the SS1, level 1 of each (tics a second / frames a second): WWII GI Platoon 22 / 34 before, 30 / 30
  now; WWII GI 27 / 44 before, 30 / 42.5 now; NAM 29.7 / 46.7 before, 30 / 46.6 now. With the thread forced on NAM
  made 32 frames a second: the world copy and the noted HUD cost a light game more than the thread gives, which is
  what auto is for.
- Not done: the tic itself (the CON VM) is the wall now; the audio thread's 18 % of the second CPU has not been
  looked at.
