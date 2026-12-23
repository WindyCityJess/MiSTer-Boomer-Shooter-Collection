# Gunman Chronicles on the Pinedra GPU core

Gunman Chronicles as a program on Pinedra Collection's core, run by the Half-Life Pinedra build's engine
(`games/HalfLife/pinedra`: Xash3D FWGS with its OpenGL renderer, the hybrid library on its Pinedra bridge), so it has
the same pad layout, rumble, L4 quick save / R4 quick load, R3 view centering and the OSD's Cheats page. Started
2026-12-18.

## The game libraries

Rewolf's `gunman.dll` / `client.dll` are Windows x86 with no released source. Their place is taken by hammermaps'
open reconstruction, the [Gunman Chronicles SDK](https://github.com/hammermaps/halflife-updated-gunman) (branch
`gunman`, based on Half-Life Updated, Valve's HL SDK license; "Alpha 2": not every monster or entity behaves as in
the retail game yet), built for ARM:

- `build_gamelibs.sh` (WSL): copies the SDK clone (`~/gunman/halflife-updated-gunman`) to `~/gunman-pinedra/src`,
  applies `patch_arm.py`, cross-builds with `arm_toolchain.cmake` (GCC 14 of `~/ionfury/bin`, Cortex-A9 hard float,
  `-fsigned-char`, `-shared-libgcc`). Output `~/gunman-pinedra/out/rewolf/cl_dlls/client_armv7hf.so` and
  `dlls/gunman_armv7hf.so`; `out/SDK_COMMIT.txt` names the SDK commit built.
- `patch_arm.py`: the x87 flags out; FWGS's [FreeVGUI](https://github.com/FWGS/freevgui) (the engine tree's
  `3rdparty/freevgui`, BSD) linked whole into the client in place of Valve's x86 `vgui.so` (the engine finds
  `InitVGUISupportAPI` there; `internal_vgui_support 1` in `gameinfo.txt`); the Pinedra runtime's SDL2; and the
  client stub of `CBaseMonster::MonsterInitDead(bool)`, which the SDK's commit 33c56c3 (2026-12-18) left with the old
  signature (no client built at that commit without it).
- `gameinfo.txt`: the game for FWGS (`gamedll_linux "dlls/gunman.so"`, the engine adds `_armv7hf`); Rewolf's
  `liblist.gam` stays as it was.

## On the SS1

`deploy_ss1.sh` (PC, Git Bash) copies `data/rewolf` without the Windows-only videos and launcher to
`games/dnk/Xash3D/rewolf` (where the hybrid Xash3D set keeps its games), then runs `install_on_ss1.sh` there: the
libraries and `gameinfo.txt` into the data folder (and `gameinfo.txt` into `Xash3D_PND/data/rewolf`), the script
`Xash3D_PND/sets/rewolf.sh` (`run.sh rewolf`), the menu entry `_Other/Gunman Chronicles (Pinedra).mgl` on the
collection's 125 MHz core copy, its `cores.d` line and Half-Life's pad map. `deploy_ss1.sh --libs-only` skips the data.

The CD music plays from `media/*.mp3` through `media/cdaudio.txt`, which FWGS reads as the Windows Xash3D 0.99 does.

`userconfig.cfg` (the engine runs it at every start after `config.cfg`; `autoexec.cfg` runs before `config.cfg`, which
undid its lines): the pad's L1 and left trigger on `+custom` (Gunman's "Customize weapon": Half-Life's layout gives
them `+attack2`, which Gunman's weapons do not use), `fps_max 60`, `sleeptime 10`.

`gc_test.sh TAG "SHOT TIMES" [engine arguments]` (on the SS1, with `ss1_busy.sh` beside it or in `/tmp`): one run
through the menu entry, screenshots, the runtime's frame statistics (`PND_STATS=60`), the engine's log and where the
libraries were loaded (`maps.txt`, for a crash's frames). It goes back to the menu only from its own entry.

**Rebuilt by itself:** the scheduled task "Gunman SDK Auto Build" (`auto_build_sdk.ps1`, daily 9:30 AM or when the PC
wakes after it) rebuilds the libraries when the SDK's branch has a new commit (`SDK_BUILT.txt` holds the one built),
commits them, pushes when `main` is not behind, and installs them when the SS1 is free and at the menu. Log:
`%LOCALAPPDATA%\GunmanSdkBuild\build.log`; a build whose patches no longer fit leaves `FAILED-<commit>.txt` there.

**Reproducible builds** (2026-12-21): `build_gamelibs.sh` builds from scratch every time (`GUNMAN_INCREMENTAL=1`
keeps the build folder for quick tries, never for a build that is committed or installed). Two builds from scratch
give identical libraries (client `ab415ae9`, game library `6184ce70` at SDK d0b7fcc4d, the ones the auto build
installed that morning; a clean build of SDK 68430b3 gives the cover-limit library `6e9d7877` byte for byte). The
libraries hold no paths, dates or times; the build ID is a hash of the contents; `-ffile-prefix-map` keeps source
paths out should a `__FILE__` ever appear (no change to the bytes). The cause of the two different clients
(`38109c73` installed on 2026-12-19, `7dd628c9` from scratch, same source): incremental builds. rsync puts the
SDK's files back with their old times, so an object compiled from a patched file outlives the patch; the
2026-12-19 client differed in two instructions of `CHud::VidInit`, `if (ScreenWidth > 640)` instead of the
source's `>= 640` (the 320 HUD sprite set at 640x480 instead of the 640 one), a hud.cpp that no commit has.

**Reported upstream** (2026-12-19): hammermaps/halflife-updated-gunman issues #1 (the stale crosshair), #2 (the client
stub of 33c56c3), #3 (the flashlight HUD at index -1).

## State (2026-12-18, the SS1)

Runs: the main menu (Gunman's own title picture and menu), the opening ride `city1a` -> `city1b` -> `city1a` ->
`city2a` (level changes with saved levels), `west1` with the HUD (health, armour) and the gauss pistol's
customization panel.

Fixed on the way (all in `patch_arm.py`):

- the server stopped at "Error initializing server": the SDK loads `filesystem_stdio.so` from the working directory
  only; it now also loads it by name;
- SIGBUS (an unaligned float load) when a saved level was restored: `CRestore::ReadField` reads the packed save data
  through `memcpy` now.

### Frame times (`PND_STATS=60`, one line a second; 640x480, CPU at 1000 MHz, the 125 MHz core)

| Run | Frame (median) | GPU (the core) | CPU per frame | CPU per second |
|---|---|---|---|---|
| main menu | 10.07 ms | | | |
| `city1a` ride | 11.39 ms | 6.8 ms | 11 ms | |
| `west1`, as built (`fps_max 100`, ~95 fps) | 10.56 ms | 6.32 ms | 17.68 ms | ~1,670 ms |
| `west1`, `fps_max 60` | 16.67 ms | 6.21 ms | 22.75 ms | ~1,365 ms |

The GPU is far from the limit (6.2 ms of 16.7): the CPU is the cost. At ~95 fps the game kept both ARM cores busy (the
SS1's ssh sessions and screenshots crawled while it ran); with `fps_max 60` it shows every frame the screen shows and
uses less CPU. In FWGS a single-player game ignores `fps_max` while `gl_vsync` is on (Pinedra's swap does not wait).

| `west1`, `fps_max 60`, `sleeptime 10` | 17.31 ms | 6.31 ms | 18.51 ms | ~1,063 ms |
| `west1`, `fps_max 60`, `sleeptime 5` | 17.25 ms (p90 17.70) | 6.30 ms | 18.65 ms | ~1,067 ms |

With naps (`sleeptime` 5 or 10) the CPU falls by a third, but the engine's wait ends ~0.6 ms late, so frames come
every 17.3 ms (58 fps) at `fps_max 60`; `userconfig.cfg` therefore asks for 62 (16.1 ms) to land on 16.7.

### Widescreen (2026-12-19)

The launcher's Resolution row for the entry (pinedra/settings/gunman_chronicles.cfg, `res=`) sets the size; its 16:9
choices are 640x360, 960x540 and 1280x720. Measured in `west1` at **960x540**: 16.16 ms a frame (60 fps), the GPU
9.76 ms of it (6.3 ms at 640x480), ~1,370 ms CPU a second; the picture is wider (more to the sides, not stretched),
the HUD in place. 1280x720 has 1.8 times the pixels (~17 ms GPU by the same rate: over a 60 Hz frame); not run. The
default stays 640x480 (a 15 kHz CRT shows it whole): 960x540 is the choice for an HDMI screen.

### Every map once (2026-12-19, `gc_maps.sh`)

The five demo levels (demo6, demo6a, demo7, MAYAN0A, MAYAN0B) and the 24 multiplayer maps (the retail frontier,
highnoon, meltdown, rusted, takeoff and the 19 of the map pack, as a two-player game): all 29 load, run and draw
(HUD included), no crash. MAYAN0B asked for `ambience/mechagun2.wav`, which no release has: `install_on_ss1.sh` puts
Gunman's `mechagun1.wav` in its place.

### Profile (2026-12-19, `PND_PROF` + `profsym.py`, rust4a, God mode, the last 60 s)

16.15 ms a frame (p90 16.19: a steady 60), the GPU 6.0 ms. The game's thread: 31 s of CPU time in 60 s, of which
the system-call entry (the waits between frames, `sleeptime`) 17 %, the engine's server side (`SV_Physics` 4 %,
entity packing and visibility ~4 %), the GL renderer (`ref_gl` + `libGL` ~12 %), SDL 15 % (spread thin: the sound's
mixing and conversion), and **Gunman's own game code 2.7 %**: the reconstruction costs little. Pinedra's GL driver
thread: 8 s of CPU a minute. Not yet measured: a fight with monsters on screen (the player stood at the start; none
came into view): it needs the pad scripted into the level.

### Memory management during play, and the real hitches (2026-12-20)

Asked: does the engine's "garbage collection" cost time while a level is played? Xash3D has no collector; its
counterparts are the zone allocator (`Mem_Alloc`/`Mem_Free` over `malloc`), texture uploads and frees, the sound and
model caches. Measured in `rust6a` (God mode, rustbits and beaks fighting each other: the busiest start found by
counting monsters near each map's start) and `rebar0a`, at 640x480 on the SS1:

- **Allocations**: an `LD_PRELOAD` counter of `malloc`/`calloc`/`realloc`/`free` by caller (test tool, not in the
  repo): during play the whole process makes about **1 `malloc` + 1 `free` per frame** (a `dlsym`'s buffer) and
  **0.4 zone allocations per frame**; the game libraries next to none. In the profile (`PND_PROF`) libc's allocator
  is under 0.1 % of the game thread. Nothing to gain there.
- **Textures**: the runtime's count stays the same the whole level (`PND_STATS`: 1036 textures in rust6a, 1241 in
  rust4a): no uploads, frees or purges while playing. No periodic cache purge either (`Mem_EmptyPool`, `S_FreeSounds`,
  `GL_DeleteTexture` 0.0 %).
- **The hitches are the monsters' cover search.** A stall catcher (frames over 45 ms; the drawing thread's state
  and stack read while it overran) found 9-19 stalls of **70-190 ms** in the first ~25 s of rust6a, each one
  `CBaseMonster::FindCover` -> `MoveToLocation` -> `BuildRoute` -> `FTriangulate` -> `CheckLocalMove` -> `WALK_MOVE`
  (the engine's `SV_MoveStep`, `SV_CheckBottom`, `SV_PointContents`, hull traces). With `developer 2` the SDK's own
  messages show why: a rustbit, fighting a beak, searched for cover 32 times in 22 s and never found any, trying
  12-16 nodes every time (`[cover3] ... keine Deckung (nodes=90 inRange=34 losBlocked=16 pathOk=16)`), ~150 ms
  each. Seconds with such a search average 18-22 ms a frame instead of 16.1. Valve's SDK does the same; on the
  Cortex-A9 it is a visible hitch. None once the rustbits stop searching (after ~30 s).
- **Tried, not kept**: remembering a failed search (its end state put back while monster, threat and distances
  stayed within 16/32 units, for 2 s). 8 of 22 searches were answered from it, but the beaks fly, so most searches
  still ran, and two runs (with and without) differed more by chance (9 against 12 stalls; the AI's timing varies
  from run to run) than by the change. Not committed.
- **Done (Jess chose it): the cover search spread over the monster's thinks** (`patch_arm.py`, the last block). A
  search started by a task tries at most **2** candidate nodes per think (`PND_COVER_CAP`; `GUNMAN_COVERCAP=N` sets
  it, 0 = no limit); the task stays running and the next think goes on with the next node, in the order an
  uninterrupted search takes (the graph's `m_iLastCoverSearch` is kept and put back), without trying lateral cover
  again. The search starts over when the monster moved 16 units, the threat 64, the distances or the task changed,
  or a second passed. Cover among the first nodes: found at once, as before; other callers of `FindCover` search
  whole. The monster stands (its half-built route cleared) during the 0.1-0.8 s the search takes.
  Measured in rust6a (stall catcher at 30 ms, seconds 9-100; `GUNMAN_COVERSTATS=1` times each call):

  | rust6a | longest call | stalls over 30 ms (over 45) | stall time | longest stall | frame, s 3-42 (mean / worst s) |
  |---|---|---|---|---|---|
  | no limit | 162 ms | 23 (16) | 2293 ms | 191 ms | 17.11 / 21.88 ms |
  | 3 nodes a think | 31 ms | 38 (4) | 1461 ms | 61 ms | 16.82 / 20.98 ms |
  | **2 nodes a think** | 25 ms | 25 (1) | 895 ms | 53 ms | 16.80 / 21.04 ms |

  In one run with the limit switched on and off every 4 s of game time (`GUNMAN_COVERCAP_AB=4`): calls without it
  up to 154-160 ms, with it (3 nodes) at most 29 ms. The searches' CPU in all is no higher (about 1.5 s against
  2.3 s in the first 30 s), and cover is found as often (once a run: rust6a has little cover from a flying beak).
  The remaining 30-40 ms frames come from a 20-25 ms part of a search on top of a frame's own work. Played with the
  limit: rust6a 3 min (`developer 2`), rebar2a and west2: no crash. The installed library (md5 6e9d7877), once
  more in rust6a: calls at most 22 ms, no stall over 43 ms in the fight (seconds 9-60).
- **The 60-75 ms frames every ~2.3 s (seen once, from 87 s on): not a game cost to fix.** Tracked down with a
  timing log of every route the game plans (`GUNMAN_ROUTELOG=MS`, a test build) and five more 200 s runs of rust6a:
  the 2.3 s rhythm is one rustbit on its `RustbitHunt` schedule whose `TASK_GET_PATH_TO_ENEMY` fails (direct
  route, then `BuildNearestRoute`) and is tried again after the fail schedule's wait, for minutes. That task costs
  **2.5-4 ms a think** (once 18 ms), and in play (seconds 9-190 of all five runs) it never made a frame over
  52 ms. The 60-80 ms frames came only in a run's last seconds, when the test's own screenshot tool (Python
  starting on the SS1) and then the core switch back to the menu load the ARM on top of it; w2/rebar2a runs show
  the same end-of-run stall with no route work at all. Tried anyway: the nearest-node route built at the next think
  when the direct one fails (`GUNMAN_PATHSPLIT`, with an in-run on/off switch): the task's thinks stayed at
  2.4-3.9 ms with or without it, the stalls the same (20 / 17 over 30 ms, longest 45 / 52 ms in the split-on /
  split-off runs, within the first 40 s when the cover searches run). No gain, so not committed or installed; the cover-limit
  library stays. Patches kept outside the repo for reference.

### Speed on the heavy maps (2026-12-22)

**Survey** (shipped settings: 640x480, `fps_max 62`, `sleeptime 5`, God mode, no input, seconds 8-68 of a 75 s
run; the driver's per-frame log `PND_FRAMELOG`; "game" = the process's CPU less the driver thread's):

| Map | fps | median / p90 / p99 ms | frames > 20 ms | CPU a frame: process / driver thread | GPU (core) |
|---|---|---|---|---|---|
| west2 | 61.9 | 16.17 / 17.58 / 19.34 | 15 | 10.3 / 1.4 | 4.8 |
| west6a | 61.9 | 16.19 / 18.25 / 19.99 | 36 | 20.2 / 4.8 | 5.6 |
| west3b | 61.9 | 16.15 / 17.58 / 19.09 | 9 | 9.8 / 1.4 | 4.9 |
| **city3a** | **44.4** | **22.42 / 24.29 / 27.58** | 2606 (all) | 42.5 / 17.5 | 12.5 |
| city3b | 61.9 | 16.07 / 17.88 / 19.48 | 16 | 15.9 / 3.3 | 9.7 |
| mayan1 | 61.9 | 16.18 / 18.06 / 19.38 | 15 | 23.6 / 6.2 | 7.1 |
| mayan6 (water) | 61.9 | 16.23 / 18.02 / 19.39 | 8 | 14.9 / 2.7 | 5.1 |
| **rust1** | **57.3** | **17.55 / 20.39 / 22.91** | 474 | 31.2 / 11.7 | 11.9 |
| rust6a | 60.2 | 16.20 / 18.70 / 38.00 | 185 (85 > 33 ms) | 25.7 / 7.4 | 10.5 |
| rust2a | 61.9 | 16.16 / 17.92 / 19.48 | 15 | 22.0 / 5.6 | 6.9 |
| REBAR2B | 61.9 | 16.17 / 18.24 / 20.16 | 46 | 13.1 / 1.7 | 4.5 |
| REBAR3B (water) | 61.9 | 16.16 / 17.76 / 19.42 | 11 | 12.0 / 2.0 | 5.2 |
| end1 | 61.9 | 16.24 / 18.38 / 20.42 | 61 | 25.5 / 7.7 | 9.9 |

Two maps miss the frame: city3a (a long hall seen through a doorway, six spinning fans) and rust1 (many monsters);
rust6a holds 60 but has its AI hitches (see above). The GPU is never the limit (at most 12.5 ms).

**Where the time goes.** Both ARM cores are full on city3a and rust1 (`/proc` per thread, rust1: the game's thread
94 % of CPU0, the driver thread 79 %, SDL's audio 15 %, the hybrid library's bridge thread 7 %, 0 % idle). The game's
thread is the limit; its profile is flat (`PND_PROF`, rust1): studio models about 17 % (`R_StudioDrawPoints` 8.6,
`R_StudioSetColorArray` 4.0, `R_StudioLighting` 3.0), dynamic lights 8 % (`R_MarkLights` 5.3, `R_BuildLightMap`
2.7), the world 5-6 %, the server's physics and player moves 6-8 % (city3a: `SV_PushRotate` 6.3 % for its six fans),
the GL calls themselves 9-12 % (`glVertex3fv`, `glTexCoord2f`, `glBegin`: ref_gl draws each world polygon on its own).
The driver thread's time went mostly to those small draws (`fast_begin`, the vertex calls replayed one by one).
Note: `PND_PROF` (and perf's `cpu-clock`) count less CPU for the game's thread than `/proc` does (35 s of 50 against
47 s); the split inside a thread is still right, the totals are `/proc`'s.

**Changed** (both switchable, both measured with an in-run A/B on the SS1, both installed):

1. **The world's polygons in batches** (`games/HalfLife/pinedra/patch_perf.py`, the Half-Life build's `libref_gl.so`,
   so Half-Life, Opposing Force and Blue Shift get it too): the plain polygons of a texture chain, of a brush entity
   and of a lightmap chain go into one indexed `GL_TRIANGLES` draw per texture (each corner once), with exactly the
   triangles the driver makes of a `GL_POLYGON`, in the same order. `PND_WORLD_BATCH=0` draws as before,
   `PND_WORLD_BATCH_AB=S` switches it every S seconds. Driver thread a frame: city3a 18.5 -> 12.5 ms, rust1 11.9 ->
   9.2, rust6a 6.9 -> 4.7, west6a 4.9 -> 3.7. Screenshots with and without: no still pixel differs (city3a; only the
   animated HUD pulse and a moving object differ, as between two shots of the same run).
2. **The bridge's thread on CPU1** (`shared/Hybrid_MiSTer/hps/mister_pinedra.c`, `libmh_pnd.so`): the hybrid
   library's bridge thread (wakes every millisecond) started before `MH_Open()` gave the game's thread CPU0 to itself,
   kept both CPUs and woke on CPU0, the game's, whenever CPU1 was busy. `MISTER_HYBRID_PND_BRIDGE_CPU=any` leaves it
   on both, `MISTER_HYBRID_PND_BRIDGE_AB=S` switches. Afterwards the game's thread has CPU0 alone (97.6 % user +
   2.5 % system in rust1). Alone it helps rust1 (17.65 -> 17.10 ms median) but costs city3a (CPU1 then overloaded by
   the driver thread: 22.6 -> 25.0 ms); with the batching (which frees CPU1) city3a gains 22.5 -> 20.8 ms. The two go
   together.

**Both together** (in-run A/B, both switched every 2 s, seconds 8-68):

| Map | median ms off -> on | frames > 20 ms | process CPU a frame |
|---|---|---|---|
| city3a | 22.47 -> 20.82 (44.5 -> 48 fps) | 1233 -> 946 | 42.7 -> 37.0 |
| rust1 | 17.53 -> 17.05 | 234 -> 185 | 31.2 -> 29.2 |
| rust6a | 16.11 -> 16.15 (p99 39.2 -> 36.5) | 89 -> 57 | 25.5 -> 23.8 |
| end1 | 16.20 -> 16.17 | 34 -> 3 | 25.6 -> 22.6 |
| west6a | 16.20 -> 16.15 | 13 -> 8 | 20.1 -> 19.0 |
| mayan1 | 16.13 -> 16.17 | 4 -> 18 (noise level) | 23.5 -> 19.6 |

Left as it is: the studio models, the dynamic lights and the server's physics are each a few percent of the game's
thread; city3a would need 20 % less of it for 60 fps. Ideas not done: `SV_PushRotate` tests every entity of the map
for each spinning fan each frame (an area query would cut it, but changes the order pushed entities are found in);
`R_MarkLights` walks the bmodels for every light. Test tools: `pinedra/agent_gunman.json` (the play test's profile);
the scripts of the runs are kept outside the repo.

**Installed and played** (2026-12-22): city3a 44.4 -> 47.6 fps (median 22.42 -> 20.98 ms), rust1 57.3 -> 59.4 fps
(frames over 20 ms 474 -> 242), against the morning's survey. Play test (`tools/pad_tests/game_agent.py`, rust6a
without God mode, 150 s, the monsters fought; three runs on the new build, one on the libraries before): two of the
new build's runs played through (15 targets, 80 fire presses, 52 rumbles, 11 HUD hits in one), as did the run on the
old libraries; **one run crashed** after 56 s (signal 11 inside `gunman_armv7hf.so`, called from the server's frame;
the game library is unchanged, no renderer code on the stack; its frames could not be named, the load address was not
recorded). Not seen again in two more runs; open, to watch for (the SDK is "Alpha 2").

**The rust6a crash, found and fixed** (2026-12-22, Jess): five more play-test runs with the game library's load
address recorded: 2 of 5 crashed, at the same place each time. Resolved with the unstripped library:
`CGraph::FindShortestPath` (a load from the compressed route table, `m_pRouteInfo` + a garbage offset) <-
`CBaseMonster::FGetNodeRoute` <- `BuildRoute` <- `FindCoverSearch` <- `FindCover` <- `StartTask` <- `CBeak::RunAI`:
a beak's cover search. With our cover-search limit switched off (`GUNMAN_COVERCAP=0`) 0 of 5 runs crashed: the
limit's searches over several thinks made the bad lookup likelier, but the fault is the SDK's node graph code.
Route guards with a log (see `patch_arm.py`) then showed it: 5 runs, no crash, the guard hit in 3, every time
`node 173 ... of 90 nodes`: `FindNearestNode` answered a node number past the end of rust6a's 90-node graph, and
`FindCover`'s route test walked the route table from it. Fixed in `patch_arm.py`: `FindNearestNode` never answers a
node outside the graph (its candidate check and its cache), and the route walk is bounds-checked (start and
destination node, the route offset, the table's end; the SDK checked the start with `> m_cNodes`, one too far, and
the destination not at all). Valid data takes the same path as before. Installed game library 4af22710 (6184ce70
kept as `gunman_armv7hf.so.b1223`): 5 runs, no crash. In all: 3 crashes in 8 runs before, 0 in 10 with the guards.

**city3a, cheaper physics and light marking** (2026-12-22, in-run A/B, both switched every 2 s, seconds 8-68):

- The pushers' skip test first (`SV_PushMove` / `SV_PushRotate`: the hybrid build's `SV_PushMissesEntity`, a pure
  test of an entity's box, flags and ground entity, moved before the validity and movetype tests, the box compared
  first, so a skipped entity touches less memory; exact by construction): city3a median 19.57 / 19.45 ms on against
  19.44 / 19.39 off in two runs. **No gain, not kept.** (An area query over the fans' boxes would skip more, but
  non-solid entities are not in the area tree, so it would change which entities a fan pushes.)
- **Dynamic lights marked in the visible set only** (`games/HalfLife/pinedra/patch_perf.py`, `libref_gl.so`): the
  marks are read only while drawing a surface, and a world surface is drawn only from a node of the frame's visible
  set, so the light push now comes after `R_MarkLeaves` and stops at world nodes outside it (brush entities as before):
  every drawn surface gets the same marks. `PND_DLIGHT_PVS=0` as before, `PND_DLIGHT_PVS_AB=S` switches. rust1, two
  runs: median 16.42 / 16.26 on against 16.45 / 16.43 off, frames over 20 ms 68 / 63 against 79 / 81, the game's
  thread 18.88 against 18.99 ms a frame. city3a: no change (no dynamic lights there; `R_MarkLights` under 0.5 % of its
  thread). Small, but the same in both runs: kept, installed (libref_gl 5a2acdaa, 53bacb26 kept as
  `libref_gl.so.b1223`).
- city3a stays at about 49-51 fps: its game thread is flat (studio models 8 %, lightmap blending 5 %, world batching
  4 %, the fans 4 %, player moves 4 %); 60 fps would need about a fifth of it gone.

**city3a, studio models and lightmap blending** (2026-12-23, in-run A/B, switched every 2 s):

- **Studio light colors once per normal** (`patch_perf.py`, `libref_gl.so`): `R_StudioSetColorArray` ran for every
  strip vertex and, on a model with no local light, only scaled its normal's light value to bytes; those bytes are
  now made once per normal with the same expression (and the alpha byte once per blend value). `PND_STUDIO_FAST=0` as
  before, `_AB=S` switches, `=check` computes both and counts differences: 17.8 million vertex colors checked in
  city3a, 0 different (the same bytes, so the same picture). city3a, two runs: median 20.04 / 19.79 ms on against
  20.14 / 19.93 off, the game's thread 22.74 / 22.58 against 23.20 / 22.72 ms a frame. rust1 (its models have local
  lights, the old path): no change. Small, the same in both runs: kept.
- **Lightmap blending**: 60 % of `R_BlendLightmaps` (4.8 % of city3a's game thread) is the batch's copy of each
  polygon's corners, and the driver copies them again when the draw is recorded (`record_draw` takes the arrays'
  span between the lowest and the highest index). An index-only batch into one array of the whole map would make the
  driver copy far more (the span of the map, not of the draw); keeping last frame's batches pays only while the view
  stands still (the order of a chain changes as the player moves). No exact cheaper way found; not changed.
- Line profile of the rest (`hotlines.py`, the samples of one function by source line): `R_StudioDrawPoints`' time
  is the bones' vertex transform (`Matrix3x4_VectorTransform`, about a fifth) and the strip loop; a NEON version
  would differ from the scalar one only for denormal numbers, but would need a check mode of its own for an exact
  picture; not done (about 0.2 ms at best).

### Suggested improvements, by what the measurements show

1. **Frame pacing on the screen's refresh** (done in `userconfig.cfg`: `fps_max 62`, `sleeptime 5`): a third less
   CPU, which is also what keeps the SS1 responsive and cooler. Better still would be a swap that waits for the
   core's frame (`gl_vsync` 1 with a real wait in Pinedra's swap): FWGS then needs no `fps_max` at all.
2. **The CPU side, not the GPU** (6.2 ms of 16.7 used): profile the game thread with `PND_PROF` and
   `profsym.py` (as for Turok and Ion Fury) on a busy fight in `west1` or a `rust` map: the SDK's monster AI and
   its HUD drawing through FreeVGUI are the likely costs. Half-Life's own client spends little there.
3. **The CPU at 1000 MHz** (`PND_CPU_MHZ`, the run script's default) leaves headroom; nothing to raise.
4. **640x480** costs the GPU little: a wider picture (the launcher's resolution, e.g. 854x480 for 16:9 on an HDMI
   screen, as the Windows Xash3D 0.99 build offers) should fit in the same 16.7 ms; to measure.

### Not done yet / open

- Rumble, L4/R4 quick save and load, the OSD cheats (Give all = Gunman's arsenal through `impulse 101`) and R3: the
  engine's, as in Half-Life; not yet seen in Gunman.
- **Sounds the opening maps ask for that no release has** (under `ambience/`; checked: the CD install, the Steam
  version and its `pak0.pak`, the Gunman-To-Steam patch, github.com/sourcesounds/hl1, hl1sfx.com, a Half-Life ambience
  pack): `install_on_ss1.sh` copies stand-ins from the card's own game data, only where a file is missing
  (2026-12-19). `training_wind_stops` is Gunman's own, kept in `sound/range/`. Stand-ins: `tr1` (the ride's loop)
  Half-Life's `plats/ttrain3`, `trainride_rotates_loop` (loop) `plats/ttrain1`, `trainride_ambient2`
  `plats/ttrain_start1`, the passing ships `tr5` Gunman's `ambience/alienflyby1`, `tr6` `ambience/copterfly1`,
  `train_driveby` `ambience/jetflyby1`. A looping sound needs a source with a loop point, a triggered one-shot one
  without. Seen: the whole opening ride (city1a, city1b, city2a) with no missing sound.
- The menu's mouse pointer and window buttons: gone (2026-12-19). The buttons are left out of the Pinedra menu; the
  pointer was the MiSTer engine's own arrow (`cl_view.c`, `V_MiSTerCursor`) drawn where the mouse is, at 0,0 with
  none: now drawn once the mouse has moved (`games/HalfLife/pinedra/patch_pinedra.py`; Half-Life's menu too).
- The SDK is "Alpha 2": some monsters and entities do not behave as in the retail game yet.
- **The black box in the middle of the screen** (the gauss pistol's PULSE / CHARGE / RAPID strip, whole and opaque):
  it was the **crosshair**. A weapon with an empty sprite list (`weapon_aicore.txt`) left `LoadWeaponSprites` before
  its crosshair handles were set; the engine drew the stale handle as the crosshair. Found by elimination on the
  SS1 (`r_drawviewmodel 0`, `hud_draw 0` kept it; `crosshair 0` removed it; `patch_sprdbg.py` showed no client HUD
  draw of it). Fixed in `patch_arm.py` (the crosshairs cleared first); the flashlight HUD, which read its sprite
  arrays at -1 every frame, is switched off without its sprites. Confirmed on the SS1 (2026-12-18, 23:55: west1 with
  `crosshair 1` and `hud_draw 1`: no box, the HUD as before).
- **The metal frame behind health and armour** (Rewolf's VGUI image `gfx/vgui/640_metalhud*.tga`) never showed
  through FreeVGUI. `build-tools/make_metalhud_spr.py` makes the sprites the SDK's fallback asks for
  (`sprites/metalhud.spr`, `metalhud_small.spr`, from your TGAs, in the data folder; `deploy_ss1.sh` copies them),
  and the client always draws that fallback. The windows are see-through in the TGAs (like the area around the
  casing); their solid black backing (`metalhud_back.spr`, `metalhud_small_back.spr`, from the same script) is drawn
  before the numbers and the pulse graph, the casing after. Seen on the SS1 2026-12-19.
- **The HUD at 640x480 as the original's** (2026-12-22, Jess): the retail game at 640x480 (old-games.com shots 1 and
  7-10, the manual) shows the **small casing**, the number panel alone (`640_metalhud_small.tga`, about 75 px wide),
  with "100" inside its windows; from 641 wide on it shows the large one (800x600, 1024x768: old-games.com 2-6,
  11-16). (The gameswelt press shots with a 135-140 px full casing are 1024x768 shots scaled down to 640x480: 222 px
  x 640/1024.) So `bLargeHud = ScreenWidth >= 641` again, as the SDK has it (the 2026-12-19 change to 640 taken
  back). The small casing's digits were the bug of 2026-12-19: the SDK drew three 19 px cells from x 35, the third
  digit under the pipe. Now as the originals: "100" with the `number_10` sprite, 0-99 right aligned, at x 74 (the
  originals' glyphs x 34-73; ours 34-72), health at the top (y ScreenHeight-99), armour below (ScreenHeight-64, 0-99
  at the same height as "100", as the originals' "80"); no armour bar in the small casing (the originals have
  none). Measured: health "100" glyphs x 34-72, y -94..-73 (originals 34/35-73, -96..-73); armour "100" 34-72,
  -60..-38 (originals 35-73, -60..-37). The large casing (960x540 and up) drew health 0-99 from x 164, the last digit
  under the casing (health 7 did not show at 960x540): right aligned at the window's edge now, as the originals show
  every value. The hud.txt set (the 320 one at 640 wide, `ScreenWidth > 640` in `hud.cpp` and `ammo.cpp`) was
  already right: the gauss pistol's mode strip measured the same before and after (137 x 141 px, the 320 set's 32 px
  label cells; 960x540: 225 px, the wide offsets). Client md5 757e086b (the one before kept on the card as
  `client_armv7hf.so.b1222`).
- **The armour digits glowing green with a dim green shadow** (2026-12-22, Jess): the SDK drew them in its faded
  green (0,255,0 at `MIN_ALPHA`, bright only for a moment after a change). Now a steady bright green, no fade,
  (100, 240, 76): the originals' digits measure about 88-118, 238, 72-80 (old-games.com 7 and 10); on the SS1 the
  digits' core reads 110, 249, 84. Under them a dim green copy (28, 100, 22) 1 px right and 1 px down: the
  originals' glow reaches further to the right of and below the strokes; it shows as a 1 px dim fringe on those sides.
  Both casings (640x480 and 960x540); the health number is as before. `patch_arm.py`, the armour block's last
  lines (`ARMOR_MAIN`, `ARMOR_SHADOW`, `ARMOR_SHADOW_PX`). Client md5 86860035 (757e086b kept on the card as
  `client_armv7hf.so.b1222b`).
- **The main menu**: `gameinfo.txt` has `gamemode "singleplayer_only"` (FWGS reads `gamemode` there, `type` only in
  `liblist.gam`), and the menu library of the Half-Life build (`games/HalfLife/pinedra/patch_pinedra.py`) leaves
  Multiplayer, Custom game and Previews out for a single-player-only game: New game, Configuration, Load game,
  Quit. Seen on the SS1 2026-12-19.
- Controls run (2026-12-18, virtual 8BitDo): L4, L1 and R4 arrived (`pad.txt`), the panel reacted to L1 / R4;
  quick save's "Saving" line and the Give all pulse are still to be read from the log; `fps_max 62` + `sleeptime 5`:
  17.04 ms median (p90 25.4), ~1,018 ms CPU a second.
- The SDK's developer cvar `gm_info` (a debug line every second) is registered on the first HUD frame with "1",
  after `userconfig.cfg` ran: its default is "0" in `patch_arm.py` now.
- Rumble is still unseen: in the scripted runs the player keeps the AI core (d-pad right and R1 did not switch to
  the weapons Give all added), and the AI core fires no events. Weapon switching on the pad: to check by hand.
- **The weapon-select list never showed** (2026-12-23, traced: the pad's button -> Xash3D's binding -> the client's
  command -> the HUD). The bindings are right (`bindlist`: d-pad right `invnext`, left `invprev`, L1 and the left
  trigger `+custom`, R1 `+attack`), the virtual pad's presses arrive (they changed the weapon), and `invnext` opens a
  choice (the SDK's `gm_info 1` log: `[list] sel=weapon_shotgun slot=2`). But `CHudAmmo::Draw` returned before
  `DrawWList` whenever a choice was open: that early return, meant for the customize menu (bucket 9), took every
  weapon choice too, so the list was never drawn, on any pad. With `hud_autoswitch 1` (the SDK's default, from the
  retail client) the weapon changed at once anyway, which hid it. Fixed in `patch_arm.py` (only a bucket-9 choice
  returns early); seen on the SS1: the glowing list at the top right after d-pad right. Client a19e4ca6.
  The pistol's modes: the customize choice opens and selects `cust_1GaussPistolFireType` (`cmd=cust_11`, the SDK's
  `gm_test_custom 1` log); the earlier scripted runs held the AI core, or `hud_autoswitch` had switched away from the
  pistol. A real pad takes the same path as the virtual one (an evdev pad through SDL's game controller to the
  engine's bindings). The SDK's debug cvars (`gm_info`, `gm_test_custom`) exist only once the HUD is up: on the
  command line put them after the map (`+map x +wait 240 +gm_info 1`). `gm_test_custom 1` is an automatic test: it
  opens the customize menu by itself every 138 frames.

---

This build was developed with the assistance of AI.
