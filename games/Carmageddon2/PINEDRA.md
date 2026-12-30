# Carmageddon II: Carpocalypse Now on the Pinedra GPU core

Status (2026-12-29 evening, WindyCityJess): **it runs on the SS1.** Menus, a race with traffic, pedestrians and car
damage, the pad, the pause menu, the sound device and a clean exit were seen there; a race draws 40 to 50 pictures
a second (60 in light scenes, 20 to 25 in the widest views), the menus 47.6. The left stick steers by how far it
is pushed. Not yet played by hand. "On the SS1" below has what was found, fixed and measured, and what to do next. "The Pinedra build" describes the code; the sections before it are the research
that led here, as written before the build existed.

## On the SS1 (2026-12-29)

Installed as `games/dnk/Carmageddon2` (`DATA/`, `MUSIC/`, `pinedra/Carmageddon2`, `pinedra/run.sh` =
`build-tools/pinedra_run.sh`, `pinedra/env.sh` for test switches), started from `_Other/Carmageddon II (Pinedra).mgl`
on the collection's core copy, through a line in `pinedra/cores.d/convention_test.txt` (not yet in the collection's
own list). Program a2a97a3e that evening, 7dd61c49 since "Later the same evening" below.

Permanent entry since 2026-12-30 (`build-tools/install_on_ss1.sh`, files only, not yet played by hand):
`_Pinedra Collection/_Boomer Shooter Collection/Carmageddon II (Pinedra).mgl`, its line in
`pinedra/cores.d/boomer_shooter_collection.txt`, the launcher's picture `cores.d/pictures/carmageddon_ii.png` (a race
on the SS1) and the 8BitDo pad map; the trial entry in `_Other` and its `convention_test.txt` line are gone.

### What it took

| Found on the SS1 | Fix |
|---|---|
| The first race died while loading: `signal 7 at pc 0xc0480` | The handler for the game's unaligned float loads looked at the pc. The MiSTer's kernel has already stepped past the VLDR when it sends SIGBUS (user-mode qemu has not): the handler tries the pc and the instruction before it (`mister_main.c`) |
| A race died after a few seconds in `MakeEmBleed` (`pedestrn.c`), twice, with a wild and a null pointer | `-fsigned-char` for the ARM builds (the game was written where `char` is signed) and a check for a bone without a collision record |
| At `nice -20` on both cores the MiSTer had no idle time, its main program at 40 %, logins timed out; an interrupted test then needed a power cycle | `pinedra_run.sh` starts it at normal priority, without `taskset` |
| The pad's A confirmed the skill dialog back to the race list, never into a race (the keyboard's Return and the pad's Start did) | The menus go by the core's own buttons, as the race does: A takes, B goes back, Start takes too (`mister_input.c`; `C2_MISTER_MENUBUTTONS=1` for the library's Menu OK / Back besides). Why the library's Menu OK did that is not found |

Seen after that, with a scripted pad (`qol_test/vpad.py`): A, A from the race list into a race; Start opens the
race's menu; the game leaves with "asked to quit" and writes `OPTIONS.TXT` when the core is changed (status 75,
which the daemon notes as its core going away). Zero unaligned float accesses a frame in a race, 1 to 5 while loading.

### How it looks against the real game

Reference pictures: Steam's ten screenshots of the game (`store.steampowered.com/app/282030`) and StrategyWiki's
start screen and race (`CIICN_Screenshot_Start.jpg`, `CIICN_Screenshot_Race.jpg`).

- **The race** matches: the blue translucent panels at the top (checkpoint and lap, credits, the timer, wasted and
  kills), the speedometer top left, the damage diagram top right, the opponent bar at the bottom, the map bottom
  right, smoke, the town. At 640 x 480 where Steam's pictures are 1280 x 960.
- **The race list** has the right layout and the right teal background. Two things differ from StrategyWiki's
  picture of the original: the race names that are not selected are smeared where the original shows them crisp, and
  the car's picture is dim. Both are the same in upstream's own shader renderer on the PC (`mister-host`), so they
  come with Carpocalypse2, not with the fixed-function path or the Pinedra driver.

### Measured

The standing start of the first race and driving through the town (`C2_MISTER_STATS=1 C2_GL1_STATS=120
PND_STATS=60`, the processor at 1000 MHz):

| | |
|---|---|
| Race, pictures a second | 40 to 50 over 2-second intervals (38 lowest, 60 in light scenes); one run's mean 41.1, another's 49.0 |
| Race, a frame | 400 to 680 draws, 3,200 to 5,700 triangles (Carmageddon 1: about 100 draws, 760 triangles) |
| Race, time | 20 to 25 ms a frame; the game's thread is the limit (the driver's thread 7 to 14 ms, the GPU core 6 to 10 ms, no waiting for either) |
| Menus | 47.6 a second, 21 ms a frame. That is the game's own pace for its menus, not a limit of the machine: the PC build shows the same 47.6 (found later the same evening; first taken for the cost of rewriting the whole 640 x 480 2D layer every frame) |
| Machine | no idle time while it runs: the game's thread fills one core, the driver's thread and MiSTer's main program the other |

The sampling profiler on a race (30 s, both threads) is flat: `memcpy` 7.4 %, `memcmp` 2.6 %, the Pinedra driver's
draw recording and geometry about 20 % in pieces of 1 to 2.5 %, `GL1_RenderGroup` 2.2 %, `GLBackFlushOverlay` 2.1 %,
`MungePedestrians` 1.3 %, the kernel's thread switches about 5 %; the game's own code a third of all samples in a
long tail. No single function to fix.

### Streamlined

- **The same picture is not uploaded again.** A race sent two textures of 64 x 64 every frame, each with mipmaps
  made by the driver, because the game marks maps as updated whether they changed or not. A hash of the converted
  texels is kept with the texture: now 0.04 to 0.2 uploads a frame, 1.8 to 2 found the same and not sent
  (`C2_GL1_SAME=0` for the old way).
- **A map that keeps changing goes up without mipmaps** after its fourth upload (`C2_GL1_DYNMIP=1` with them); the log
  names such maps with the statistics on.
- Priority and the fault handler, above.

The frame rate did not move beyond what two runs differ by anyway (the traffic is not the same twice): this took
work out of every frame, it did not find the missing 10 ms.

### Later the same evening: what the recommendations came to

Program 7dd61c49 (installed). Five of the recommendations below were tried; this is what each came to.

| Tried | Result |
|---|---|
| **Fewer draws** (2): small opaque groups moved into eye space and drawn together by state (`batch_add` in `gl1rend.c`, `C2_GL1_BATCH=96`) | It does what it says: a third to two thirds fewer draws (600 to about 280; 1,517 to 518 in a wide view). **The frame takes as long.** Measured in one and the same race with the switch flipped every 120 frames (`C2_GL1_BATCH_AB=1`, the renderer's own "ms a frame" line): 17.5 to 18.1 ms one by one against 18.1 to 18.4 together at 2,000 triangles, 51.71 against 51.70 ms at 13,000. The draws are not the cost; the time follows the triangles (about 18 ms at 2,000, 22 at 4,000, 40 at 6,800, 50 at 13,000). Left in, **off as it comes** |
| **The 2D layer** (3) | Not at half size (the menus' art is 640 x 480). Instead a whole-screen picture, which the menus copy to the screen every frame, is drawn straight from where it is (`draw_whole_565`, `C2_GL1_DIRECT=0` for the old way): no copy into the overlay, no write-tracking faults, no reading for the key, no setting back. 8 bands read a frame before, 0 now. The menus still show 47.6 a second, because that is the game's pace |
| **Analog steering** (4) | In: the left stick steers through the game's own joystick path (`PDSetKeysFromJoystick` fills `gJoy_array`), by how far it is pushed, with the game's squared response; the d-pad still steers as keys; `C2_MISTER_ANALOG=0` for the stick as keys. Checked with a scripted stick (`stick <x> <ms>` in the input script): at -70 of 127 the game set a curvature of 0.0737 of 0.2899, the square of the stick's share. Not felt by hand yet. Rumble: not done |
| **Report the race list upstream** (6) | Not possible as an issue: the Carpocalypse2 repository has issues switched off. A pull request with a fix would be the only way |
| **Cutscenes** (7) | **They cannot play, with or without `-NOCUTSCENES`.** Three things in upstream's code: its program loop never comes by the opening film (it starts in the main screen); the film library's adapter tested libsmacker's results the wrong way round, so no film ever opened (fixed here, `libsmacker_adapter.c`); and once it opens, the player fails: on the SS1 a black screen at 15 pictures a second with a decode warning for every frame, then the game ends; on the 64-bit PC the heap is damaged. It has no sound yet either (upstream's own note). `C2_INTRO=1` runs the film at the start for whoever takes it further; without it nothing changes |

Found on the way:

- **A race could freeze for good.** 26 s into a driven race the game stood still and could not be left (the test's
  watchdog ended it). A profile showed 70 % of the time in `TeleportOpponentToNearestSafeLocation`,
  `TopUpRandomRoute` and `rand`: the walk along random road sections that looks for a place out of the player's
  view never found one. The walk now gives up after 20,000 steps and says so in the log with its distances
  (`opponent.c`). Not seen again in the two races after it; the cause is not found.
- **Random numbers out of range where `RAND_MAX` is not Windows' 0x7fff** (upstream): `FRandomBetween` gave up to
  twice the range asked for, the sound library's two `S3FRandomBetween` up to 65,538 times (`rand()` over 32767
  as it is). Both fixed (`utility.c`, `s3/src/audio.c`). Whether the freeze above came from this is not known.
- **A standing car's race is over in 15 to 100 s** (the game's "post race", which upstream has not written:
  `DoPostRace` is a stub, and the menu comes back). Three other stubs are reached in every race:
  `ProcessPursueAndTwat`, `ProcessGetNearPlayer` (opponents' behaviours) and `ConditionallyNoteSkid`.
- On the 64-bit PC the race crashes at the first bent car (`crush.c`, offsets written for 32-bit pointers): only
  the PC test bed, as the note in `tests/race.txt` says.

### Recommendations

1. **Play it by hand** first: steering feel with the stick, the triggers, sound and music by ear, a whole race,
   the pad in every menu. Nothing below matters more.
2. **The triangles, not the draws.** A frame costs by its triangle count (the table above), on the game's thread
   and the driver's alike. What is left to try: the game's own detail settings (its yon distance and car detail
   levels in `OPTIONS.TXT`), and a profile of a wide view (the profile of the evening before was of a light one).
3. **Rumble** through the hybrid library, as the other ports have.
4. **The frame limiter** sleeps to 60 a second and vertical sync is on as well; with both, a frame that just misses
   falls to the next refresh. Once races hold 60, keep only the vertical sync.
5. **The stubs** above (`DoPostRace` first: what the player sees when a race ends) are upstream's to write; a race
   that ends drops to the menu without its summary until then.
6. **The collection's OSD lines** (cheats, volumes) and a permanent entry in
   `pinedra/cores.d/boomer_shooter_collection.txt` with a picture for the launcher (`build-tools/install_on_ss1.sh`
   does the entry; run on 2026-12-30, see "On the SS1" above; the OSD lines are still to do).
7. **A fixed scene for measuring**: `C2_GL1_BATCH_AB` shows the way (a switch flipped inside one race); a scripted
   drive with fixed steps would let two builds be compared, as Dethrace's `bench.txt` does.
8. The films, if anyone wants them: see the table.

Dethrace (the Carmageddon port in `games/Carmageddon`) does not play this game; Carmageddon II is a different
executable on a later BRender. No data and no binaries of this game are in the repository. The Carpocalypse2 source
is, since 2026-12-29 (see "Where the source lives").

**Do the two Carmageddon ports share an engine?** The same engine family, not the same code. Both games are built on
Argonaut's BRender, and Carmageddon II's own code grew out of the first game's: 52 of Dethrace's 58 game source
files have a file of the same name here (`car.c`, `crush.c`, `pedestrn.c`, `opponent.c`...), beside 111 new ones.
But the two projects carry different BRender sources: of 90 BRender core files with the same name none is the same,
and of the software renderer's 39 none either. Only the OpenGL driver (`glrend`) is common ground: 24 files of the
same name, 7 identical and 5 nearly so. So the fixed-function path written for Dethrace can be carried over with
moderate work, and nothing else can be shared as it is.

## The route: Carpocalypse2

| Project | What it is | License | State | Use here |
|---|---|---|---|---|
| [Link4Electronics/Carpocalypse2](https://github.com/Link4Electronics/Carpocalypse2) | decompilation of `CARMA2_HW.EXE` to C with BRender in source, an SDL3 platform and three renderers | GPL-3.0 | 230 commits, 2026-08-21 to 2026-11-15, one author; its own report: 94.19 % of the functions implemented (4,862 of 5,162); releases for Linux (AppImage), Android, and a PS Vita port credited to a contributor | **the base** |
| [madebr/rec2](https://github.com/madebr/rec2) (a fork of dethrace-labs/rec2) | the older effort Carpocalypse2 grew from: C code that replaces functions inside the retail Windows executable | MPL-2.0 | 4,412 commits; a 32-bit x86 Windows build with MSVC or MinGW and DirectX; no Linux platform | none (Carpocalypse2 contains its work) |
| the original `CARMA2_HW.EXE` / `Carma2_SW.exe` under box86 and Wine | emulation | | not tried | rejected, below |

Checked by hand: both project pages and READMEs were read, Carpocalypse2 was cloned and its history, license file,
progress report (`reccmp-report/`) and source were looked at, and it was built and run (below). Read in a search
result only, not checked: that rec2's standalone executable "does not work and won't compile" (its current README
does not say so either way), and that the PS Vita port is released (a GameBrew page; upstream's README lists the
Vita port both under credits and under to-do).

Things to know about Carpocalypse2 before leaning on it:

- It is young and written with AI assistance (its README says so, and invites such contributions). 78
  functions still end in `NOT_IMPLEMENTED()`: most of the action replay (`replay_workers.c`), some opponent
  behavior (`ProcessPursueAndTwat`, `ProcessGetNearPlayer`), skid marks (`ConditionallyNoteSkid`), parts of the
  crush code (`CrushShapeDistSq`), one cutscene path. They log and return; the race goes on.
- The code keeps the original's 32-bit layout assumptions: structure fields read by fixed offsets
  (`*(tU16*)((tU8*)pActor + 0x28)`), pointers passed through `int` arguments. On a 64-bit PC that breaks: the
  first car damage in a race crashes (`FUN_004358a0` in `crush.c` takes a `br_vector3*` as `int pArg2`; the
  pointer loses its upper half). **The MiSTer is 32-bit, like the original**, so this class of fault does not
  apply there, but it means the PC test bed for this port has to be a 32-bit build (stage 1 below), not the
  x86-64 one.
- Renderers: `sdl3gpurend` (SDL3 GPU: Vulkan, Metal, D3D12; the default), `glrend` (OpenGL 3.2 core or ES 3.0,
  shaders), `softrend` (BRender's software renderer into a memory screen; upstream calls this path "known to be
  broken", it drew the first race here with the HUD's panels opaque). None is fixed-function, and the Pinedra
  runtime has SDL2, not SDL3: those are the two pieces of real work.
- `glrend` is the same driver as Dethrace's (BRender 1.3.2's `glrend`), reorganized: the state and object files
  moved to `drivers/commonrend` and are compiled once for GL and once for SDL3 GPU. The shader
  (`commonrend/brender.frag.glsl`) computes what Dethrace's does (color key, constant alpha, the "3dfx" fog
  `1 - exp(-(80 / fog_max) (z / yon)^2)`, environment maps by `atan`, the map transform, clip planes), plus a
  depth bias and a sorted pass for transparent groups (`glrend/transparency.c`). So the design of
  `games/Carmageddon/dethrace/.../glrend/gl1rend.c` (the table in `games/Carmageddon/PINEDRA.md`) carries over;
  the file itself has to be fitted to this tree's split.

### Why not emulation

The only other way to run the game is the Windows executable itself under box86 with Wine. Not tried, and not
worth trying first: box86 translates x86 code at a cost of several times the native speed, Wine's Direct3D
needs an OpenGL with shaders or its own software paths where Pinedra offers fixed-function OpenGL 1.x, Wine with
its prefix wants more than this board's memory leaves comfortable (about 1 GB), and the software-renderer
executable would have the translated CPU fill every pixel as well. The game asked for a Pentium 166 with a 3D
card when native; a 1000 MHz Cortex-A9 under translation is at or under that line before Wine's overhead. With a
native source that already compiles for this CPU, emulation has nothing to offer.

## What was done on the PC

All of it in WSL Ubuntu under `~/carma2-work`, by `build-tools/build_c2.sh` (no system packages, no Docker):

| Step | Result |
|---|---|
| `build_c2.sh deps` | SDL 3.4.16 built from source into `tools/sdl3`; glslang 16.6.0 and innoextract 1.9 from their releases |
| `build_c2.sh src` | upstream at commit `5a20d41e` |
| `build_c2.sh data` | `app/DATA` (271 MB, 1,981 files) and `app/music` (34 MB, seven Ogg tracks) unpacked from `setup_carmageddon2_2.1.0.28.exe` into `~/carma2-work/gog`; the game runs on a copy in `~/carma2-work/run` |
| `build_c2.sh host` | upstream unchanged, x86-64, 62 s, 100 warnings, no errors |
| `run_host.sh gl ...` | under Xvfb with Mesa llvmpipe (OpenGL 4.5 core): the main menu; with three presses of Return the first race (Beaver City) loads and draws: track, cars, HUD, map. It then crashes at the first car damage (the 64-bit fault above; backtrace taken with gdb: `DoBending` > `BendCar` > `FUN_00435550` > `FUN_004358a0` > `FUN_00435960`) |
| `run_host.sh software ...` | the same menu and race start with the software renderer at 640 x 480 |
| `build_c2.sh arm-check` | the whole tree cross-compiled with the collection's toolchain (`-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard`): all 449 objects compile, and it links against an SDL3 built without video or sound (text 1.99 MB, data 0.55 MB, bss 1.53 MB; NEEDED libm, libSDL3, libdl, libgcc_s, libc; newest symbol GLIBC_2.17). **A compile check only**: this binary has no way to draw on Pinedra and was not run |

Not done: no 32-bit run, no Pinedra platform, no fixed-function path, nothing on the SS1, no frame rate of any
kind. Screenshots of the runs are in `~/carma2-work/shots` (not in the repository).

## The game data

From the GOG installer (`innoextract -l`; 2,159 entries): `app/DATA` and `app/music` are all the port needs. The
rest is the three Windows executables (`carma2.exe` the launcher, `CARMA2_HW.EXE`, `Carma2_SW.exe`), their DLLs
and GOG's wrappers.

| In `DATA` | |
|---|---|
| `RACES` 123 MB, `CUTSCENE` 52 MB (two Smacker films), `INTRFACE` 30 MB, `PEDS` 22 MB, `64x48x8` 18 MB, `CARS` 14 MB, `SOUND` 6.6 MB | the bulk |
| 382 `.TWT` | the game's pack files (cars, races, fonts): read by upstream's `packfile.c` |
| 798 `.TIF` | textures, converted to BRender pixelmaps by libtiff (vendored) at load |
| 376 `.TXT`, 241 `.WAV`, 62 `.BON`, 43 `.DAT`, 36 `.SKL`, 21 `.BDD`, 19 `.MAT`, 13 `.ACT` | settings and scripts, sounds, pedestrian skeletons and models, BRender models, materials and actors |
| `OPTIONS.TXT`, `SAVEGAME`, keymaps | written by the game: `DATA` must be writable |

The game looks for `DATA` and `MUSIC/Track02.ogg` to `Track08.ogg` in its working directory and asks for file
names in Windows casing (upstream wraps `fopen` and `open` with a case-insensitive lookup on Linux). On the PC
the game used about 180 MB of memory in the first race.

## The plan from here

1. **A 32-bit test bed on the PC.** Either an x86 `-m32` build (needs the 32-bit Mesa and X libraries) or the ARM
   binary under qemu-arm with an ARM root (`~/bullseye-armhf/root` looks like one, not checked; qemu-arm is
   not on the PATH in WSL now). Without it nothing past the first collision can be checked off the MiSTer.
2. **A MiSTer platform next to `platform/sdl3`** (about 5,600 lines there; SDL appears nowhere else in the game):
   the window and OpenGL context on the Pinedra runtime's SDL2, the swap, timers, the case-insensitive file
   lookup as it is, the keyboard and the pad through the hybrid library (`MH_*`, as
   `games/Carmageddon/dethrace/dethrace/src/harness/platforms/mister.c` does), the S3 sound engine's output and
   the Ogg music (`stb_vorbis` is in the tree) to SDL2 audio or `/dev/MrAudio`. No network (`sdl3_net.c`), no
   software primitive library (`sdl3_plib.c`, 1,658 lines) unless the software renderer is wanted.
3. **A fixed-function path in `glrend`** (`BRENDER_GL1`), from Dethrace's `gl1rend.c`: state by `glTexEnv` and
   `glBlendFunc`, models from the prepared arrays, textures converted when first drawn, the 2D overlay in tiles
   with write tracking. New against Dethrace: the depth bias (`glPolygonOffset`), the sorted transparent pass,
   16-bit and true-color TIFF textures instead of 8-bit with a palette, and whatever this game's scene lighting
   needs (the shader has a lit path with a light count; Dethrace's lights were off).
4. **Build for Pinedra** the way `games/Carmageddon/build-tools/build_pinedra.sh` does: the runtime's
   `libSDL2-2.0.so.0` and `libGL.so.1`, `-shared-libgcc`, `--allow-shlib-undefined`, glibc 2.27 at most (the
   check build already stays at 2.17), the check that every GL function called is in the driver's stub.
5. **On the SS1** (to do there, nothing done): the data in `games/dnk/Carmageddon2/` (or a USB drive), a
   `pinedra/run.sh` after `games/Carmageddon/build-tools/pinedra_run.sh` (CPU at 1000 MHz, the tested maximum),
   the menu entry `_Other/Carmageddon II (Pinedra).mgl` and its line in
   `pinedra/cores.d/boomer_shooter_collection.txt`, then the frame rate in the first race, memory, the pad, sound.

A shorter first milestone is possible: stage 2 with the software renderer shown as one texture (the collection's
second kind of Pinedra port, `pinedra/mister_pinedra_present.h`). It needs no stage 3 and would put a picture on
the SS1 sooner, but slowly: Carmageddon's software renderer takes this CPU about 18 ms a frame at 320 x 200, and
this game draws more at 640 x 480. Worth it only as a check of the platform layer.

### Open questions

- **Speed is unknown.** The game does more per frame than Carmageddon (deforming car bodies, 3D pedestrians,
  larger levels). With the drawing on the GPU the CPU keeps physics, BRender's scene walk and the driver calls.
  A PS Vita port (a slower-clocked Cortex-A9) is said to exist; its frame rate was not looked up. No estimate is
  honest before a profile on the SS1.
- **How far the decompilation plays.** Verified here: menus and the start of one race. Not verified: a full
  race, damage (blocked on the PC by the 64-bit fault), pedestrians, missions, saving, the cutscenes (the
  Smacker player is a vendored libsmacker).
- **Where the source lives.** Dethrace is in the repository under `games/Carmageddon/dethrace`. Carpocalypse2 is
  GPL-3.0 as a whole, but its tree also carries material that is not: a Microsoft DirectX SDK
  (`external/dxsdk`, 208 MB), MSVC 5 headers (`src/msvc500`), import libraries for the game's DLLs
  (`src/brender/dll`, `external/iforce2`, `external/smackw32`). None of it is needed for a Linux build. Two
  ways: keep upstream outside the repository at a pinned commit with this port's files laid over it (what
  `build_c2.sh` does now), or vendor `src/carma2` and `src/brender` (22 MB) with libtiff and zlib as
  `games/Carmageddon2/carpocalypse2/`, leaving the Windows material out. WindyCityJess to decide before stage 2
  writes into the tree.
  **Decided 2026-12-29: in the repository.** `build-tools/vendor_c2.sh` copies the pinned upstream into
  `carpocalypse2/` (34 MB; `UPSTREAM.txt` there has the commit): the top `CMakeLists.txt`, `LICENSE`, `README.md`,
  `cmake/`, `docs/`, `src/brender`, `src/carma2`, and of `external/` the small stand-ins the build includes on every
  platform (`dummyqt`, `iforce2`, `smackw32` without their import libraries, `libsmacker`) with libtiff 4.7.1 and
  zlib 1.3.1 as plain files. Left out: `external/dxsdk`, `src/msvc500`, the old libtiff 3.4 of the Windows matching
  build, every `.lib`, packaging, the comparison reports, CI, and the trees' own `.gitignore` files (libtiff's hid
  its `build/` folder, which its CMake needs). The copy builds for the PC as upstream does (`build_c2.sh host` now
  builds it, from a copy in `~/carma2-work/src`; `C2_SRC=upstream` builds the clone). The port's changes go into
  this copy.

## The Pinedra build (2026-12-29)

Stages 1 to 4 of the plan above are done on the PC; stage 5 (the SS1) is not started.

### What is where

| File (under `carpocalypse2/`) | |
|---|---|
| `src/carma2/platform/mister/mister_main.c` | the start, the clocks, the end (SIGTERM), a crash line for the log, the unaligned float fix-up (below) |
| `.../mister_video.c` | the SDL2 window and OpenGL context, glrend's callbacks, the swap (frame limit, the hybrid library's overlay, screenshots) |
| `.../mister_input.c` | keyboard, pad and mouse from the hybrid library (`MH_ReadInput`), SDL's keyboard on a PC, the test script |
| `.../mister_audio.c` | the S3 sound engine's back end: a mixer of its own at 44.1 kHz, the Ogg music decoded as it plays, to `MH_AudioWrite` (the MiSTer) or SDL2 (a PC) |
| `.../mister_sys.c`, `mister_net.c`, `mister_br_platform.c`, `mister.h` | the game's system functions (files, time, the screen's set-up); no network |
| `src/brender/drivers/glrend/gl1rend.c` | the fixed-function path: state, draws, textures, the sorted pass, the back buffer and its 2D overlay |
| `src/brender/drivers/glrend/gl1/glad/glad.h` | GL 1.x headers in glad's place |
| `#ifdef BRENDER_GL1` in `glrend/devpmglf.c`, `devpixmp.c`, `sbuffer.c`, `sbuffer.h`, `gstored.h`, `drv_ip.h`, `util.c`, `CMakeLists.txt` and `commonrend/modelrender.c`, `renderer.c`, `gstored.c`, `devpixmp.c` | where the shader build's objects (programs, VAOs, buffers, FBOs) give way |
| `CMakeLists.txt`, `src/carma2/platform/CMakeLists.txt`, `external/smackw32/CMakeLists.txt` | `CARPOCALYPSE2_PLATFORM=MISTER`, `BRENDER_GL1`, `MISTER_HYBRID_HPS`; libsmacker for the films on this platform too |
| `src/carma2/common/crush.c` | one argument widened (`FUN_004358a0`'s `int` that carries a pointer): no change on 32 bits |

Nothing of this is compiled into the SDL3 build (`build_c2.sh host` builds and runs as before).

### The platform

- **The end.** The Pinedra driver sends SIGTERM when the core is taken away and gives the program 3 seconds.
  The handler only notes it; the game leaves through its own `QuitGame()` the next time it services the system
  or polls its keys, so `DATA/OPTIONS.TXT` and the saved games are written. A timer ends the program after 2.5 s
  if the game did not get there (a long load). The window's close and a core that stops answering
  (`MH_CheckAlive`) go the same way. Tested on the PC (`tests/quit.txt`): exit by itself in under a second,
  exit code 0, `OPTIONS.TXT` written anew; the same at the end of the qemu run, out of a race.
- **The pad.** The buttons in the order of `MISTER_HYBRID_JN="B,Y,A,X,L,Select,R,Start"`: accelerate, brake,
  handbrake, change view, repair, recover, map, pause (as the Dethrace core has them). In a race each presses
  the key the game has bound to that control (`gKey_mapping`, whatever the player made it), the triggers
  accelerate and brake, the left stick steers; in the menus the d-pad and stick are the cursor keys, Menu OK
  (and Start) is Return, Menu Back is Escape. Steering is digital for now.
- **A press that is not missed.** Pause, Menu OK and Menu Back stay pressed until the game has had two whole
  frames with them (or 300 ms where no frames are swapped, so that the game's wait-for-release loops end).
- **Sound.** Up to 64 voices with pitch, volume, pan and loops; the music streams from `MUSIC/TrackNN.ogg`
  (platform/sdl3 decodes a whole track into memory first, about 50 MB).
- **Unaligned floats.** The decompiled code reads floats at odd addresses (collision shapes in byte buffers).
  On ARMv7 a VFP load or store of an address that is not a multiple of 4 faults, and the kernel's fix-up does
  integer accesses only: the first build died of SIGBUS in `PlaneValue()` (physics.c) while the first race
  loaded. The platform's SIGBUS handler now does such an access itself (decodes the VLDR/VSTR, moves the value,
  goes on). In the qemu run there were about 180 of them, all while loading, none in the race; the log's frame
  rate line counts them (`C2_MISTER_STATS=1`). **Whether the MiSTer's kernel delivers these faults the same way
  as qemu is not verified.**

### The fixed-function path

The shared code fills the shader's uniform block (`shader_data_model`) as for the shader build; `gl1rend.c`
turns the block into fixed-function state (the table at its top): texture x primary color by `GL_COMBINE`, the
color key as alpha 0 on black with the alpha test, texture alpha (ARGB 4444) by the combiner's alpha, linear fog
(`GL_LINEAR`, the game's own distances), environment maps per vertex on the CPU, clip planes by `glClipPlane`,
culling with BRender's clockwise front faces, the depth offset by `glPolygonOffset`, blended groups kept for a
sorted pass after the opaque ones. Models are drawn with client arrays from a copy made when BRender prepares
them (where the shader build fills buffer objects). All textures go up as RGBA 8888 converted on the CPU.

The back buffer is the window's (no framebuffer objects, one to one at 640 x 480). The game's 2D (HUD, menus,
text) goes into a 565 overlay that is magenta where nothing is, drawn over the picture in 64 x 64 tiles before
any GPU work on the buffer; a tile's texture is defined anew only when its pixels changed. The game flushes about
30 times a frame in a race, so the overlay's rows are write-tracked (read-only after a flush, the first write
faults and notes the band): a race reads 4 of 8 bands a frame.

Not in this path: depth clamp (the sky's far band may clip at some angles), BRender's built-in font text on the
screen (the game uses its own fonts), wireframe, copies between back buffers (the game makes none).

### Building and testing on the PC

```sh
games/Carmageddon2/build-tools/build_c2.sh mister-host   # the platform with glrend's shaders (Mesa, core profile)
games/Carmageddon2/build-tools/build_c2.sh mister-gl1    # the platform with the fixed-function path (Mesa, compatibility)
games/Carmageddon2/build-tools/build_c2.sh pinedra       # -> ~/carma2-work/build-pinedra/Carmageddon2 (ARM, stripped)
games/Carmageddon2/build-tools/run_mister.sh build-mister-gl1 45 gl1                      # tests/race.txt under Xvfb
games/Carmageddon2/build-tools/run_mister.sh build-mister-gl1 40 quit tests/quit.txt      # SIGTERM in the menu
games/Carmageddon2/build-tools/qemu_test.sh 480 qemu                                      # the ARM binary under qemu
```

| Check | Result |
|---|---|
| `pinedra` | 2.6 MB stripped; NEEDED libm, libSDL2-2.0, librt, libpthread, libdl, libGL, libgcc_s, libc; newest symbol GLIBC_2.27; libgcc_s `GCC_3.5`; no static unwinder; 52 GL functions called, all in the Pinedra driver's stub; no RPATH |
| `mister-gl1`, `tests/race.txt` | Mesa llvmpipe, "4.5 (Compatibility Profile)": the menu and the first race as the shader build draws them (track, cars, sky, the HUD with its translucent panels, the map); 35 to 50 fps on the PC where the shader build has 4 to 14. A race frame: about 500 draws, 4,500 to 5,900 triangles, 2 texture uploads, 17 overlay tiles |
| `mister-gl1`, `tests/quit.txt` | above |
| `mister-host` | the same menu with the shaders: the platform by itself is right |
| `qemu_test.sh`, `tests/qemu_race.txt` | the ARM binary, qemu-arm 8.2 (fetched as a .deb and unpacked, no system package), an SDL2 and a libGL that do nothing: loads, the menus, the first race driven for about 2,600 frames with steering (`ConditionallyNoteSkid`, `ProcessPursueAndTwat` reached), to the end of the race (`DoPostRace`), then SIGTERM and a clean exit, code 0. No picture and no sound in this run |
| the 64-bit PC builds | still crash at the first car damage a few seconds into a race (one such fault is fixed in `crush.c`, the next is inside `FUN_00435960`): PC pictures of a race are of its first seconds only |

**A 32-bit x86 build was not possible** without system packages (no 32-bit C library, Mesa or SDL2 in WSL), so
the 32-bit test bed is the ARM binary under qemu: it proves the game's code, not the picture.

### To try on the SS1 (nothing below is done)

1. The data: `DATA/` and `MUSIC/` (the GOG installer's `app/DATA`, and `app/music` renamed to `MUSIC`; about
   305 MB; `build_c2.sh data` unpacks them to `~/carma2-work/gog/app`) into `/media/fat/games/dnk/Carmageddon2/`.
   `DATA` must be writable. Not into the repository.
2. The binary `~/carma2-work/build-pinedra/Carmageddon2` to `/media/fat/games/dnk/Carmageddon2/pinedra/Carmageddon2`
   and `build-tools/pinedra_run.sh` to `.../pinedra/run.sh` (both executable).
3. The line `Carmageddon II (Pinedra)|/media/fat/games/dnk/Carmageddon2/pinedra/run.sh` in
   `/media/fat/pinedra/cores.d/boomer_shooter_collection.txt`, and the menu entry
   `_Other/Carmageddon II (Pinedra).mgl` as a copy of `_Other/Carmageddon (Pinedra).mgl` with that set name.
4. Start it; the log is `/tmp/carmageddon2_pinedra.log`. For a first look add to
   `/media/fat/games/dnk/Carmageddon2/pinedra/env.sh`: `export C2_MISTER_STATS=1 C2_GL1_STATS=300 PND_STATS=60`.
   By hand (Pinedra Collection's core loaded under a set name its daemon does not know, as for Carmageddon):
   `cd /media/fat/games/dnk/Carmageddon2 && LD_LIBRARY_PATH=/media/fat/pinedra/lib PND_CPU_MHZ=1000
   MISTER_HYBRID_JN="B,Y,A,X,L,Select,R,Start" nice -n -20 taskset 0x03 env -u HOME -u XDG_DATA_HOME
   pinedra/Carmageddon2 -NOCUTSCENES`.

What to look for first: whether it starts at all (the unaligned float fix-up, above); the menus' picture; the
frame rate in the first race and the `gl1:` line (draws, uploads, bands); the pad in the menus and in a race;
sound and music; loading the menu core while it runs (the log must say `asked to quit` and `OPTIONS.TXT` must
have a new time).

### Open

- Everything on the SS1: nothing is measured or seen there.
- The frame rate: a race is about 500 draw calls a frame (Carmageddon has about 100), each a few state changes
  into the driver; 2 textures are converted and uploaded with mipmaps every frame (animated maps).
  `C2_GL1_MIPMAPS=0` and `C2_GL1_SORT=0` are there to measure with.
- The films (Smacker, libsmacker) are not tested on this platform: `pinedra_run.sh` starts with `-NOCUTSCENES`
  until `C2_CUTSCENES=1` is set.
- Analog steering, rumble, the collection's OSD lines (cheats, volumes) and the widescreen field of view are not
  wired; the game's own options menu sets volumes.
- The pad mapping, the triggers and sound were not exercised by hand anywhere; the PC tests press keys.
- The Pinedra driver's fog is per vertex; large road triangles will fog a little differently from the shader.

## Files

| File | |
|---|---|
| `build-tools/build_c2.sh` | `deps`, `src`, `data`, `host`, `arm-check`, `mister-host`, `mister-gl1`, `pinedra`; work folder `~/carma2-work` |
| `build-tools/vendor_c2.sh` | copies the pinned upstream into `carpocalypse2/` |
| `build-tools/pinedra_run.sh` | the start script for the MiSTer (a draft, installed nowhere) |
| `build-tools/run_mister.sh`, `tests/race.txt`, `tests/quit.txt`, `ppm2png.py` | a PC build of the MiSTer platform under Xvfb with an input script; its screenshots as PNG |
| `build-tools/qemu_test.sh`, `tests/qemu_race.txt` | the ARM binary under a user-mode qemu with stand-in libraries |
| `build-tools/run_host.sh` | runs the SDL3 PC build under Xvfb, presses keys, takes screenshots |
| `build-tools/xkeys.py`, `build-tools/xwd2png.py` | key presses by XTest; Xvfb's framebuffer to PNG (no packages needed) |

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md).

This project was developed with the assistance of AI.
