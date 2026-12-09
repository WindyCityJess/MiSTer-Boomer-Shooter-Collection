# Carmageddon on the Pinedra GPU core

A second build of the Dethrace port (`DETHRACE_MISTER_PINEDRA` with `BRENDER_GL1`): the game runs in its 3dfx mode
(`--opengl`, 640 x 480, the Voodoo patch's textures, fog and smoke) and BRender's OpenGL driver (`glrend`) draws through
Pinedra's OpenGL 1.4 driver instead of the ARM rasterizing every pixel. The hybrid build (the software renderer on
Danik's core) is unchanged and stays the default: nothing below is compiled unless the Pinedra options are given, and
glrend's own GL 3.1 shader path is still there for the PC.

Status (2026-12-09): runs on the SS1 (Pinedra Collection 1.6.2, driver 0.5.74) and on the PC (Mesa llvmpipe, a
compatibility context), Carmageddon and the Splat Pack, menus, intro flyover, races, HUD, pratcam.

## Design

### What is where

| File (under `dethrace/dethrace/`) | |
|---|---|
| `lib/BRender-v1.3.2/drivers/glrend/gl1rend.c` | the fixed-function path: state, draws, textures, the 2D overlay |
| `lib/BRender-v1.3.2/drivers/glrend/gl1.h` | GL 1.x headers in place of glad (`glGenerateMipmap` looked up at run time) |
| `src/harness/platforms/mister.c` | `DETHRACE_MISTER_PINEDRA`: the SDL2 OpenGL window, the swap, screenshots and checksums by `glReadPixels`, the pad on Pinedra's buttons, the game by `DETHRACE_PND_GAME` |
| `../build-tools/build_pinedra.sh` | the WSL build: ARM binary for the MiSTer, the same code for the PC, and the PC build with glrend's GL 3.1 path |
| `../build-tools/pinedra_run.sh` | the start script on the MiSTer (`games/dnk/Dethrace/pinedra/run.sh`) |

Edits to existing glrend files, all behind `#ifdef BRENDER_GL1` (`CMakeLists.txt`: the option, no glad, no shaders,
`libGL` linked): `drv.h`, `drv_ip.h`, `video.c` (no shaders), `devpmglf.c` (GL 1.3 at least, no vertex array objects),
`devpixmp.c` (the locked back buffer), `gstored.c` (no buffers: the prepared model's own arrays), `v1model.c` (the
draw), `renderer.c` (scene begin and end), `sbuffer.c`/`sbuffer.h` (textures uploaded when first drawn), `util.c`.
`src/harness/CMakeLists.txt`: the option `DETHRACE_MISTER_PINEDRA` (SDL2, `-DMISTER_PINEDRA` for the hybrid library,
`pinedra/mister_pinedra_gl.c`).

### The shader's work in fixed function

What `brender.vert.glsl` / `brender.frag.glsl` compute (their lights are switched off, `DEBUG_DISABLE_LIGHTS`), and how:

| Shader | GL 1.x |
|---|---|
| unlit: the texel | `GL_COMBINE` RGB = texture x primary, primary white |
| lit, not prelit: surface colour x texel x ka | primary = surface colour x ka (a constant) |
| lit, prelit: vertex colour x texel | primary = the model's vertex colours (`br_colour` as a `GL_BGRA` colour array, zero copy) |
| no colour map: the surface colour as the texel | no texture, the colour worked out on the CPU |
| colour key: black texels discarded | black converted with alpha 0, alpha test `GREATER 0` |
| alpha = the primitive's `alpha_val` | the texture environment's constant alpha (`GL_COMBINE_ALPHA` from `GL_CONSTANT`, x the texel's with the key) |
| blend modes standard / summed / premultiplied | `glBlendFunc` (`SRC_ALPHA, ONE_MINUS_SRC_ALPHA` / `SRC_ALPHA, ONE` / `ONE, ONE_MINUS_SRC_ALPHA`) |
| "3dfx" fog: 1 - exp(-(80 / fog_max) (z / yon)^2) | `GL_EXP2`, density sqrt(80 / fog_max) / yon, per vertex on Pinedra (`DETHRACE_GL1_FOG=linear`: fog_min to fog_max) |
| environment maps, per pixel (`atan`) | the same formula per vertex on the CPU, as BRender's software renderer does |
| map transform | the texture matrix (`(u, v, 0, 1)`: the translation in its fourth row) |
| clip planes in BRender's screen space | `glClipPlane` in eye space (the plane times the projection) |
| culling, depth test, depth write, depth function | as the GL3 path (no culling) |

Matrices: the GL3 path's projection (`VIDEOI_D3DtoGLProjection`) and `model_to_view` loaded as they are; the inverses
`StateGLUpdateModel()` computes for every group only for the few environment-mapped ones. State is cached in
`gl1rend.c` so that only changes reach the driver (about 10 us a call on Pinedra, 4 of them on the game thread).

Models are drawn from the prepared model's own arrays (`v11group`: positions, map coordinates, the faces' 16-bit
vertex numbers) with client-side vertex arrays and one `glDrawElements` a group: nothing is copied or uploaded when a
model is prepared, and `BrModelUpdate()` makes a new stored object as before.

Textures: 8-bit colour maps are converted with the palette when they are first drawn and when the palette changed
(as the GL3 path), RGBA with black as alpha 0, in one `glTexImage2D` with the filters set before it (Pinedra's
one-pass upload), mipmaps by `glGenerateMipmap` (`DETHRACE_GL1_MIPMAPS=0`: none). Filters follow the material
(`DETHRACE_GL1_FILTER=nearest|linear` overrides).

### The 2D overlay

In the 3dfx mode the game draws its 2D (HUD, pratcam, menus, text) into the locked back buffer, 565 with purple
where nothing is, and BRender's flush lays it over the 3D picture (the GL3 path: a full-screen texture every time).
The game flushes twice a frame in a race (before the pratcam, and at the swap). Here:

- the buffer is cut into tiles of 64 x 64, each a texture of its own; a tile is converted and defined anew (one
  `glTexImage2D`, the fast upload) only when its pixels changed since its texture was made, and drawn only when
  something is on it (a race: 12 tiles drawn, none defined, most frames);
- after a flush the buffer is purple again and read-only; the game's first write into a band of 64 rows faults, and
  the handler makes that band writable and notes it, so the next flush reads only the bands written
  (`DETHRACE_GL1_TRACK=0`: all of it). Reading the whole 640 x 480 buffer took the SS1 about 3 ms a flush; a fault for
  every page written cost more than that (about 100 pages a frame, 30 us each), one per band is cheap. The overlay
  now takes about 2.2 ms a flush on the SS1 (3.1 before): the pratcam and the instruments are written every frame,
  so 3 to 5 bands are read each time.

## Building

In WSL (no Docker; the collection's toolchain in `~/ionfury/bin`, the Pinedra runtime's dev bundle in `~/pinedra`):

```sh
games/Carmageddon/build-tools/build_pinedra.sh arm       # -> ~/dethrace-pinedra/arm/Dethrace (stripped), dethrace
games/Carmageddon/build-tools/build_pinedra.sh host      # -> ~/dethrace-pinedra/host/dethrace (PC, Mesa)
games/Carmageddon/build-tools/build_pinedra.sh host-gl3  # -> ~/dethrace-pinedra/host-gl3/dethrace (glrend's GL 3.1 path)
```

The sources are HEAD's (`git archive`) with this build's files (listed in the script) laid over them from the
working tree; the hybrid library is `shared/Hybrid_MiSTer`'s (HEAD), built with `-DMISTER_PINEDRA` (its Pinedra
bridge). The ARM binary links the runtime's `libSDL2-2.0.so.0` and `libGL.so.1` (a link stub; the installed driver at
run time) with `-Wl,--allow-shlib-undefined` and `-shared-libgcc` (`games/UnrealTournament/PINEDRA.md`, "The d8
crash"). NEEDED: librt, libSDL2-2.0, libGL, libdl, libm, libpthread, libgcc_s, libc; glibc 2.27 at most; libgcc_s
`GCC_3.5`. The script stops if a static unwinder is linked in or if the binary calls a GL function the Pinedra driver
doesn't export.

## Running it on the MiSTer

Installed (2026-12-09): `games/dnk/Dethrace/pinedra/Dethrace` and `run.sh` (`build-tools/pinedra_run.sh`), next to the
hybrid set, whose data, settings and saved games it uses (a USB drive's `games/dnk/Dethrace` first, as the hybrid
launcher). Started from `_Other/Carmageddon (Pinedra).mgl` through Pinedra Collection's `cores.d`
(`pinedra/cores.d/boomer_shooter_collection.txt`: `Carmageddon (Pinedra)|/media/fat/games/dnk/Dethrace/pinedra/run.sh`).
Tried that way on the SS1 (2026-12-09, no one at the pad): Pinedra's start animation, the intro, then the game's
menus on screen within 40 s; loading the menu core afterwards ended it (SIGTERM, the core gone) as it should.

By hand, with Pinedra Collection's core loaded under a set name its daemon doesn't know (`/tmp/CORENAME` was `MENU`
first):

```sh
cd /media/fat/games/dnk/Dethrace
LD_LIBRARY_PATH=/media/fat/pinedra/lib PND_CPU_MHZ=1000 DETHRACE_PND_GAME=CARMA \
  MISTER_HYBRID_JN="B,Y,A,X,L,Select,R,Start" nice -n -20 taskset 0x03 \
  env -u HOME -u XDG_DATA_HOME pinedra/Dethrace --dir $PWD --opengl
```

| Variable | |
|---|---|
| `DETHRACE_PND_GAME=SPLAT` | the Splat Pack (`SPLATPAK/`); Carmageddon without it (the library's game list isn't on Pinedra's screen) |
| `DETHRACE_PND_VSYNC=0` | swap without waiting for the screen (default 1; the game's own limiter is 60 fps) |
| `DETHRACE_PND_PADMAP=0` | the pad's bits as Pinedra's core names them (default: moved onto the Dethrace core's, below) |
| `DETHRACE_GL1_STATS=n` | a line every n flushes: draws, triangles, uploads, overlay tiles drawn and defined, the overlay's ms |
| `DETHRACE_GL1_DEBUG=n` | the first n different states drawn with (fog, lighting, colour, key, blend) |
| `DETHRACE_GL1_FOG=0` / `linear` | no fog / linear fog from the material's fog_min to fog_max |
| `DETHRACE_GL1_MIPMAPS=0`, `DETHRACE_GL1_FILTER=nearest` | level 0 only / nearest texels |
| `DETHRACE_GL1_TRACK=0` | read the whole locked buffer at every flush |
| `PND_HUD=1`, `PND_STATS=1`, `PND_CPU_MHZ` | Pinedra's driver (its `06-environment.md`); 1000 MHz in `run.sh`, never 1200 (not stable on the SS1) |

The hybrid library runs on its Pinedra bridge (`shared/Hybrid_MiSTer/docs/PINEDRA.md`): keyboard, mouse, both pads,
the triggers and rumble, sound through `/dev/MrAudio` (the game's own mixer, as on the hybrid core), its messages and
the FPS counter over the picture (`MH_PndOverlay()`). Pinedra Collection's core names its buttons A, B, X, Y, L, R,
Select, Start where the Dethrace core has Accelerate, Brake, Handbrake, Change View, Repair, Recover, Map, Pause;
`mister.c` moves each onto the Dethrace button that the Dethrace core's `jn` puts on the same pad button (B accelerate,
Y brake, A handbrake, X view, L repair, R map, Select recover, Start pause). The game's own OSD lines (volumes,
cheats, cutscenes) are not on Pinedra Collection's OSD: they read as their first entries (100 %, off, on).

## Testing

On the PC (WSL, `SDL_VIDEODRIVER=offscreen`): Danik's scripted benchmark race (`dethrace/bench/bench.txt`, fixed
33 ms steps, full detail) with `--opengl`, screenshots by `glReadPixels`:

- menus, the intro flyover, the grid with the opponents, the race and its HUD, the pratcam, and the Splat Pack's
  Mayan race (with a wreck and smoke) draw as the game should; the same frames, pixel for pixel, before and after
  each change to the overlay (tiles, the write tracking).
- glrend's GL 3.1 path on the same Mesa (`host-gl3`) is not a usable reference: its lit surfaces come out red. Its
  vertex shader adds `clear_colour` (`renderer->pixelmap->asBack.clearColour`) to lit colours, and that pixelmap is
  the screen, whose `asFront` fields share the union: the GL 1 path leaves it out (it is zero where it is meant).
  Compared with the software renderer (the hybrid build, 320 x 200) instead: the same scene, the 3dfx mode's own
  sky and fog.
- the hybrid build with these files (the options off) draws the benchmark race with the same frame checksums as HEAD.

On the SS1: the same benchmark race on Pinedra Collection's core under the set name `p_CarmaTest`, and the hybrid
build on its own core, each with `nice -n -20 taskset 0x03` (the hybrid launcher's), fixed steps, no sound.

## Measured on the SS1 (2026-12-09)

The benchmark race (`bench.txt`; in this data the car stays on the grid, so the 3D scene is the start's), 1,093
frames, ms a frame:

| | avg | median | p95 |
|---|---|---|---|
| hybrid build (installed e9191640, software renderer, 320 x 200) | 18.73 | 17.94 | 21.67 |
| Pinedra, first build (the overlay as one texture, `glTexSubImage2D`) | 31.11 | 30.37 | 34.75 |
| Pinedra, overlay in tiles | 19.14 | 18.94 | 21.26 |
| Pinedra, tiles, NEON scans | 17.17 | 16.98 | 18.66 |
| Pinedra, tiles, write tracking by band (committed build b0a3ac32) | 17.04 | 16.68 | 19.41 |

So on this scene the Pinedra build is about 9 % faster than the hybrid build, at four times the pixels (640 x 480
against 320 x 200) and with the 3dfx mode's filtering and fog. The hybrid build's time is mostly its pixel loops,
the Pinedra build's is all CPU work besides drawing: the GPU and the driver thread have room to spare.

Where the Pinedra build's frame goes (the sampling profiler, NEON-scan build): reading the locked buffer about 30 %
(before the band tracking), the driver on the game thread (draw calls, vertex copies) about 15 %, BRender's state
stack copies 4 %, the game itself (pedestrians, the 2D it draws at 640 x 480, BRender's scene walk) the rest. The
driver thread and the GPU have room: about 100 draws and 760 triangles a frame in this race.

## Open

- Not played by hand: the pad mapping, the triggers, rumble and sound on Pinedra want a test with a controller.
- The game's OSD options (volumes, cheats, cutscenes, the renderer) are not on Pinedra Collection's OSD.
- The hybrid library's game list (Carmageddon or the Splat Pack, when started from the core) isn't on Pinedra's
  screen: the menu entry names the game (`DETHRACE_PND_GAME`). One entry for Carmageddon so far.
- Fog is per vertex on Pinedra (its GPU interpolates the factor); large road triangles fog a little differently from
  the GL3 path's per-pixel fog.
- The 2D still costs a scan of the bands written each flush; the pratcam and the instruments are written every frame.

This build was developed with the assistance of AI.
