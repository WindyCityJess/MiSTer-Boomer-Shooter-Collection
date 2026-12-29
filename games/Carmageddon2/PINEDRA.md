# Carmageddon II: Carpocalypse Now on the Pinedra GPU core

Status (2026-12-29, WindyCityJess): **a workable route exists and its first stage is done on the PC.** The game is
not on the MiSTer yet: nothing here has touched the SS1, and there is no Pinedra binary. What exists is a
verified starting point (an open decompilation that builds, runs on the PC up to the first race, and
cross-compiles for the MiSTer's CPU) and the plan from there.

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

## Files

| File | |
|---|---|
| `build-tools/build_c2.sh` | `deps`, `src`, `data`, `host`, `arm-check` (above); work folder `~/carma2-work` |
| `build-tools/run_host.sh` | runs the PC build under Xvfb, presses keys, takes screenshots |
| `build-tools/xkeys.py`, `build-tools/xwd2png.py` | key presses by XTest; Xvfb's framebuffer to PNG (no packages needed) |

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md).

This project was developed with the assistance of AI.
