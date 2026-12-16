# Unreal Tournament on the Pinedra GPU core

A second build of the port (`MISTER_PINEDRA`): SurrealEngine draws through Pinedra's OpenGL 1.x driver instead of
rasterizing on the ARM. The hybrid build (`./build.sh`, the software render device) is unchanged and stays the
default: nothing below is compiled unless `-DMISTER_PINEDRA=ON` is given.

Status (2026-12-07): built for the ARM (`~/ut-pinedra/arm/surrealengine`; needs only `libSDL2-2.0.so.0`,
`libGL.so.1`, glibc 2.27 and, since 2026-12-08, the MiSTer's `/lib/libgcc_s.so.1`) and for the PC. Checked on the PC with Mesa (llvmpipe, a 4.5 compatibility context
running the same GL 1.x calls) against the software device, same binary, `SURREAL_SHOT`:

- DM-Deck16][ at the start (a still view with the HUD text): mean difference 3.8 of 255, 1.6 % of pixels more than 32
  off; with `SURREAL_GL1_FILTER=nearest SURREAL_GL1_MIPMAPS=0` 2.9 and 0.9 %. What remains is texel filtering.
- A practice match with 4 bots (`SURREAL_EXEC="60:fire"`): world, lightmaps, bots, the first person weapon after
  `ClearZ`, the translucent HUD and the fonts drawn as by the software device; 30-37 GL draws a frame.
- The intro (CityIntro): sky, city, fog, the neon sign and the meshes look right (its camera runs on the clock, so
  frames of two runs don't match pixel for pixel).

Not run on the MiSTer yet, and not under qemu (the toolchain's sysroot has glibc 2.27; the runtime's SDL2 needs 2.29,
the MiSTer has 2.31). On the PC use `SDL_VIDEODRIVER=offscreen` with `SURREAL_MISTER_MODE=320x200`: SDL's offscreen
driver keeps the GL surface at the window's first size (320 x 200), so larger modes come out cropped there (not on
Pinedra, whose window size is the framebuffer's).

## Design

### What is where

| File | |
|---|---|
| `surrealengine/SurrealEngine/RenderDevice/OpenGL1/GL1RenderDevice.*` | the render device: state, batching, draw calls |
| `surrealengine/SurrealEngine/RenderDevice/OpenGL1/GL1Textures.*` | texture cache, lightmap and fog map atlases |
| `surrealengine/SurrealEngine/RenderDevice/OpenGL1/GL1Api.h` | GL headers, the GL 1.2+ entry points looked up at run time |
| `surrealengine/SurrealEngine/MiSTer/mister_port_pinedra.c` | `mister_port.h` without the hybrid library (replaces `mister_port.c` in this build) |
| `build-tools/build_pinedra.sh` | the WSL build: ARM binary for the MiSTer, or the same code for the PC |

Edits to existing files (all behind `MISTER_PINEDRA`): `surrealengine/CMakeLists.txt` (the option, its sources,
SDL2 shared + libGL), `RenderDevice/RenderDevice.cpp` (the factory returns the GL1 device for an OpenGL window),
`GameWindow.cpp` (an OpenGL window with 24-bit depth and 8-bit stencil, unless `SURREAL_RENDER=software`).

### How a frame is drawn (the software device's math, on the GPU)

| UE1 | GL 1.x |
|---|---|
| Base x lightmap (`DrawComplexSurface`) | unit 0 base texture `GL_MODULATE`; unit 1 lightmap `GL_COMBINE` MODULATE(PREVIOUS, TEXTURE), `GL_RGB_SCALE` 2 (the software device's light = texel x 2) |
| Fog map | second pass over opaque surfaces: fog map `GL_REPLACE`, blend `ONE, ONE_MINUS_SRC_ALPHA` (the map is premultiplied: fog.rgb + color x (1 - fog.a)), `glDepthFunc(GL_EQUAL)`, no depth write. Translucent surfaces get no fog map (the software device fogs them before their blend) |
| Mesh vertex light 0..4 (`DrawGouraudPolygon`) | vertex color = light / 2, `GL_COMBINE` MODULATE `RGB_SCALE` 2 (up to 2.0, as UE1's own GL renderer) |
| Mesh vertex fog (`PF_RenderFog`, opaque) | second pass, vertex color = fog (premultiplied), as the fog map |
| `PF_Masked` | P8 index 0 transparent (the software device's `ConvertMip`), `GL_ALPHA_TEST GEQUAL 0.5` (its alpha >= 128) |
| `PF_Translucent` | `ONE, ONE_MINUS_SRC_COLOR` (src + dst - src x dst), no depth write |
| `PF_Modulated` | `DST_COLOR, SRC_COLOR` (2 x src x dst) |
| `PF_Highlighted` | `ONE, ONE_MINUS_SRC_ALPHA` |
| `PF_SubpixelFont` | `glBlendColor(text color)`, `CONSTANT_COLOR, ONE_MINUS_SRC_COLOR`: exact |
| Tiles (HUD, fonts, menus) | window coordinates (an orthographic matrix), depth = the scene's depth at the tile's Z; tile color / 2 with `RGB_SCALE` 2 |
| `EndFlash` | a window-sized quad, `ONE, ONE_MINUS_SRC_ALPHA`, color (FlashFog, 1 - min(2 FlashScale, 1)) |
| `ClearZ` | no clear: the next segment of the frame draws into a nearer depth range (0.5..1, then 0.25..0.5, ...), which passes the depth test against everything before it as after a clear. A clear after drawing costs Pinedra about 2 ms; after 6 segments a real clear. `SURREAL_GL1_ZCLEAR=1` clears every time |
| Stencil (portals, mirrors) | not drawn, as in the software device and the GL4 device |
| Detail and macro textures | not drawn (the software device draws neither) |

Projection: the software device's own (x = CenterX + x / z x Scale), near plane at z = 1, no far plane; the modelview
is `WorldToView x ObjectToWorld`, so the driver transforms and clips on its own thread (core 1), not the game's.

### Textures

- Base textures: converted with the software device's `ConvertMip()` (P8 with palette and the masked rule, BGRA8,
  RGB8, R5G6B5, BC1-3) to BGRA bytes, UT's own mipmaps uploaded as GL levels (`GL_LINEAR_MIPMAP_NEAREST`; the
  filter set before the image, as Pinedra's upload path wants). Textures with S3TC mipmaps are drawn from their 8-bit
  ones (Pinedra has no S3TC), as the software device does. One texture per `CacheID` and masked variant; realtime
  textures (fire, water, scripted) uploaded again when `bRealtimeChanged`.
- Lightmaps and fog maps (`RGBA32_F`, any size): packed into 512 x 512 atlas pages (shelves, a one-texel border of
  repeated edges, so bilinear sampling matches the software device's clamped sample), updated in place with
  `glTexSubImage2D`: no NPOT padding by the driver, and world surfaces that share a base texture go into one draw
  whatever their lightmap page. Lightmaps up to 24 pages (24 MB), fog maps 8; a full atlas is emptied (after
  drawing what waits) and refilled. A map too large for a page gets a texture of its own.
- `PND_TEX16=1` halves the texture memory of mipmapped textures, if needed.

### Batching (the driver costs about 10 us a draw, 4 of them on the game thread)

- Opaque world surfaces and opaque mesh faces go into buckets, one per state (base texture, lightmap page, blend,
  masked); the fog passes into buckets of their own, drawn after. Their order doesn't matter (depth tested and
  written). The buckets go out before any other draw, at a scene change (`SetSceneNode` with another view or
  viewport), at `ClearZ` and at the end of the frame, so the order against translucent and 2D draws is the software
  device's.
- Everything else (translucent, modulated, tiles, fonts, lines) is drawn in order; consecutive draws of the same state
  are merged (a string of text is one draw).
- One interleaved array (position, color bytes, two texture coordinates; 32 bytes a vertex), `glDrawElements` with
  16-bit indices.

## Building

In WSL (no Docker; the toolchain of the current ARM build):

```sh
games/UnrealTournament/build-tools/build_pinedra.sh arm    # -> ~/ut-pinedra/arm/surrealengine
games/UnrealTournament/build-tools/build_pinedra.sh host   # -> ~/ut-pinedra/host/SurrealEngine (PC, Mesa)
```

The sources are HEAD's (`git archive`) with this build's files (listed in the script) laid over them from the
working tree. The ARM binary links the Pinedra runtime's `libSDL2-2.0.so.0` and `libGL.so.1` (a link stub; the
installed driver at run time) with `-Wl,--allow-shlib-undefined`, libstdc++ static and libgcc's unwinder shared
(`-shared-libgcc`: the MiSTer's `/lib/libgcc_s.so.1`; see the next section). No hybrid library: `MH_*` is not linked,
so nothing maps the hybrid core's memory (on Pinedra, framebuffer 0 and the control block).

## The d8 crash: two unwinders in one process

Found on the SS1 with gdb and fixed in both UT build scripts (`build-tools/build_pinedra.sh`,
`tools/build_mister.sh`) on 2026-12-08.

**Symptom.** `GL1RenderDevice::GL1RenderDevice()` keeps 0 in `d8` across `RenderDevice::RenderDevice()` (`vpush {d8}`,
`vmov.i32 d8, #0`, the call, `vstr d8, [r4, #0x50]` for `Window` and `Context`). After the call `d8` was
`0x8040201008040201`, so `EnsureContext()` believed there was a GL context and the first `glViewport` crashed in the
driver. Inside the call, `LauncherSettings`' constructor reads a settings file that doesn't exist: `File::read_all_text`
-> `Exception::Throw` -> caught in the constructor. None of the functions in between saves `d8`.

**Cause.** It isn't the throw, and it isn't NEON code in libgcc. `Exception::Throw` first calls glibc's `backtrace()`
(`CaptureStackFrames`), and glibc does that through `dlopen("libgcc_s.so.1")`, the MiSTer's own unwinder, however the
program was linked. That unwinder walks the whole stack. For each C++ frame it calls the frame's personality routine,
our static GCC 14 libstdc++'s `__gxx_personality_v0`, which pops the frame's saved registers with our static libgcc's
`_Unwind_VRS_Pop`. Newer libgcc (here GCC 14) has an extra word in the unwinder's register block (`pseudo_regs`, for
Arm pointer authentication), so its VFP save area moved from offset 72 to 80. When the walk reaches a frame that saved
VFP registers (`GL1RenderDevice`'s constructor: `pop {D8}` in its unwind entry), the static `_Unwind_VRS_Pop` stores
the live `d0-d15` at offset 80 of a block that the old libgcc_s laid out with them at 72. At the end, the old libgcc_s
puts back "the original registers" from offset 72, so every register gets the value of the one below it:
`d8 := d7`, `d9 := d8` ... `d15 := d14`. `d7` held `0x8040201008040201`, the bit mask that glibc's NEON `memchr` leaves
in `q3` (`d6/d7`) after the string work in `Exception::Throw`. So `backtrace()` returned with `d8-d15` shifted, and the
throw and the catch carried the shifted values along.

The offsets, from the code: GCC 14 (our static `restore_non_core_regs`) uses `add r0, r0, #80` before
`__gnu_Unwind_Restore_VFP_D` and `#216` for `d16-d31`. GCC 10's libgcc_s (Debian 11's, with glibc 2.31 like the
MiSTer's) uses `#72` and `#208`.

**Repro** (`~/d8fix` in WSL; qemu-user, with Debian 11's armhf glibc 2.31 and libgcc_s 10.2 standing in for the MiSTer's).
`d8probe_gxx.S` loads d8-d15 with patterns, saves them with `vpush {d8-d15}` under a C++ personality, and calls
`catcher()` (`try`/`catch`, core registers only), which calls `thrower()` (`memchr`, `backtrace()`, `throw`) in
`repro_bt.cpp`. `runrepro.sh <binary>` runs it under both runtimes.

| Link of the repro | glibc 2.31 + libgcc_s 10 | toolchain sysroot (libgcc_s 14) |
|---|---|---|
| `-static-libstdc++ -static-libgcc` | FAIL: `d8 = 8040201008040201`, `d9..d15` hold `d8..d14`'s patterns | PASS |
| the same with `-mfpu=vfpv3-d16` | FAIL, the same | PASS |
| the same without `backtrace()` | PASS | PASS |
| the probe frame with the compact personality (`pr0`) | PASS (libgcc_s uses its own `pr0`) | PASS |
| `-static-libstdc++ -shared-libgcc` | PASS | PASS |

The `-mfpu` the code is compiled with makes no difference; which libgcc gets linked does. libgcc's own code doesn't use
`d8-d15` (checked in `libgcc_eh.a`, `libgcc.a`, libsupc++ and both `libgcc_s.so.1`), and the throw itself keeps `d8`.
Under qemu with gdb, `d8` at `__cxa_throw` equals `d8` at `__cxa_begin_catch` for every throw during startup.

**Fix.** Link with `-shared-libgcc` (and `-static-libstdc++` as before). Then no libgcc_eh goes into the binary, and the
throw, the catch and glibc's `backtrace()` all use one unwinder, the MiSTer's `/lib/libgcc_s.so.1`. The binary needs
only symbols up to `GCC_4.0.0` from it (`GCC_3.0` to `GCC_3.5` for the unwinder, `GCC_3.4` `__ctzdi2`, `GCC_4.0.0` `__muldc3`), which every libgcc_s since GCC 4 has. `build_pinedra.sh` now
prints them, and it stops if a static `_Unwind_VRS_Pop` is linked in. Options that were rejected:

- A compile flag: no flag changes the layout.
- A rebuilt libgcc_eh: it would have to match whichever libgcc_s the MiSTer has.
- `--wrap=backtrace`: it needs code in every program, and it leaves the other places where glibc loads libgcc_s
  (`pthread_cancel`, `pthread_exit`, an exception that passes through a glibc frame).

Other ports built with `-static-libstdc++ -static-libgcc` are exposed only if they call `backtrace()` (or cancel
threads) outside a fatal signal handler. A signal handler is safe because the kernel restores the VFP registers on
return from the signal, and a fatal handler doesn't return at all. In 2026-12 only SurrealEngine does that (every
`Exception::Throw`); see `shared/Hybrid_MiSTer/README.md`.

## Running it on the MiSTer

Files (any folder, e.g. `/media/fat/games/dnk/SurrealEngine/pinedra/`):

- `surrealengine` (this build) and `SurrealEngine.pk3` next to it
- the Pinedra runtime's `lib/` from the SDK that matches the installed Pinedra core (`LD_LIBRARY_PATH`)
- the game data as for the hybrid build (the folder given on the command line)

With the Pinedra core loaded (`load_core` or the Pinedra Collection's `cores.d` hook while developing; check
`/tmp/CORENAME` first):

```sh
cd /media/fat/games/dnk/SurrealEngine/pinedra
LD_LIBRARY_PATH=$PWD/lib SURREAL_MISTER_MODE=640x480 PND_STATS=1 PND_HUD=1 SURREAL_PROF=120 \
  taskset 0x03 ./surrealengine "/media/fat/games/dnk/SurrealEngine/UnrealTournament" 2> /tmp/ut_pinedra.log
```

- `SURREAL_MISTER_MODE=640x480`: the window is the framebuffer; Pinedra starts at 640 x 480 (320 x 240 is not
  documented as supported). `PND_240P=1` for a 15 kHz CRT.
- `PND_STATS=1`: the driver's report at the end (draws, uploads, unsupported calls; `PND_STATS=N` every N frames).
  `PND_HUD=1` its FPS and CPU/GPU overlay. `SURREAL_PROF=<n>`: this device's line every n frames (`gl1:` draws,
  vertices, uploads, time in the device and in the swap, and the engine's parts).
- Threads: the driver runs its own thread on CPU1 (`PND_DRIVER_CORE`); the game's main thread does everything else
  (scripts, visibility, lightmap and fog map building, the device's batching). Keep the process on both cores
  (`taskset 0x03`, as the launcher does now) and leave the driver thread alone on CPU1 where possible: SDL's audio
  thread mixes the game's sound in its callback; try `PND_AUDIO_CORE=0` and `=1` and keep the faster.
- SIGTERM (the player loads another core) arrives as `SDL_QUIT` through the runtime's SDL; exit status 0 goes back
  to the menu.

Environment of this build:

| Variable | |
|---|---|
| `SURREAL_RENDER=software` | the software device (a bitmap through SDL's renderer), for comparisons |
| `SURREAL_GL1_VSYNC=0` | no vertical sync (default 1; `PND_VSYNC` overrides either) |
| `SURREAL_GL1_FILTER=nearest` | nearest texels, as the software device (default bilinear) |
| `SURREAL_GL1_MIPMAPS=0` | level 0 only (faster uploads, less memory, shimmering) |
| `SURREAL_GL1_ATLAS=0` | a texture per lightmap and fog map (the driver pads them) |
| `SURREAL_GL1_BATCH=0` | no buckets: every draw in order (consecutive equal states still merged) |
| `SURREAL_GL1_FOG=0` | no fog passes |
| `SURREAL_GL1_ZCLEAR=1` | `ClearZ` clears the depth buffer |
| `SURREAL_SHOT=<prefix>` | every `SURREAL_SHOT_EVERY`'th frame as a PPM (`glReadPixels`: slow, tests only) |

## Expected costs

### The ceiling, from the SS1

First profile of the hybrid build on the SS1 (2026-12-07; software device, 320 x 240, DM-Deck16][ practice match,
4 bots fighting, `SURREAL_PROF=120`): **150-175 ms a frame (5.7-6.9 fps)**:

| Part | ms | With this device |
|---|---|---|
| outside (UnrealScript, physics, AI) | 53-70 | unchanged |
| scene: visibility 23-25, lightmaps 6-7, fog maps 0.25 | ~50 | unchanged (lightmap conversion now also feeds sub-image uploads) |
| world draw | 28-29 | gone: vertex setup and bucketing only |
| mesh draw (meshes part 18-24 with the lighting) | 11-14 | gone: vertex setup only (the engine still lights the vertices) |
| tiles | 3.5-4 | gone: 4 vertices a tile |
| overlays ~10, postrender ~8.5 | partly | their draw calls go, their scripts stay |
| present | 2.5 | gone: the swap returns at once |

So the device can remove about 45 ms at most; the rest is the engine's CPU work on the game thread. **Expected:
roughly 105-130 ms a frame, 8-9.5 fps, at 320 x 240 or 640 x 480 alike.** Beyond that it is the game logic and
visibility, not drawing. The device is built to stay lean on the game thread: no per-frame queries (`glGetString`
only once at start, `glReadPixels` only for `SURREAL_SHOT`/screenshots), uploads cached by `CacheID`, a draw only per
state change.

### What the device costs (measured on the PC, Mesa; per frame)

| | Intro (CityIntro) | Botmatch (DM-Deck16][, 4 bots) |
|---|---|---|
| Engine draw calls | ~50-90 surfaces, ~20 tiles | 147 surfaces, 700-770 mesh polys, 46-60 tiles |
| GL draws issued | 9-13 | 35-36 |
| Vertices sent | 600-1,200 | 5,100-5,500 |
| Lightmap and fog map uploads | 36-56 maps a frame (the intro's camera moves through fog) | 0-3 maps (dynamic lights) |

On the MiSTer, from the SDK's figures (about 10 us a draw, 4 on the calling thread; under 1 us a further vertex):

- **Game thread (core 0):** 35 draws x 4 us = 0.15 ms, plus building 5,000 vertices (dot products for the texture
  coordinates, the fan indices, one hash lookup a surface): an estimated 1-3 ms. Uploads: a lightmap or fog map is
  converted from floats (as the software device did) and sent as a sub-image of its atlas page.
- **Driver thread (core 1):** 35 x 10 us = 0.35 ms of draws, 5,000 vertices x 0.5-1 us = 2.5-5 ms of transform and
  clipping. Plenty of room beside the game.
- **GPU:** a few thousand triangles, overdraw about 3, two texture stages: under 3 ms at 320 x 240, 5-10 ms at
  640 x 480, overlapped with the next frame. `ClearZ` costs nothing (depth segments, above).
- **Level load:** every texture converted from P8 on the ARM and uploaded with its mipmaps (Pinedra's long upload
  path): a one-time cost per level, to be measured (`PND_STATS`).
- **Memory:** the driver frees its CPU copies after upload (unless `PND_KEEP_TEXTURES=1`); the device keeps no
  converted copies (one scratch buffer). GPU texture heap (168 MB): the level's textures with mipmaps (RGBA8, a
  256 x 256 texture 350 KB; `PND_TEX16=1` halves it) plus at most 32 atlas pages (32 MB).

Measure on the SS1: `PND_STATS=60`, `PND_HUD=1`, `SURREAL_PROF=120` in a practice match and the intro; compare with
the table above.

## Open

- No OSD lines of the game (cheats, FPS counter, reset): `mister_port_pinedra.c` is still stubs.
- Jess's hand test with the real 8BitDo (the playtest below used a virtual one).
- Detail textures, macro textures, stencil portals/mirrors, gamma/brightness: not drawn (as the software device).
- Fog maps over translucent surfaces are left out.
- Upstream's "No AI Code Rule": this stays in the fork.

## On the SS1 (2026-12-08)

Pinedra Collection 20261207c (core 1.6.2). Build 1e395cf2 (HEAD 8adfe0591a's engine, with the tick and visibility
work, plus this device; `-shared-libgcc`, see "The d8 crash"). DM-Deck16][ with four bots at 640x480, `SURREAL_PROF=120`:

| | software device, hybrid core, 320x240 | GL1 device, Pinedra core, 640x480 |
|---|---|---|
| ms a frame (match) | 129-158 | 56-80 (Pinedra's 300-frame line: 72 ms, 13.8 fps) |
| the device (drawing) | 45-60 (world 29, meshes 10-20) | 7-11 (swap 0.02), 38-56 draws, 1,200-2,200 triangles |
| visibility | 20 | 20-22 |
| tick (scripts, physics, bots) | 18-63 | 14-37 (longest single tick 80-145 ms) |

The picture is right (lightmaps, the weapon, the HUD; `pinedra_shot.py`). The GPU needs 8.6 ms and the driver thread
3.9 ms a frame: the CPU side (tick, visibility, the meshes' setup) is now all of the frame time. Memory: 185 MB
resident. Started from `_Other/Unreal Tournament (Pinedra).mgl` through Pinedra Collection's `cores.d`
(`build-tools/pinedra_run.sh`, installed as `games/dnk/jfSW_UT/pinedra/run.sh` next to the binary and its pk3).

## The pad, L4/R4, rumble (2026-12-13)

The Pinedra build reads the pad through the hybrid library's Pinedra bridge (`shared/Hybrid_MiSTer/hps` at HEAD, built
with `-DMISTER_PINEDRA` into `libmh.a` by `build-tools/build_pinedra.sh`; CMake: `PINEDRA_MH_LIBRARY`,
`PINEDRA_MH_INCLUDE`). `MisterGamepad.cpp` (`build-tools/patch_pinedra_pad.py` made the edits):

- `MH_ReadInput`, players 1 and 2 merged (the run script sets `MISTER_HYBRID_PND_ANYPAD=1` for 3 to 6), in Pinedra
  Collection's J order mapped onto the port's slots R, L, B, A, X, Y, Select, Start; menus A = OK, B = Back; triggers
  (`MH_ReadTriggers`, or L2/R2 as fully pressed), stick clicks (`MH_ReadStickButtons`), L4/R4 (`MH_ReadPaddles`), the
  right stick (`MH_ReadRightStick` when Main passes none).
- The house layout: R / R2 fire, L2 / B alt-fire, A jump, L duck, X use item, Y next weapon, Select scores, Start menu,
  L3 walk toggle, **R3 `CenterView`** (was previous weapon), **L4 previous weapon, R4 next weapon** (UT has no saved
  games for a quick save / load).
- Rumble (`MH_Rumble`, scaled by the OSD's Rumble line): UT's scripts have none, so the player is watched each frame:
  a shot (the weapon's ammo went down) a short pulse, damage (health went down) a heavy one scaled by the damage.
  `MISTER_HYBRID_RUMBLELOG=1` logs each pulse.
- Main_MiSTer also sends keyboard keys for two pad buttons on this core (read by the runtime's SDL from the core,
  not from Linux: an evdev monitor saw nothing): R as Tab, Start as Enter. UT's Tab is `Type`: the console's typing
  line opened at the first R and then took every press, letting only the sticks through. Tab and Enter are unbound in
  this build. Found with `SURREAL_KEYLOG=1` (Engine.cpp: every press / release, whether the console took it, its state).
- Run script: `MISTER_HYBRID_PND_AUDIO=off` (the game's SDL sound plays), nice 0 (`SURREAL_PND_NICE`; -20 starved
  the SS1 with Ion Fury). Pad map for Main: `config/inputs/Unreal Tournament (Pinedra)_input_2dc8_6006_v3.map` (the
  d-pad on the hat, as Ion Fury's).

Playtest on the SS1 from `_Other/Unreal Tournament (Pinedra).mgl` with a virtual 8BitDo (`pad_8bitdo_test.py`),
DM-Deck16][ with four bots: R and R2 fire (Enforcer 30 to 23, a rumble pulse a shot), L2 alt-fire, L4 Impact Hammer,
R4 back to the Enforcer, R3 levels the view (looking at the ceiling before, level after: `pinedra_shot.py`), Start opens the menu, damage rumble (141/141 for a hit of
~7), the right stick looks, L3 walk toggle. Binary md5 6784fe45 (with the key log switch).

## Cheats, aim assist, the ladder crash, the clipper (2026-12-13, later)

- **New Game crashed** (Jess's hand test): `ObjectTravelInfo` carried a `class<>` travel property
  (`LadderInventory.CurrentLadder`) as an empty object of class Class, so `DeathMatchPlus.InitRatedGame` stopped
  with "GetMatchConfigType not found". Classes now travel by name. Test: `SURREAL_EXEC="150:!ladder
  Botpack.LadderDMGOTY DM-Tutorial.unr?Game=Botpack.TrainingDM"` (stops without the fix, reaches the tutorial with it).
- **Profile** (`PND_PROF`, Deck16 deathmatch, 52-60 ms a frame): all game thread. The visibility clipper was 19 % of
  it; its span buffer was a fixed 2048x1080. `SURREAL_CLIPRES` (the run script: the screen mode) brings it to 12 %.
  Next: `VisibleMesh::DrawLodMeshFace` (7 %), `LightActorTree::CollectLights` (6 %), the script VM, the traces.
- **Cheats**: Pinedra Collection's Cheats page through the bridge (`MISTER_HYBRID_BITMAP` in the run script):
  God mode, No clipping (Ghost / Walk), Give all (Loaded), Full health (199), Infinite ammo (AllAmmo).
  `SURREAL_CHEATTEST` or the bridge's `MISTER_HYBRID_PND_TESTPULSE` press them without the OSD; each showed in the
  player's state on the SS1. **The SS1's Pinedra core has no Cheats page yet** (Pinedra's own OSD string): the
  page needs our patched core (MiSTer_Tools `tools/pinedra_repatch`), which is not installed.
- **Aim assist**: UT's own auto aim does nothing with mouse look on. `SURREAL_PAD_AUTOAIM=<degrees>` (6) pulls the
  view toward an enemy in sight near the crosshair; `SURREAL_AIMLOG=1` names the target.
