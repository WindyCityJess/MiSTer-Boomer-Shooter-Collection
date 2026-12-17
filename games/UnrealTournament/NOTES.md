# SurrealEngine for MiSTer: notes

How the port works and how it is built. For playing it, see the [README](README.md).

## The software render device

Surreal Engine's render devices are Vulkan, OpenGL and Direct3D 11. With `-DMISTER_HYBRID=ON` none of them is built, nor the libraries they need (SurrealGPU, X11, Wayland, D-Bus, GTK, fontconfig, OpenAL, ALSA), nor the editor and debugger. What is built instead:

- `SurrealEngine/RenderDevice/Software/SoftwareRenderDevice.cpp`: every draw call of the engine's `RenderDevice` interface rasterized on the CPU into a 32-bit frame with a floating point depth buffer (1/z). Polygons are clipped at the near plane, projected, and filled row by row; texture coordinates are perspective correct every 16 pixels and linear in between, as in the software renderers of the game's time. Lightmaps and fog maps are sampled bilinearly at those 16-pixel steps. The frame goes to the window as a bitmap (`Widget::PresentBitmap()`), which SDL's "mister" video driver hands to the core.
- `SurrealEngine/Audio/AudioPlayer/SDLAudioPlayer.cpp`: the engine's own mixer played through SDL.
- `SurrealEngine/MiSTer/mister_port.c`: frame pacing (`MiSTer_WaitFrame()` after every frame), the message when no game is found, the exit code.
- `Tools/SoftwareRenderTest`: draws a lit floor, tiles and a triangle without a window or game data, checks pixels whose values are known, writes the frame as a PPM and times the floor. It is built with the game (`build/<target>/SoftwareRenderTest`).

No launcher window: the game is the folder named on the command line. The window is 320x240 (`SURREAL_MISTER_MODE=<width>x<height>` for another mode).

What is missing and what could make it faster: [BACKLOG.md](docs/BACKLOG.md).

## Building

Everything builds in Docker on a Linux PC.

```sh
git clone https://github.com/WindyCityJess/MiSTer-Boomer-Shooter-Collection.git
cd MiSTer-Boomer-Shooter-Collection/games/UnrealTournament
./build.sh              # ARM game binary  -> build/mister/surrealengine
./core/build_core.sh    # FPGA core (Quartus Lite 17.0.2) -> core/output_files/SurrealEngine.rbf
./package.sh            # release zip      -> dist/SurrealEngine_YYYYMMDD.zip
```

The toolchain image (Debian bullseye, glibc 2.31 to match the MiSTer) is built from `hybrid/toolchain/` on first use. The first build also downloads and builds SDL2, SDL2_mixer and SDL2_net.

### Repository layout

| Path | |
|---|---|
| `hybrid/` | submodule: [ItsDanik/Hybrid_MiSTer](https://github.com/ItsDanik/Hybrid_MiSTer), what all our hybrid ports share: the FPGA host module, the ARM side library, SDL2 drivers, the launcher (`danik_hybrid_ports.sh`), toolchain and conventions. See its README. |
| `core/` | FPGA core, based on [Template_MiSTer](https://github.com/MiSTer-devel/Template_MiSTer): `SurrealEngine.sv` (OSD and button names) around `hybrid/rtl/hybrid_host.sv` |
| `surrealengine/` | dpjudas/SurrealEngine with the MiSTer changes, in this repository since 2026-11-30 (before: branch `mister` of the fork WindyCityJess/SurrealEngine_MiSTer, whose `main` held this folder) |
| `package/` | files shipped in the release next to the binary (`danik_hybrid_launch.sh`, README), and `games.txt`: the games and their menu entries |
| `releases/` | release packages |

### Development notes

- *Gamma* (WindyCityJess, 2026-12-08): the framework's OSD line after *Scandoubler Fx* (status bits 112:110; `hybrid/README.md` "Video modes", `hybrid/rtl/hybrid_gamma.sv`), between `hybrid_host` and `video_mixer` in `core/SurrealEngine.sv`, as in the template. No game code. Not installed on the SS1 (Unreal Tournament runs on the jfSW core there, `dnk-Unreal Tournament.mgl`); built so the core stays in step.
- `./build.sh host` builds the same game for the PC. It runs against `hybrid/tools/fakecore`, a stand-in for the FPGA core that takes scripted input and saves screenshots and audio:
  ```sh
  gcc -O2 -o build/host/fakecore hybrid/tools/fakecore.c
  build/host/fakecore /tmp/shm script.txt audio.raw &
  cd <data folder> && MISTER_HYBRID_SHM=/tmp/shm <repository>/build/host/surrealengine
  ```
- `MISTER=root@<address> tools/test_on_mister.sh <id>` tries the build on a MiSTer next to what is installed there, without installing it: from `/tmp`, with the installed game's folder mirrored there (what the game writes stays in `/tmp`) and its own OSD settings. `list` and `nodata` for the core started by itself and without data, `log` for the game's log, `stop` to remove all of it again.
- `touch /tmp/surrealengine_nolaunch` on the MiSTer keeps the core loaded without starting the game, so you can start a development binary by hand (set `MISTER_HYBRID_CORE=SurrealEngine`, and `MISTER_HYBRID_SET` for a game's set name). `/tmp/danik_hybrid_ports.log` shows what the launcher daemon did.

## Memory: destroyed actors and unloaded maps are freed (2026-12-05)

The engine never freed anything (`GC::Collect` is commented out upstream), and on the SS1 the game ran out of
memory in minutes. Found with a PC build of the MiSTer configuration (WSL `~/ionfury/third/surreal-host`, the
hybrid library compiled natively, `SDL_VIDEODRIVER=dummy`) and heaptrack:

- the intro map spawns ~2,700 `UT_SpriteSmokePuff` a second (`SmokeGenerator`), each kept ~1 KB after its
  LifeSpan ran out: 5.5 MB/s. Actors destroyed by their LifeSpan are now freed 3 seconds later
  (`ULevel::FreeExpiredActors`, once a frame from `Engine::Run`; `SURREAL_KEEP_EXPIRED=1` turns it off);
- every spawn made a new name (class + counter) in a name table that never shrinks: freed actors' names are used
  again by the next spawn of their class (`UActor::RecycledNames`);
- the intro reloads `CityIntro` every ~95 s and each load made a new package while the old one stayed, ~45 MB a
  time: at `UnloadMap` every object of the old map package is freed (`FreeMapPackage` in Engine.cpp; its delayed
  loads and queued actors dropped first; script `new` objects live in the Engine package and are not touched;
  `SURREAL_KEEP_LEVELS=1` turns it off).

PC, intro, no input: 820 MB after 2 minutes before; 297 MB after 5 minutes and flat after.

## The white picture: lightmaps, fog maps and S3TC textures (2026-12-07)

On the SS1 the intro (CityIntro) was nearly all white with a few black shapes. The PC build showed the same, so it
was not ARM-specific (no float-to-int, `char` or NEON difference). The cause, in
`RenderDevice/Software/SoftwareRenderDevice.cpp` (`ConvertMip()`, whose `default:` case fills a texture it does not
know with white):

- the light system makes lightmaps and fog maps as `RGBA32_F` (`LightSystem_Light.cpp`, `LightSystem_Fog.cpp`, the
  "float high quality" branch). Every lightmap was white (twice the light) and every fog map white and opaque, which
  covered each world surface with white;
- this game's textures carry S3TC mipmaps (`bHasComp`), and `UTexture::Load` makes those the `UsedMipmaps`
  (`BC1`..`BC3`): every world texture was white too.

Fixed: `RGBA32_F` is converted (clamped as floats, NaN to 0); a texture with S3TC mipmaps is drawn from its 8-bit
mipmaps and palette (`GetTextureSource()`, as UT's own software renderer did), and BC1/BC2/BC3 are decoded for a texture
that has no others. Meshes were drawn right before (P8 skins), which is why the soldier and the smoke looked fine.

Frames without a screen: `SURREAL_SHOT=<prefix>` writes every `SURREAL_SHOT_EVERY`'th frame (300 by default) as
`<prefix><n>.ppm`. On the PC: `SURREAL_SHOT=~/xd/ut/r SURREAL_SHOT_EVERY=60 SDL_VIDEODRIVER=dummy
SDL_AUDIODRIVER=dummy ~/ionfury/third/surreal-host2/SurrealEngine <data folder>`.

## Speed, a crash and the missing opponents (2026-12-07)

### Where a frame's time goes

`SURREAL_PROF=<n>` prints, every n frames, the time of a frame split into: `outside` (between two frames: the
game's tick, scripts, physics), `scene` (inside the frame but not in a draw call: visibility, lightmap and fog map
building, the HUD's scripts), the draw calls by kind (`world`, `mesh`, `tile`, ...), `convert` (texture, lightmap
and fog map conversion, part of the draw calls), and a second line with the engine's parts
(`Utils/FrameProfile.h`: `visibility`, `lightmaps`, `fogmaps`, `meshes`, `overlays`, `postrender`). Off unless set.

PC (WSL, -O2), 320x240, averages:

| | before | after |
|---|---|---|
| Intro (CityIntro), 2,400 frames | 34.7-37.2 ms: outside 14-16, scene 13 (visibility 3.8, lightmaps 2.6, fog maps 4.6), world 6, convert 0.4-0.6 | 24.9-34.2 ms: fog maps 1.5, mesh draw half |
| Botmatch DM-Deck16][, playing | 14-23 ms: world 3-6, meshes 3-5 (device 2.3-3.4), overlays (weapon) 3, HUD scripts 1.9, visibility 1-4, outside 2-3.5 | 11-14 ms: mesh draw 1.5-1.9 |

The conversions of lightmaps and fog maps were not the cost the white-picture fix added (0.4-0.6 ms a frame in the
intro): lightmaps are converted only when rebuilt, and the fog maps' building (3-9 ms in the intro, every frame) was.

qemu (`qemu-arm-static -cpu cortex-a9`, the ARM binary) is no guide for the ARM's split: it emulates VFP/NEON
floating point in software, so float code (physics, AI, the BSP walk) comes out 50-150 times the PC's while the
integer span loops are 10-15 times. Static view in DM-Deck16][: world 91.6 ms with the new span loops against
114.2 ms with the old one (`SURREAL_SLOWSPAN=1`), the same frame. A real profile on the SS1 is still to be made.

### The SS1 itself (2026-12-07 21:42, build 7a1b286d)

The first profile on the SS1: `SURREAL_PROF=120`, 320x240, the practice match DM-Deck16][ with four bots started
from the command line (`SURREAL_ARGS="--url=DM-Deck16][?Game=Botpack.DeathMatchPlus"`, `SURREAL_EXEC="200:fire"`),
about 100 s. Before the bots come out 86-97 ms a frame (10-12 fps); with the bots fighting 150-175 ms (5.7-6.9 fps):
outside (the game's tick, scripts, physics) 53-70, visibility 23-25, world draw 28-29, mesh draw 11-14 (the meshes
part 18-24 with their lighting), lightmaps 6-7, overlays (the weapon) about 10, postrender about 8.5, present 2.5.
174 MB resident. Drawing is about 45 ms of it: a GPU (the Pinedra work) would take the frame to roughly 100-120 ms;
the larger levers are the script/physics tick with bots and the BSP visibility walk, both on the ARM.

### Changes

- `Light/LightSystem.cpp` (crash): a practice match crashed on the PC 5 to 10 seconds after Fire started it, in
  `LightSystem::InitVertexLight` drawing the first person weapon. An actor keeps the lights touching it until it
  moves; a light that was destroyed (an effect's LifeSpan) stayed in that list and `ULevel::FreeExpiredActors` freed
  it 3 s later. Now, when a light leaves the level, every actor's list is made again. `SURREAL_KEEP_EXPIRED=1` did
  not crash, which pointed at it. The other session's `ULevel::ClearReferencesTo` clears script properties, not this
  C++ list.
- `RenderDevice/Software/SoftwareRenderDevice.cpp`: the common span (opaque, depth tested, power-of-two texture) drawn
  by one of 16 specialized loops (masked, lit, fogged, depth write) instead of the general one with its tests per
  pixel; the same arithmetic. `SURREAL_SLOWSPAN=1` uses the general loop. qemu 14-20 % less world time (the same frame), PC 0-18 %.
- `Light/LightSystem_Fog.cpp`: a fog map is built again only when the camera or the surface moved
  (`engine->CameraLocation`, the surface's coordinates); before, every frame. A camera standing still in fog costs
  nothing now.
- `Light/FogmapBuilder.cpp`: every surface of a fog zone was built against every fog ball of the map; a ball that no
  ray from the camera to the surface can cross (apart from the box around the camera and the surface's texels) is
  skipped. Intro fog maps 4.6 to 1.5 ms. `SURREAL_FOGCHECK=1` builds them anyway and counts texels the skip would
  have changed: 331,000 skips, 0 texels.
- `Render/VisibleMesh.cpp` (LOD meshes, all of UT's): faces turned away from the camera are skipped before they are
  lit, unless two sided, as UE1's renderers did (the GPU devices draw both and let the depth test hide them).
  `SURREAL_MESHCULL=0` draws both again (-1 the wrong side, for tests). Mesh draw calls 3.4 to 1.9 ms, 2.3 to 1.5 ms.
  The weapon and the bots look the same (compared in a match; the other sign shows the weapon's inside).
- `Render/BspClipper.cpp`: without SSE (the ARM) the test for "this triangle needs no clipping" was
  `needsclipping || clipd[i]`, true for any distance that is not 0, so every triangle of the visibility pass went
  through the 6-plane clipper. Now `clipd[j] < 0.0f`, as the SSE path. The clipper's result for a triangle inside
  is the same triangle, so the picture is the same. Not measurable under qemu (see above).

Pictures: frames written with `SURREAL_SHOT` before and after each change are the same, except 1-2 pixels in the
middle (the crosshair's timing) and, for the mesh culling, nothing visible.

### Test hooks (the PC, `Render/RenderSubsystem.cpp`)

- `SURREAL_EXEC="<frame>:<command>|..."`: a command at a frame, as if bound to a key (`fire`, `summon <class>`);
  `!con <command>` an engine console command (`!con exit` ends the run cleanly); `!game <property> <value>` sets a
  property of the level's GameInfo.
- `SURREAL_PAWNLOG=<n>`: every n frames the level's pawns (class, state, health, where, hidden, mesh);
  `SURREAL_GAMEPROPS="<property>,..."` adds the GameInfo's.

### The missing enemies

- Practice match (DM-Deck16][, `?Game=Botpack.DeathMatchPlus`): the 4 bots (`InitialBots`) are spawned at once and
  wait hidden in `Dying` / `WaitingForStart` while the player is in `PlayerWaiting`; Fire starts the match and they
  come out (`Roaming`, `RangedAttack`, the player's health 100 to 52). They tick and are drawn. A few seconds later
  the crash above.
- Tutorial (DM-Tutorial, `TrainingDM`): the steps advance with the pad (strafe, jump, look); at step 20 the Nali
  target is spawned on the barrel (`!game EventIndex 20` to get there) and is drawn. The opponent of the last step
  (23, `RemainingBots = 1`) is a rated bot: `SpawnRatedBot` needs `RatedMatchConfig`, made by `InitRatedGame`, which
  `LadderInventory.TravelPostAccept` calls. The ladder starts the tutorial with `ClientTravel(..., TRAVEL_Absolute,
  True)`, and `Engine::LoginPlayer` accepts travel items only for `TRAVEL_Relative`: the LadderInventory is dropped,
  `InitRatedGame` never runs, no rated bot can be spawned (the same for every ladder match). Fix (Engine.cpp, the
  other session's file): accept them also when the travel carried items, `ClientTravelInfo.TravelType ==
  ETravelType::TRAVEL_Relative || ClientTravelInfo.TransferItems`, as UE1 did. Not yet tried.

ARM binary of this state: `build/mister/surrealengine` md5 6d055fa897ac81a44cfd69b360ce7932 (with the other
sessions' changes of the moment: `ULevel::ClearReferencesTo`, the gamepad).

## The CPU side: freeing expired actors, the bots' path search, the BSP clipper, the tick spikes (2026-12-08)

The SS1's first profile had `outside` (the tick) at 53-70 ms and `visibility` at 23-25 ms with the bots fighting.
Measured on the PC with a build of the ARM's code paths (`-DSURREAL_NOSSE`: the plain C paths the ARM takes instead
of SSE), callgrind (instruction counts) and the new parts of `SURREAL_PROF`'s second line, in the practice match
(DM-Deck16][, four bots, Fire at frame 200), standing and walking (`SURREAL_PADTEST`).

### Changes

- `Packages/Engine/Resources/Level/ULevel.cpp` (freeing expired actors, every 2 s): before the actors are freed,
  every property of every actor was looked at with up to three `dynamic_cast`s, to clear the references to them
  (`ClearReferencesTo`): ~600 actors with ~150 properties, ~0.4 million casts each time, 25-50 ms on the PC in one
  frame every 2 s (0.2-0.25 ms a frame on average; about as much as the whole tick of the level). Which properties
  can hold a reference is now worked out once per class and struct (`GetRefProperties`); the others are not looked
  at. The same references are cleared (`SURREAL_FREELOG` lists the same frees and clears before and after). The
  tables are made again after a map's objects are freed. PC: 40-48 ms to 1.5-2.4 ms the longest, 0.19-0.25 to
  0.01 ms a frame.
- `Packages/Engine/Actors/Pawn/UPawn_Path.cpp` (`FindPathToEndPoint`, the bots' path search, run once for every
  item a bot wants in `FindBestInventoryPath`): the shortest distance to each point was kept in a hash map made for
  every search (a tenth of the tick in callgrind); it is now kept in the point (`UActor::PathSearchStamp`,
  `PathSearchDistance`, valid for one search). Checked by running the old search next to the new one in the same
  game: 2,000 searches, none different. Tick 0.60-0.67 to 0.54-0.61 ms (within the noise of the PC; the longest
  tick of a bot, 13-32 ms, is still the path search plus the walking tests it makes).
- `Render/BspClipper.cpp` (visibility): the clipper that decides which surfaces and actors can be seen draws
  every surface's spans at 2048x1080, whatever the size of the picture (1080 rows a surface at 320x240). It still
  does, so it finds the same surfaces as before, but it now keeps cells of 64x8 of its buffer that are covered
  from end to end (`AreCellsCovered`): a surface whose picture lies in such cells is not rasterized at all, and a
  triangle's rows are drawn in bands of 8, a band in covered cells being skipped (its rows would find nothing
  open and change nothing). A cell found open is not looked at again until something is drawn into it.
  `SURREAL_CLIPCELLS=0` turns it off. Standing in DM-Deck16][: 115,000 rows a frame to 27,000, 404 of 708
  surfaces skipped whole; callgrind 14.7 to 11.2 billion instructions in 900 frames (-24 %). Walking (the
  `SURREAL_PADTEST` route, mostly open views): 11.6 to 11.5 billion, no gain. Same surfaces and the same lightmap
  calls a frame (150/143/141/144 in both); `SURREAL_CLIPPIC=1` (the scene drawn without and with the cells in the
  same frame): 0 pixels differ in 2,400 frames; the game the same actor for actor.
  An earlier version of this day worked at the picture's size with a test of the pixels a surface only touches
  (`IsTouchingVisible`): visibility 23-25 to 13 ms on the SS1, but it passed 20-25 % more surfaces and the world
  draw rose 8-9 ms, so it was taken out. What it would need to be both cheap and as tight: coverage at the
  picture's size, and the full-resolution rule only for the pixels on a surface's edges.
- `Packages/Core/UObject.h` (`TryCast`): the result of the last `dynamic_cast` to each type is kept with the
  object's vtable (thread_local), as a cast depends only on the object's class. A bot's walking test casts itself
  in every move; on the ARM a cast compares type names with strcmp. `dynamic_cast` in the tick 153 to 39 million
  instructions in 1,500 frames.
- `Collision/BottomLevel/TraceAABBModel.cpp`: a box sweep against a BSP hull went on clipping the bevel planes
  after a plane had shown it cannot hit (nothing after that changes the result). Small: the bots' reachability
  tests 5 % fewer instructions.

PC, practice match, 3,600 frames standing (averages of the windows after the first, two runs each), and the
walking route; the PC's times are noisy (WSL), callgrind's counts are not:

| | before | after |
|---|---|---|
| Standing: outside | 0.74-0.90 ms | 0.50 ms |
| Standing: tick | 0.48-0.58 ms | 0.42 ms |
| Standing: visibility | 1.50-1.78 ms | 1.45-1.47 ms |
| Walking: outside | 0.74-0.84 ms | 0.53-0.55 ms |
| Freeing expired actors, the longest | 27-46 ms | 1.1-1.4 ms |
| Level tick, callgrind, 1,500 frames | 2.88 billion | 2.44 billion |
| Visibility standing, callgrind, 900 frames | 14.7 billion | 11.2 billion |

The SS1 with the first version (2026-12-08, the coordinator's run): outside 53-71 to 30-56 ms, `expired` 0.2-0.75 ms
a frame [max 18-27 ms], `tick` 27-53 ms [max 108-143 ms].

### The tick spikes

`SURREAL_TICKSPIKE=<ms>` now also says where a long tick went (`Utils/FrameProfile.h`, `SpikeProfile`; the parts
nest). On the PC every long tick of a bot (6-12 ms; 100-230 ms on the SS1) is the same: a bot in `Roaming` deciding
where to go. `FindBestInventoryPath` runs one path search per item it wants (57-67 of them, 2-5 ms), and it and the
two `FindPathToward` calls that follow each mark the reachable navigation points (`MarkReachableNavEndPoints`, 3
times, 3-6 ms): 50-165 `ActorReachable` tests, each simulating the walk there in up to 32 steps of 4-5 box sweeps,
1,100-3,400 sweeps in one tick (`ReachableWalking`, 89 % of `ActorReachable`). Everything that keeps the game the
same was done (the path search's map, the casts, the bevels); what is left is the number of sweeps. Making the
spikes go needs a change in what the bots do, for Jess to choose: remember a point's reachability for a short time
(the three markings in one tick test the same points from the same place, but scripts may move things between
them), spread one decision over several frames, or fewer walking steps.

### Pictures

With the cells: 0 pixels differ (above). With the earlier picture-size clipper: 57 frames of 2,400 differed,
413 pixels.

### Game behavior and its test hooks

- `SURREAL_SEED=<n>` fixes the random seed, `SURREAL_FIXEDSTEP=<ms>` makes every frame that long in game time:
  two runs of the same binary then play the same game, also with the PC loaded (6 at once).
- `SURREAL_PAWNLOG` also prints a checksum of every actor's place, rotation, velocity and state
  (`actors <n> checksum <x>`); `SURREAL_PAWNLOG_ALL=1` every actor's values (as hex floats).
- `SURREAL_TICKSPIKE=<ms>` names the actors whose tick took longer, and where the time went.
- `SURREAL_PROF`'s second line has `tick` (the level's actors) and `expired` (freeing), with `[max <ms>]`.
- Build options for the PC: `-DSURREAL_NOSSE` (the ARM's C paths), `-DSURREAL_CALLGRIND` with
  `SURREAL_CG=<start>:<stop>` (frames) for `valgrind --tool=callgrind --instr-atstart=no`.

Found on the way, not fixed: the game depends on where the heap puts things. The same binary, with only glibc's
allocator told not to keep its per-thread cache (`GLIBC_TUNABLES=glibc.malloc.tcache_count=0`), plays a different
game from about frame 800 (first an item's place, then the bots' paths); so does any build whose objects have
another size (the path search's two ints in `UActor`), and one that finds the visible set an extra time each frame. valgrind's memcheck finds no read of memory that was not written up to frame 950, so it is an order or a
hash of pointers somewhere, not a read of garbage. Because of it, runs of the new build were not compared with the
old one frame by frame past that point; the changes were checked each on its own (the same frees, the same paths,
the pictures in the same frame). Also: the game's random numbers are shared with the drawing (the fire textures
call `rand()`), so whatever changes what is drawn changes the game's later random numbers too.

ARM binary of this state: `~/ut-cpu-arm/out/surrealengine` (WSL), md5 a80ef0e3a4391e98d9b1f3c130cd255d (linked with
`-no-pie -static-libstdc++ -static-libgcc`, as build.sh), built from
HEAD cf5b966053 plus these changes only (not the other sessions' uncommitted work: the OpenGL1 device, the gamepad
and window changes).

### On the SS1 (2026-12-08, installed: 7b9c6dea, the old one kept as surrealengine.prev_20261208)

Same practice match, `scratchpad sweep/utprof.sh` (SURREAL_PROF=120, Fire at frame 200), the in-match lines:

| build | ms/frame | outside | visibility | world | tick [longest call] |
|---|---|---|---|---|---|
| 7a1b286d (before) | 146-187 | 53-71 | 23-25 | 28-30 | - |
| first try (picture-size clipper) | 127-149 | 30-56 | 13 | **37-38** | 27-53 [108-143] |
| a80ef0e3 (cells clipper, tick changes) | 119-165 | 18-56 | 20 | 29-34 | 15-53 [69-364] |
| 7b9c6dea (the same + the Pinedra work, off) | 129-158 | 22-65 | 20 | 29-30 | 18-63 [93-211] |

- The picture-size clipper let ~20% more surfaces through (lightmap calls 182 vs 143), and drawing them cost what
  visibility saved: dropped for the cells version, which keeps the old surface set exactly.
- Freeing expired actors: at most 18-29 ms once every 2 s (was a much larger spike).
- The bots' single-tick spikes (100-360 ms) remain: removing them changes bot behavior, Jess's decision (above).
- The ARM build must link `-static-libstdc++ -static-libgcc` (tools/build_mister.sh does): the SS1's libstdc++
  lacks GLIBCXX_3.4.29+.

## A bot's destination spread over frames (2026-12-08, `SURREAL_BOTSPREAD`)

Jess's choice for the tick spikes (above): a Roaming bot's choice of where to go is made over several frames.
`Packages/Engine/Actors/Pawn/UPawn_Path.cpp`, `UPawn.h`, `UPawn_Tick.cpp`.

- `SURREAL_BOTSPREAD=<n>`: on in MiSTer builds (96), `0` as before. A bot's work in a frame is counted, not timed,
  so `SURREAL_FIXEDSTEP` runs repeat: a walking test (`ActorReachable`) 4 units, a path search 1, <n> units a frame
  for each bot.
- `FindBestInventoryPath` from the Roaming state is done in steps. First it marks the points the bot can walk to,
  as `MarkReachableNavEndPoints` (up to ~60 tests). Then it runs one path search for every item the bot wants (~60).
  The steps are the same as before, in the same order, with the same scoring. The bot's tick (`BotSpreadTick`) does
  the steps in the frames after the call. Another bot's marking in between is undone for this bot's searches.
- Until the decision is done, the call returns a "hold" point. That is the bot's MoveTarget, or else the nearest
  navigation point it can walk to. The bot walks there and its scripts do not take the "nothing found" branch. When
  it reaches the point (a frame or a few later) the state code calls again, and that call gets the finished result.
  The result is kept for 0.5 s. A hold point is always a plain PathNode within four radii of the bot:
  - Holding at an InventorySpot made the state code wait there for a taken item.
  - Holding at a LiftExit left bots waiting for the lift for good.
  - Ending the walk early (taking its MoveTarget, or ending its MoveToward) left whole matches standing still.

  Without such a point the decision is made at once, as before.
- `FindPathToward` in the same decision (the hunt and roam branches after "nothing found") uses the marking made
  for it again. That needs the bot in Roaming, at the same place and within 0.25 s; before, every call marked again
  from the same place.
- `SURREAL_BOTSPREADLOG=1` logs each decision (start, done, delivered, how long).

Checked on the PC (`-DSURREAL_NOSSE`, `SURREAL_FIXEDSTEP=16.6667`, DM-Deck16][ with four bots, Fire at frame 200):

- Same choice: the steps, their order and the scoring are the old function's. With the immediate search run beside
  the spread one at each start (a debug build, the first 1,500 frames of one match) 37 of 37 decisions agreed, but
  all of them were "nothing" there; a chosen item was not compared side by side.
- Work in the longest single tick of an actor (`SURREAL_TICKSPIKE=0.3`; box sweeps, which the time follows):

  | | before (4 matches, 30,000-36,000 frames) | spread (8 matches, 15,000 frames) |
  |---|---|---|
  | most sweeps in one tick | 4,748-5,793 | 1,622-3,000 |
  | 99th percentile of the ticks over 0.3 ms | 3,371-3,808 | 714-1,282 |

  The longest ticks left are `FindPathToward`'s own marking (1 search, 60-75 walking tests). That happens when a
  Roaming bot hunts or roams without a fresh marking, and in the other states (Hunting, Attacking), which are not
  spread.
- Decisions delivered 0.02-0.22 s after they started, most within 0.09 s (2-5 frames at 60 per second). The work is
  per frame, so on the SS1 the same 2-5 frames are 0.3-0.7 s of game time.
- The bots still play. Per match of 15,000 frames:

  | | deaths | pickups taken (sampled) |
  |---|---|---|
  | before (9 matches) | 8-26 | 50-87 |
  | spread (8 matches) | 12-24 | 53-74 |

  - Spread: one bot stood still from frame 9,000 on in 2 of the 8 matches (Roaming).
  - Before: the same in 1 of 9 (seed 3), so standing still also happens before.
  - The player is not driven in these runs, so it dies once and stays dead.
- The pawn log also prints every pawn's MoveTarget, and the score of each player with the pickups taken
  (`score: <name> <score>/<deaths> ... pickups taken <n>`).

ARM binary: `~/ut-cpu-arm/out/surrealengine` (WSL), md5 7c6fa3b8e182aa8b6a5ced947da5a51d, linked `-no-pie -static-libstdc++
-shared-libgcc` (PINEDRA.md, "The d8 crash"; no static `_Unwind_VRS_Pop` in it, `libgcc_s.so.1` needed, at most
GCC_4.0.0 / GLIBC_2.27). Built from cf5b966053 plus all of this day's CPU changes (as committed in 8adfe0591a) and
these, not the other sessions' uncommitted work.

### Installed with the bot spread (2026-12-08)

59bf7a98 (HEAD's full tree: the CPU work, SURREAL_BOTSPREAD=96, the gamepad work, -shared-libgcc; surrealengine.prev =
7b9c6dea). DM-Deck16][ with four bots on the SS1, SURREAL_PROF=120: 7.1-8.6 fps, outside 18-26 ms, the longest single
tick 65-103 ms (7b9c6dea: 91-211 ms; the spread build with SURREAL_BOTSPREAD=0: 135-198 ms). Jess approved the
later decisions (0.3-0.7 s of game time on the SS1) for the smoother frames.


## A bot's reachable points used again for a moment (2026-12-09, `SURREAL_BOTREACHCACHE`)

Jess's second choice for the tick spikes. On the SS1 the spread build still had single bot ticks of 65-130 ms:
`FindPathToward`'s own marking in Hunting, Charging and the other states that are not spread.
`Packages/Engine/Actors/Pawn/UPawn_Path.cpp`, `UPawn.h`.

- `SURREAL_BOTREACHCACHE`: on in MiSTer builds, `0` as before. `1` means 250 ms; a value above 1 is the age in ms.
  `SURREAL_BOTREACHCACHE_DIST` sets the distance (8 units). `SURREAL_BOTREACHCACHELOG=1` logs each use.
- A bot's last full marking (`MarkReachableNavEndPoints`) is used again while it is under 0.25 s old and the bot
  is still in the same state:
  - From the very spot it was made at, its points are used as they are.
  - Within 8 units of that spot, the points it found unreachable are not tested again. All the others are
    tested fresh.
  - The age and the spot count from the full marking, so the window does not move along with the bot.
  - Only game time and places decide, so `SURREAL_FIXEDSTEP` runs repeat. The same seed run twice gave the same
    checksums.
- The spread decision (Roaming) uses the very-spot case only. Its marking keeps the unreachable points for the
  next one.
- How the limits were chosen. Every marking was logged in 4 matches (3,288 markings), and the cache was simulated
  over them:
  - At the very spot within 0.25 s: 12 % of markings would reuse it, and 0.3 % of those reuses would differ from
    a fresh marking.
  - Within 8 units and 0.25 s: 29 % would reuse it, and 6 % of those would differ. A walking bot moves about
    7 units a frame, which is why 4 units only reached 17 %.
- Tried first, then dropped: using all of the points as they are within 8 units.
  - One bot went back and forth in Charging for two minutes; the points one place found sent it back from the
    next.
  - The test: the same match, identical up to 50 s, then three ways from 50 s on.

    | from 50 s on | that bot's Charging ticks |
    |---|---|
    | cache kept on (8 units, all points) | 3,016 |
    | cache off | 177 |
    | the very spot only | 188 (the same game as cache off) |
    | unreachable points skipped within 8 units (the kept version) | 147 |

What the cache does not do: make a single tick smaller. A tick with a fresh marking costs what it did, and no
tick did two markings. It makes those ticks rarer.

On the PC, measured as before: `-DSURREAL_NOSSE`, `SURREAL_FIXEDSTEP=16.6667`, DM-Deck16][ with 4 bots, spread on,
8 matches of 15,000 frames, seeds 1-8. These are box-sweep counts, not times, because the PC was loaded:

| | spread only | spread + cache |
|---|---|---|
| most sweeps in one tick | 2,067-3,000 | 2,028-3,000 |
| 99th percentile of ticks over 0.3 ms | 714-1,282 | 673-1,019 |
| bot ticks of 700+ sweeps (8 matches) | 3,086 | 2,379 |
| bot ticks of 1,500+ sweeps | 198 | 126 |
| walking tests per marking | 58.5 | 31.3 |
| deaths per match | 12-24 | 11-24 |
| pickups taken (sampled) | 53-74 | 53-72 |
| matches with a bot standing still from frame 9,000 | 2 of 8 | 1 of 8 |

ARM binaries, neither tried on the SS1. Both are linked `-static-libstdc++ -shared-libgcc`, with no static
`_Unwind_VRS_Pop`, and need at most GLIBC_2.27 / GCC_4.0.0:

- Hybrid: `~/ut-cpu-arm/out-rc/surrealengine` (WSL), md5 07af17f57f0c16d4b1c104c85231f7f5 (pk3 beside it).
  Built by tools/build_mister.sh from the full working tree.
- Pinedra: `~/ut-pinedra-rc/arm/surrealengine`, md5 30c5f36c08587d70c48da4f8a90764c9. Built by
  build-tools/build_pinedra.sh arm. That script takes HEAD plus its own files, so a copy of it
  (`~/ut-cpu-host/build_pinedra_rc.sh`) added the two Pawn files to that list, with its own `OUT`.

**SS1 result (2026-12-09 18:24-18:36, utprof.sh, DM-Deck16][ practice match, 4 bots, binary 07af17f5):** cache off/on,
two pairs; the matches play out differently, so compare the bot share: `tick` in the playing part 29.6 -> 19.4 ms and
51.4 -> 39.4 ms a frame (about -25%), whole frames 136 -> 115 and 154 -> 141 ms. Installed in jfSW_UT (hybrid)
2026-12-09 18:34, `surrealengine.prev` kept (59bf7a98).

## A bot's marking made over frames (2026-12-09, `SURREAL_BOTSLICE`)

The third step against the bot tick spikes. With the spread and the cache, a single bot tick still cost 65-130 ms on
the SS1 whenever a marking (`MarkReachableNavEndPoints`, up to ~75 walking tests) was made in one tick.
`Packages/Engine/Actors/Pawn/UPawn_Path.cpp`, `UPawn.h`, `UPawn_Tick.cpp`; a counter in `Utils/FrameProfile.h` and
`Collision/TopLevel/CollisionSystem.cpp`.

- `SURREAL_BOTSLICE=<n>`: off by default (`0`, as before); `300` is the tested setting. It was on in MiSTer builds
  until the SS1 test below. `<n>` is the box sweeps a bot may spend on
  markings in one frame. A walking test is not split, so a frame can go over by one test (up to ~150 sweeps).
  Sweeps are counted (`SpikeProfile::Traces`, every trace and box sweep), not timed, so `SURREAL_FIXEDSTEP` runs
  repeat. The same seed run twice gave the same checksums.
- `FindPathToward` (Hunting, Charging, Roaming's own calls and the rest) no longer marks at once when it can avoid it.
  The bot gets a "hold" point, and the marking is made from that point in the bot's ticks while it walks there:
  - On its last route to the same goal: the point it is walking to, or the route's next one once it is there.
  - With no such route (a new goal, or the route is over 3 s old): the plain PathNode it walks to within four
    radii, or else the nearest one it can walk to (the Roaming spread's hold).
  - Only plain PathNodes, as with the spread. Without one, the bot marks at once, as before.
- When a route is given, a marking from its first point starts at once, because the bot asks again when it gets there.
- A call from near the marking's point (where the bot's MoveToward ends) gets the marking:
  - Not done yet: the bot gets the same point and waits there.
  - Done: the route search runs, and the route's first point is tested from where the bot really is (one walking
    test). If it fails, the point is left out and the search runs again (3 tries). With no points, or after 3
    tries, the bot marks at once.
- A goal that no point the marking could choose leads to (`BotSliceGoalOutOfReach`) gets "nothing" at once, without a
  marking. In DM-Deck16][ these are Roaming's calls toward the DefensePoints. This was the largest single source of
  heavy ticks, 1,229 of the 3,415 ticks of 600+ sweeps in 8 matches. The route search only ever looks at points
  that lead to the goal, so its answer does not depend on the marking; the result of the call is the same.
- A second call from the same spot in the same frame (the Hunting state asks twice) uses the same points.
- The Roaming spread's marking shares the frame's sweep budget.
- `SURREAL_BOTSLICELOG=1` logs each step. `SURREAL_BOTSLICECHECK=1` (tests) makes a fresh marking beside each
  delivered one and compares the routes; it also checks every out-of-reach answer. `SURREAL_BOTSLICE_NEAR=<radii>`
  (tests) sets the hold distance.
- New test hooks:
  - `SURREAL_TICKSPIKE_SWEEPS=<n>` prints the ticks with `<n>`+ sweeps. They are counted, so repeat runs print the
    same lines.
  - The pawn log prints each pawn's Charging ticks (`charging <n>`) and FindPathToward calls (`toward <calls>/<none>`).
  - The score line ends with the total sweeps (`traces <n>`).

Checked on the PC (`-DSURREAL_NOSSE`, `SURREAL_FIXEDSTEP=16.6667`, DM-Deck16][ with 4 bots, spread 96 and cache on,
8 matches of 15,000 frames, seeds 1-8, the same binary with `SURREAL_BOTSLICE=0` / `300` / `600`; bot ticks of 300+
sweeps, counted):

| | off (as installed) | 300 | 600 |
|---|---|---|---|
| most sweeps in one tick, per match | 2,028-3,000 | 1,811-3,045 | 1,474-2,389 |
| 99th percentile (bot ticks of 300+ sweeps) | 1,744 | 1,398 | 1,481 |
| 95th percentile | 1,308 | 961 | 1,031 |
| bot ticks of 600+ sweeps (8 matches) | 3,415 | 1,097 | 3,642 |
| bot ticks of 1,000+ sweeps | 844 | 443 | 499 |
| all sweeps (8 matches) | 12.8 M | 14.3 M | 15.2 M |
| deaths per match (sum) | 7-23 (125) | 2-19 (78) | 11-16 (109) |
| pickups taken (sampled mean) | 5.3-7.2 | 3.5-8.0 | 4.0-8.2 |
| Charging ticks: the most for one bot / all bots | 320-2,408 / 15,096 | 173-1,436 / 9,009 | 449-2,028 / 14,760 |
| matches with a bot standing still from frame 9,000 | 1 of 8 | 1 of 8 | 0 of 8 |
| FindPathToward calls that found nothing | 3,150 of 9,549 | 3,318 of 8,343 | 3,672 of 10,966 |

- What is left over 1,000 sweeps is mostly one of two cases:
  - `FindBestInventoryPathNow`: the full marking plus ~60 path searches in one tick. These come from Roaming when the
    spread finds no hold point, and from TacticalMove, RangedAttack and Retreating, which are not spread.
  - Hunting/Charging calls with no plain PathNode within four radii.

  So the most sweeps in one tick per match hardly moved. What fell is how often heavy ticks happen: ticks of 600+
  sweeps -68%, and the 95th/99th percentiles -26% / -20%. 600 a frame finishes markings sooner but cuts fewer
  ticks below 600.
- The ~60 path searches in a decision (`FindPathToEndPoint`) cost about as much time as the marking on the PC, and
  are not covered by this budget (the spread does them all in one frame). That is the next lever for the longest
  tick.
- The routes are the same. With `SURREAL_BOTSLICECHECK` (2 matches, 6,000 frames), 102 of 103 delivered markings gave
  the same first point as a fresh marking from where the bot stood. Most were "nothing" toward DefensePoints, and
  1 Hunting call differed. All 99 out-of-reach answers were right.
- Hold distance 8 radii instead of 4 was tried (8 matches). It gave the same 99th percentile, but in one match one
  bot spent 4,698 ticks in Charging and another stood still: a loop. So 4 it is.
- Behavior: no new bots standing still, and Charging ticks fell. Deaths per match are lower at 300 (sum 78 against
  125, within the per-match spread of the off runs but on the low side). Pickups are about the same. The bots now
  walk to a nearby point before some decisions. On the SS1 a marking of ~1,500 sweeps at 300 a frame takes ~5
  frames, 0.5-0.7 s of game time.
- On the SS1 (2026-12-09 21:00, utprof practice match on DM-Deck16][, 3 matches each, the same binary with
  `SURREAL_BOTSLICE=0` / `300`), there was no clear gain, so it is **off by default and not installed**:
  - Hybrid (40fce425), bot tick share per match: off 28.5 / 19.5 / 34.0 ms, on 44.5 / 14.9 / 25.5 ms. The worst
    tick: off 93.1 / 90.2 / 92.8 ms, on 181.2 / 93.7 / 85.9 ms. Whole frames: off 122 / 114 / 128 ms, on 140 / 109 / 120 ms.
  - Pinedra (c78533e2), frame: off 65.9 / 41.7 / 67.6 ms, on 69.9 / 66.9 / 43.5 ms. Where the camera is matters
    more here than the bots.
  - The installed binaries stay as they were: hybrid 07af17f5, Pinedra a593f482.
  - The next lever for the worst tick is still the ~60 path searches of a decision (above).

ARM binaries, both linked `-no-pie -static-libstdc++ -shared-libgcc`, with no static `_Unwind_VRS_Pop`. They need at
most GLIBC_2.27 / GCC_4.0.0. Both are built from HEAD (3f5766f3d2; no Unreal Tournament change since 5f86adae16) plus
this working tree's changes:

- Hybrid: `~/ut-cpu-arm/out-slice/surrealengine` (WSL), md5 40fce425747296bd00a1e38c1d679646, pk3 beside it (md5
  a5354df8...). Built in `~/ut-cpu-arm/build`, as tools/build_mister.sh configures, from a copy of the working tree.
- Pinedra: `~/ut-pinedra-rc/arm/surrealengine`, md5 c78533e22b60a22fb88176f499137658. Built by
  `~/ut-cpu-host/build_pinedra_slice.sh`, a copy of build-tools/build_pinedra.sh. It takes HEAD as a `git archive` made
  on Windows (no git through /mnt/c), and puts the seven changed files over it.
