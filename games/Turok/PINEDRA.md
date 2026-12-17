# Turok on the Pinedra GPU core

A second build of Turok for MiSTer that draws with the Pinedra GPU core (fixed-function OpenGL 1.4 on the MiSTer, two texture units, `GL_COMBINE`) instead of the software rasterizer. It is a separate build target. The hybrid build (`tools/build_mister.sh`, `mister/gfx_soft.cpp`, `mister/gfx_mister.cpp`) and its tree and binaries are untouched.

Status (2026-12-08): it runs on the SS1 and draws level 1 correctly, but CPU-bound at 8 fps (the first measurement is under "Speed"). The renderer's per-vertex work was rewritten for the ARM on 2026-12-08 (same output to the bit); it ran on the SS1 on 2026-12-08 (round 1, committed 0dfde9aed5). Round 2 ran slower in the game and was taken back out; round 3 (the distinct-vertex lookup as a switch, off by default) has not run there yet.

Earlier (2026-12-07): the ARM binary compiled and linked, and the renderer was checked on the PC against the software rasterizer, combiner by combiner (below).

## Files

| File | What |
|---|---|
| `mister/gfx_pinedra.cpp`, `.h` | the renderer: Fast3D's `GfxRenderingAPI` on GL 1.4 fixed function |
| `mister/gfx_pinedra_wm.cpp` | the window manager: SDL2 GL context (Pinedra's runtime SDL), game controller input, the crosshair, rumble and OSD hooks |
| `mister/patch_turok_pinedra.py` | wires both into a copy of the port tree (`GFX_USE_PINEDRA` in `turok_gfx.c` and `audio.c`) |
| `tools/build_pinedra.sh` | the build: copies the tree, patches it like the hybrid build plus the line above, and builds against the Pinedra runtime |
| `mister/pndtest.cpp`, `tools/pndtest_pc.ps1`, `tools/pndtest_compare.py` | the PC check: the renderer against `gfx_soft.cpp` |
| `mister/pndbench.cpp`, `tools/pndbench.sh` | the speed check: the renderer's CPU cost and a fingerprint of its GL stream, on the PC and the ARM (see "Speed") |
| `mister/f3dtest.cpp`, `tools/f3dtest.sh` | the Fast3D interpreter A/B-checked for both builds (Pinedra GL fingerprint, gfx_soft frame checksum) and timed under qemu (Round 5) |

## How it draws

- **Vertices**: Fast3D hands over clip-space vertices. They go into one interleaved array a frame (float x, y, z, w; byte RGBA; two texture coordinate pairs; a fog coordinate) with identity matrices. Consecutive Fast3D batches with the same GL state are joined into one `glDrawArrays` (`TUROK_PND_MERGE=0` turns that off). GL state calls go through a shadow, so only changes reach the driver.
- **Combiners: a planner, not a table.** For each vertex the N64 combiner (two cycles of `(a - b) * c + d`, RGB and alpha) is evaluated on the CPU with the texels set to 0 and 1. A combiner is multilinear in its texels, so this gives its exact polynomial `c00 + cX*X + cY*Y + cXY*X*Y` (X and Y are the texels of units 0 and 1). The coefficients are the texel-free parts: shade, primitive, environment, LOD fraction, already folded together. Each batch is classified (each coefficient zero, one, constant over the batch, gray, its sign). That class picks a cached plan, or the planner builds one: it tries the stage templates for that shape (REPLACE, MODULATE, ADD, SUBTRACT, ADD_SIGNED, INTERPOLATE, in stage 0, stage 1 or both) and fits the values each template needs into the primary color (one RGB and one alpha per vertex) and the two stage constants. A coefficient that is only an input copied (`texture * shade`: cX = shade) needs no evaluation at all: those plans are marked `[copies]` in the log and cost about 50 ns a vertex on the PC.
- **Fog**: the N64 blender's mix toward the fog color by the per-vertex factor. Options, best first: (1) a last INTERPOLATE stage (`mix(PREVIOUS, fog color, primary alpha)`, exact); (2) folded into the per-vertex colors on the CPU (exact at the vertices); (3) GL fog by fog coordinate (exact, but it takes the driver's slower exact path, `gl_fast.c` `fast_mode`). GL's eye-z fog would not match: the N64's factor is linear in z/w. `TUROK_PND_EXACT=1` prefers (3) over (2), and `TUROK_PND_FOGCOORD=0` never uses (3).
- **Other state**: decal (`ZMODE_DEC`) uses polygon offset -2, -2. The texture-edge cut-out uses an alpha test (> 0.19) with blending off. The alpha threshold uses an alpha test (>= 8/255). "Invisible" turns the color mask off. Blending is SRC_ALPHA / ONE_MINUS_SRC_ALPHA, or DST_COLOR / ZERO for modulate. Turok's degenerate scissor is ignored, as in the GL backend.
- **Textures**: Fast3D's RGBA32 goes to `GL_RGBA` with the non-mipmap filter set before `glTexImage2D` (the driver's one-pass upload). Fast3D's content-keyed texture cache keeps uploads near zero a frame. Clamp maps to CLAMP_TO_EDGE, mirror to MIRRORED_REPEAT.
- **Window**: SDL2 fullscreen 640x480 (`TUROK_PND_MODE=WxH`), swap interval 1 (`TUROK_PND_VSYNC`). For 15 kHz CRTs, set `PND_240P=1` and the driver shows the 640x480 window as 240p. Input is the hybrid build's scheme through `SDL_GameController` ("MiSTer gamepad"): the same bindings, Start + L3 / R3 for quick save / load, A / B as menu keys only in menus. Sound is the game's SDL audio through Pinedra's "mraudio". On `SDL_QUIT` the game exits with status 75 if the core went away (`pnd_gl_core_gone()`), otherwise 0.

### The combiners of the logs and their plans

These are all 24 shapes from the `[soft] shader` lines (titles, menus, attract mode, the level-1 shaders). Item codes: 1, 2, 3 are inputs, 8 is TEXEL0, 10 is TEXEL1, 13 is COMBINED. "Diff" is the mean (max) difference from `gfx_soft` in the PC check, out of 255, when inputs 2 and 3 are constant as in play.

| Combiner (c0 / a0 / c1 / a1, options) | Plan | Diff |
|---|---|---|
| `0,0,0,1` | primary color, no stage | 0.9 (1) |
| `0,0,0,1` alpha | primary color, no stage | 1.0 (2) |
| `0,0,0,1` fog | primary color; fog stage on unit 1 (white) | 0.9 (2) |
| `1,0,2,0` fog | in1·in2 per vertex; fog stage | 0.9 (2) |
| `1,0,2,0` / `0,0,0,1` alpha fog | in1·in2 per vertex, fog folded in (exact at the vertices) | 8.7 (24) |
| `1,0,2,0` / a1 `13,0,2,0` alpha fog | the same | 5.5 (14) |
| `8,0,1,0` fog | MODULATE(tex, shade); fog stage | 1.2 (3) |
| `8,0,1,0` / `8,0,1,0` alpha fog (also cut-out) | MODULATE for both; fog by fog coordinate (the primary alpha is taken) | 1.0 (2) |
| `8,0,1,0` / a1 `13,0,2,0` alpha fog | the same, alpha in1·in2 per vertex | 0.9 (2) |
| `8,0,1,0` / `0,0,0,1` alpha | MODULATE(tex, shade), alpha from the primary | 1.1 (3) |
| `8,0,1,0` / `10,0,1,0` alpha | RGB on unit 0, alpha MODULATE(tex1, shade) on unit 1 | 1.0 (3) |
| `0,0,0,8` fog (also with alpha, cut-out) | REPLACE(tex); fog stage | 1.2 (3) |
| `0,0,0,8` / `8,0,1,0` alpha | REPLACE(tex), alpha MODULATE | 1.1 (3) |
| `0,0,0,0` / `8,0,1,0` alpha fog | black + fog in the constant / primary; alpha MODULATE | 0.9 (2) |
| `1,2,8,2` / `8,0,1,0` alpha (also `1,0,8,0` alpha) | INTERPOLATE(in1, in2, tex): in1 primary, in2 constant | 0.9 (3) |
| `1,2,8,2` … c1 `13,0,3,0` alpha fog | INTERPOLATE(in1·in3, in2·in3, tex); fog by fog coordinate | 0.9 (3) |
| `1,2,10,2` / `8,0,1,0` alpha | alpha on unit 0 (tex0), RGB INTERPOLATE(in1, in2, tex1) on unit 1 | 0.9 (2) |
| `8,0,1,0` c1 `2,13,3,13` fog | INTERPOLATE(in1·(1-in3) + in2·in3, in2·in3, tex); fog stage | 1.0 (2) |
| `0,0,0,8` c1 `1,13,2,13` fog | INTERPOLATE(tex, in1, in2) by quotient (exact at the vertices); fog stage | 1.1 (3) |
| **`10,8,1,8` / c1 `13,0,2,0` fog** (level 1: `(tex0 + (tex1 - tex0)·in1)·in2`) | **APPROXIMATED**: one texture drawn for both (the one that weighs more; Turok's in1 is the LOD fraction, 0.7 to 1, so texture 1), MODULATE by shade; fog stage | 12.6 (65) in the test, where in1 runs 0.3 to 1 |

The level-1 shader needs three operations on two per-vertex colors (the blend factor and the shade), which two stages with one primary color cannot do. Exact alternatives would be a second pass with a multiply blend (doubles its vertex cost) or a gray shade. The approximation drops the blend between the two mip levels of the same texture.

What is not done: the N64 clamp to a tile smaller than the texture (the texture's own edge is used), noise dithering (plain blending), grayscale, blur, three-point filtering (bilinear), framebuffer effects (off in this port as on the PC).

Every new plan is logged once: `[pnd] shader <id> c0=… -> exact | exact at the vertices | exact, fog on the exact path | APPROX | FALLBACK rgb=<template> a=<template> fog=<stage|folded|fog coordinate> units=<unit 0><unit 1> P.rgb=… K0.rgb=… [copies | values on the CPU | combiner on the CPU]`. **APPROX and FALLBACK lines from play are what to send back.**

## Building

In WSL, with the cross toolchain in `~/ionfury/bin` and the runtime dev bundle (no Docker):

```sh
cd games/Turok
tools/build_pinedra.sh                       # tree ~/ionfury/third/turok-port -> ~/ionfury/third/turok-pinedra-build
PINEDRA_SDK=<unpacked SDK release> tools/build_pinedra.sh   # also copies core/, lib/, launcher.sh and a setup script into pkg/
PINEDRA_MH=1 TREE=~/ionfury/third/turok-pinedra-src-mh tools/build_pinedra.sh ~/ionfury/third/turok-port ~/ionfury/third/turok-pinedra-build-mh
                                             # with the hybrid library's Pinedra backend (see "Hybrid features")
```

Environment variables: `RUNTIME` (default `~/pinedra/runtime/pinedra-runtime-dev-0.5.74`), `GLINC` (Mesa `GL/gl.h`, `GL/glext.h`, `KHR/khrplatform.h`, default `~/pinedra/glinc`), `TREE` (where the copy of the port tree goes, default `~/ionfury/third/turok-pinedra-src`). The binary needs `libSDL2-2.0.so.0` and `libGL.so.1` from the runtime, glibc up to 2.27 (the MiSTer has 2.31), and libstdc++ linked in. Output: `turok` (stripped), `turok.sym` (for `addr2line`), and `pkg/Turok_PND/` (`turok`, `run.sh`, `launcher.txt`; with `PINEDRA_SDK` also `core/Turok_PND.rbf`, `lib/`, `launcher.sh` and `pkg/Scripts/turok_pnd_setup.sh`).

## Checking on the PC

`pwsh tools/pndtest_pc.ps1 [-Out <dir>]` builds `mister/pndtest.cpp` twice. One build uses `gfx_soft.cpp` in WSL (the reference). The other uses `gfx_pinedra.cpp` on Windows' own OpenGL, compiled with MSVC Build Tools and opengl32, so the PC's GL driver runs the same fixed-function calls. The script runs both and compares them cell by cell: frame A has inputs 2 and 3 constant, frame B has every input varying per vertex. `PNDTEST_BENCH=N` times the backend's repack, and `PNDTEST_TESS=n` cuts each quad into n x n quads. On this PC the repack of that test frame costs 0.05 us a vertex for large batches and about 0.1 us for 6-vertex ones. That figure is for its mostly `[copies]` plans; it said little about level 1 (see "Speed"). Frame B's differences come from per-vertex colors that two stages cannot hold at once: a value that varies but needs a constant takes the batch's average. In play, Fast3D's primitive and environment colors are constant per triangle, and a batch is split where they change.

## Speed (2026-12-08)

**The SS1's first run** (level 1 start, `TUROK_WARP=0`, the `PINEDRA_MH` build a1837621): `[pnd] frame 300: 268 draws from 268 batches (1 merged), 16401 vertices, 0 uploads, 10 fog-coordinate draws, 5 approximated batches, repack 78.4 ms; per frame: game 0.0 ms, gfx 137.7 ms (the game's own 8.2, Fast3D + GL calls 129.4), swap 0.3 ms`. Pinedra's counters for frames 600-899: 128 ms a frame, CPU 138.58 ms (the driver thread's 22.06), the core 11.59 ms, up to 279 state snapshots a frame; its overlay: CPU 86.3 ms, DRV 21.7, GPU 11.6. The GPU needs about 12 ms; the game's thread is the limit. The repack alone was 78 ms, ~4.8 us a vertex. The software rasterizer build takes 111 ms a frame at the same spot.

**Why a vertex cost so much.** The PC figure above (0.05-0.1 us) was `pndtest`'s frame, whose plans are mostly `[copies]`. Level 1's two-texture shader (`10,8,1,8 / 13,0,2,0`, the LOD fraction a vertex) needs the combiner on the CPU for every vertex. Profiled with `mister/pndbench.cpp`, a synthetic level-1 frame (268 batches, 17,211 vertices, the log's shaders), on the PC (callgrind) and as ARM code (qemu-arm's instruction trace, counted per function and line):
- the combiner evaluated item by item through tables, four texel corners a component (`coefs_rgb`): ~650 x86 / ~420 ARM instructions a vertex;
- the batch's properties component by component, a compare and branch each (`batch_props`): ~300 / ~260;
- the slot values through switches, `safe_div`'s compare a lane, the gather into `VtxWork`, `to_u8` with branches: ~300 / ~200.
In all ~900 ARM instructions a vertex, ~3,800 cycles at 4.8 us: on the Cortex-A9 every float compare (`vcmpe` + `vmrs`) stalls the pipeline, and the code was full of them. Not the cause: double precision, soft-float calls (none in the object), the compiler flags (`-O2 -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard`, unchanged; `-ffast-math` would change the numbers), the plan lookup (once a batch), the state shadow (once a draw).

**What changed** (`gfx_pinedra.cpp`, `draw_range` and what it calls): four-lane vectors (NEON on the MiSTer, SSE on the PC) reading Fast3D's floats where they lie, no gather:
- the combiner runs once a component with the four texel corners in the lanes; a 4 x 4 transpose and lane-wise subtractions give the coefficients of all components at once;
- the batch's minimums, maximums, gray and sum-to-one deviations in vector min / max / abs (the gray deviation of all four coefficients after a transpose); no compare a vertex;
- the primary color as a vector recipe; quotients as IEEE divisions on the lanes needed, their 0 / 0 test a lane mask checked once a triangle; the plain copies (`[copies]`) as one or two loads;
- `to_u8` of four lanes in NEON.
Every operation is the scalar code's IEEE single-precision operation in the same order (add, sub, mul, div, abs, min, max, select), so every value is the same to the bit; the sums that decide `t1_dominant` stay scalar, in their old order.

ARM instructions in the renderer for the synthetic frame: 15.4 million before, 7.8 million after (~900 -> ~450 a vertex), and the hot loops have no `vmrs` left, so the cycles should fall more than the count. On the PC (callgrind, `pndbench time 5`, the harness included): 174.8 million x86 instructions before, 69.1 million after (the renderer ~1,450 -> ~450 a vertex). Expect the repack well under half of 78 ms; the SS1 will tell (`TUROK_PND_STATS=1`).

**Checked identical:**
- `tools/pndbench.sh`: the stub libGL keeps the GL state and fingerprints everything that decides the picture (the state at each draw and clear, every vertex each draw reads, texture images). Old and new renderer: the same fingerprint, `95938dea89d382d5`, on the PC and on ARM (qemu-arm).
- `TUROK_PND_CHECK=1` runs the old scalar coefficients and batch class beside the new ones and logs any difference: none in the synthetic frame (PC, ARM) or in `pndtest`'s frames. It can run on the SS1 too (slower).
- `pndtest` on Windows' GL (MSVC): the old and new renderer's frames A and B byte for byte the same; against `gfx_soft.cpp` the per-cell figures of the table above, unchanged.

**The build for the SS1** (2026-12-08, as a1837621 was built: `PINEDRA_MH=1 TREE=~/ionfury/third/turok-pinedra-src-mh tools/build_pinedra.sh ~/ionfury/third/turok-port ~/ionfury/third/turok-pinedra-build-mh`): `turok` md5 `19b18342c2ba07f5379f9f641d501575` (also in `pkg/Turok_PND/`); the previous one is kept in `old_a1837621/`. Same libraries and glibc (2.27) as before. Ran on the SS1 2026-12-08 (round 2 below).

**Not done:** sorting opaque batches by texture. Fast3D's order decides which of two equal depths wins (`GL_LESS`), decals need their base drawn first, and Turok clears depth between display lists, so reordering cannot promise an identical picture. At ~4 us a draw on the game's thread, 268 draws are ~1 ms anyway.

**What is left** (in the order of size, estimates): the Fast3D interpreter, ~25 ms on the ARM in the hybrid build (`docs/STATUS.md`); the GL calls, whose per-vertex cost on the game's thread is unknown (the arrays are copied at `glDrawArrays`; `PND_STATS` will tell). To profile with real data: `TUROK_PND_DUMP=/tmp/pnd.bin[:frame]` captures one frame's batches in the game (default the 600th), and `pndbench time 50 /tmp/pnd.bin` / `pndbench hash /tmp/pnd.bin` replay it (on the PC, or `pndbench_arm` on the MiSTer for real ARM timings).

```sh
tools/pndbench.sh [out] [backend.cpp]                       # PC + ARM (static) builds against the stub GL
<out>/pndbench hash; qemu-arm-static <out>/pndbench_arm hash  # the fingerprint (must agree)
<out>/pndbench time 200                                     # ms a frame, us a vertex (the PC)
TUROK_PND_CHECK=1 <out>/pndbench hash 2>&1 | grep -c CHECK  # 0
```

### Round 2 (2026-12-08, after the SS1 run of 0dfde9aed5)

**Measured on the SS1** (level 1, the round-1 build 19b18342): Pinedra 56-65 ms a frame (was 92-128); `[pnd] frame` lines: repack 24.3 / 26.9 / 20.0 / 31.7 ms (was 78.4), "Fast3D + GL calls" 74.7 / 34.8 / 61.5 / 45.0 ms; the driver thread 14-16 ms, the GPU 8-10 ms, 210-280 draws a frame, up to 280-326 state snapshots a frame, 41 MB resident. The picture is right.

**Changed:**
- **Each distinct vertex of a batch computed once** (round 3: off by default, `TUROK_PND_DEDUP`). Fast3D writes a vertex once for every triangle that uses it. The renderer now finds the batch's distinct float records (a hash of the position, then the whole record compared). It computes the combiner, the properties and the PV of each distinct record once, then copies the PVs in the batch's order. Records equal to the bit give equal output, so GL gets the same vertices as before. The batch's sums are still taken over all vertices, in their order. A batch where a quotient is 0 / 0 still gets its per-triangle fix-up. The `[pnd] frame` line now shows `(N distinct vertices)`.
- **Fewer GL calls.** The active texture unit was switched every draw, even when nothing on the unit changed. Now it is switched only for a call that needs it, and the texture environment is skipped as a whole when it is unchanged. The synthetic frame went from 1,170 to 986 GL calls (256 draws).
- **The GL calls' time** of the draws (state + `glDrawArrays`) on the game's thread is now in the `[pnd] frame` line (`GL calls of the draws N ms`; `TUROK_PND_STATS=1`). Fast3D's own time is "Fast3D + GL calls" minus that.
- **`TUROK_PCPROFILE=1`** samples the game's thread every millisecond of CPU and prints with the stats line. The `[pc] game thread` line lists 128-byte buckets of `turok`'s text (`arm-linux-gnueabihf-addr2line -f -e turok.sym <addr>`). The `[pc] libraries` line lists samples inside libGL, libc and SDL by library and symbol (that is the GL calls' cost on the game's thread). Samples on other threads are only counted.
- **`TUROK_PND_INDEXED=1`** (a test, off by default): `glDrawElements` with 16-bit indices, each distinct vertex sent once. It is for the driver thread, whose ~14 ms is probably per vertex (transform and clipping). The triangles and every vertex value are the same; the stub's fingerprint is the same; Windows' GL driver draws pndtest's frames byte for byte the same. Pinedra's driver could not be checked here: compare a screenshot with it on and off at the same spot.
- **`TUROK_PND_DUMP=<base>:<n1>,<n2>,...`** captures several frames in one run (`<base>_<n>.bin`).

**Checked identical:** the fingerprint `95938dea89d382d5` on the PC and ARM, in array and indexed mode; `TUROK_PND_CHECK=1` 0 differences; pndtest on Windows' GL byte for byte the same as round 0 in both modes.

**Synthetic frame:** the renderer is ~5.6 million ARM instructions (was 7.8 after round 1, 15.4 before), and callgrind counts 46.3 million x86 instructions (was 69.1, 174.8). The strip meshes of the synthetic frame repeat each vertex about 3 times. Turok's real ratio will be in the `distinct vertices` count.

**Not changed:** the Fast3D interpreter (`gfx_pc.cpp`, shared with the hybrid build: untouched, so the hybrid build's output is unchanged). Without the ROM it cannot be run here, so it waits for `TUROK_PCPROFILE` data from the SS1. The state snapshots: consecutive batches differ in texture or combiner, and only reordering would join them (see above).

**The round-2 build** (built the same way): `turok` md5 `390e716c0ef96df30f06480973a527eb` (`~/ionfury/third/turok-pinedra-build-mh/`, also `pkg/Turok_PND/`; round 1 kept in `old_19b18342/`, a1837621 in `old_a1837621/`). `pndbench_arm` (static, the same renderer, stub GL): `~/ionfury/third/turok-pndbench-new/pndbench_arm`, md5 `af0f64f9765baf561e41c34cdd2765b9`.

**Capturing on the SS1** (in `Turok_PND/env.sh`, level 1, standing still as in the earlier tests):

```sh
export TUROK_WARP=0 TUROK_PND_STATS=1 PND_STATS=300
export TUROK_PND_DUMP=/tmp/pnd:600,900,1200     # -> /tmp/pnd_600.bin, pnd_900.bin, pnd_1200.bin (1-2 MB each)
export TUROK_PCPROFILE=1                         # [pc] lines every 300 frames
```

Then, with the game stopped, on the SS1: `/media/fat/Turok_PND/pndbench_arm time 50 /tmp/pnd_600.bin` (and for 900, 1200), plus `pndbench_arm hash /tmp/pnd_600.bin`. Send back the `.bin` files, the log (`[pnd] frame`, `[pc]`, `pinedra:` lines) and the pndbench lines. A second run with `TUROK_PND_INDEXED=1` added (and without the dump and profile) gives the indexed draws' frame time and driver-thread time.

### Round 3 (2026-12-08, after the SS1 run of round 2)

**Measured on the SS1** (round 2, 390e716c, level 1): slower than round 1, which went back in.
- Pinedra lines: 51.7 / 74.7 / 76.4 / 73.9 ms a frame, against round 1's 56.4-64.7.
- Repack: 43.3 / 24.7 / 31.5 ms, with 6,079 distinct of 16,527 vertices (2.7 uses each). The GL calls of the draws took 8-18 ms on the game's thread. The driver thread took 20 ms.
- With `TUROK_PCPROFILE=1`, out of ~11,000 game-thread samples: libc `memcmp` 481-521 (the distinct-vertex lookup), `syscall` 402-446, libc+0x17700 (memmove / memcpy) 343-398, `memcpy` 329-344.
- Top text buckets: `draw_range`, `coefs_vec_t<2>`, Fast3D's `gfx_sp_tri1` vertex emit (`gfx_pc.cpp` 2023-2095) and `load_work`.
- `pndbench_arm` on the real A9 with captured frames: pnd_600 19.5 ms a frame (repack 17.4 ms), pnd_900 21.9 ms (repack 19.3 ms).

**Changed:**
- **The distinct-vertex lookup is a switch.** `TUROK_PND_DEDUP=0` (the default in round 3; round 4: 1) computes every vertex, straight into the frame's array, as in round 1. `1` uses memcmp (round 2). `2` uses an inline 32-bit word compare, with no libc call. The GL-call reduction of round 2 stays in every mode.
  - On the synthetic frame under qemu, the renderer's ARM instructions are 0: 7.7 M, 1: 5.7 M, 2: 5.8 M. But the SS1 measured round 2 slower, so the default stays 0 until the A9 says otherwise.
  - `tools/pndbench_variants.sh <pndbench_arm> <captures...>` times all three modes on the real A9.
- **`TUROK_PCPROFILE=1` also prints `[pc] callers:`**: each library sample's symbol and its caller from the link register (a `turok` address, or library:symbol). This shows who calls `syscall`.
- `pndbench time` now also prints the vertices computed.

**The `syscall` samples:** `ITIMER_PROF` counts CPU time, so these are a thread working in `syscall()`, not one blocked in it. The runtime's link-stub libGL imports nothing; SDL2 imports `syscall`. SDL on Linux calls `syscall(SYS_gettid)` for `SDL_ThreadID`, which mutexes and the audio callback lock use. The installed Pinedra driver on the SS1 could not be inspected here. The `[pc] callers:` line will show whether it is SDL (audio, mutexes) or libGL (a wait for the driver thread, likelier now that that thread is at 14-20 ms).

**The round-3 build:** `turok` md5 `083af9f28418c2845dd467639906fcb8` (`~/ionfury/third/turok-pinedra-build-mh/`, round 2 kept in `old_390e716c/`). `pndbench_arm`: `~/ionfury/third/turok-pndbench-new/pndbench_arm`, md5 `03c74288c416c156386fa6a174e5cdaf`. Captured frames for the PC side go in `~/ionfury/third/turok-captures/` (WSL).

**Checked identical:**
- The fingerprint `95938dea89d382d5` in all six combinations (DEDUP 0 / 1 / 2 × array / indexed), on the PC and on ARM (qemu).
- `TUROK_PND_CHECK=1`: 0 differences.
- pndtest on Windows' GL: frames A and B byte for byte the same as round 0, in all six combinations.

### Round 4 (2026-12-08)

**Measured on the SS1** with `tools/pndbench_variants.sh` (the real A9; `pndbench_arm` 03c74288 on the frames captured in level 1):

| Capture | DEDUP 0 | DEDUP 1 (memcmp) | DEDUP 2 (word compare) |
|---|---|---|---|
| pnd_600 | 23.88 ms (repack 22.21, 16,575 computed) | 19.43 ms (17.70, 6,099 computed) | 20.41 ms (18.42) |
| pnd_900 | 24.12 ms (22.40) | 19.70 ms (17.54) | 25.05 ms (22.91) |

Fingerprints of 0 and 2 identical: 5d6cc10977bd183d (600) and d8c0c7c1395fabb1 (900). On its own, then, the memcmp lookup saves about 4.5 ms a frame. In the game, though, round 2 ran 74-76 ms a frame against round 1's 56-65 ms. So the cause is something else round 2 changed.

**Changed:**
- `TUROK_PND_DEDUP` defaults to 1.
- `TUROK_PND_GLSHADOW` switches round 2's GL-call reduction. 1 (the default) is round 2's. 0 issues round 1's exact call sequence (the unit made active for each enabled unit every draw, the texture environment compared field by field without the early exit).
- The GL timing of the draws already runs only with `TUROK_PND_STATS` (as the repack timing does). The capture and the profiler cost nothing unless their switches are set.

**Runs for the SS1** (level 1, `TUROK_WARP=0`, standing at the start, the same stats switches in each; report the `pinedra:` 300-frame lines and the `[pnd] frame` lines):

| Run | `env.sh` | What it is |
|---|---|---|
| 1 | `TUROK_PND_DEDUP=0 TUROK_PND_GLSHADOW=0` | round 1's renderer exactly |
| 2 | `TUROK_PND_DEDUP=1 TUROK_PND_GLSHADOW=0` | + the distinct-vertex lookup |
| 3 | `TUROK_PND_DEDUP=0 TUROK_PND_GLSHADOW=1` | + the GL-call reduction only |
| 4 | `TUROK_PND_DEDUP=1 TUROK_PND_GLSHADOW=1` | both (round 2, the default) |

Each with `export TUROK_WARP=0 TUROK_PND_STATS=1 PND_STATS=300`.

**The round-4 build:** `turok` md5 `cfa469ac08c82293759c40109a510818` (round 3 kept in `old_083af9f2/`); `pndbench_arm` md5 `1d2886e0c9bc326f81e18fd40b1a5e74`. Checked: in all four switch combinations, the synthetic frame's fingerprint is `95938dea89d382d5` and the captured frames' are the SS1's own (`5d6cc10977bd183d`, `d8c0c7c1395fabb1`), on the PC and on ARM. `TUROK_PND_CHECK=1` on the captures: 0 differences. GL calls a frame in the replay: pnd_600 2,098 with GLSHADOW 0 and 1,804 with 1; pnd_900 1,924 and 1,642.

### Round 5 (2026-12-09): the Fast3D interpreter

Round 4 (cfa469ac) was installed with `PND_CPU_MHZ=1000`. At level 1 it runs 59-63 ms a frame (74-79 at 800 MHz). The interpreter is now the largest cost ("Fast3D + GL calls" 35-75 ms on the A9).

**Changed in the interpreter** (`port/fast3d/gfx_pc.cpp`, shared by both builds; two new idempotent edits at the end of `mister/patch_turok_mister.py`, which both builds apply):
- **Each loaded vertex's floats are emitted once per run of triangle commands.** A G_TRI1 / G_TRI2 / G_TRI4 changes no state, and a vertex serves ~2.7 triangles. Its emitted floats (position, texture coordinates, fog, color inputs) are kept per loaded vertex and copied for the next triangles. The cache is valid until any other command runs: an epoch bumped by every command that is not a triangle command and by `gfx_sp_reset`. Rectangles and lines never use it. The culling's x / w and y / w are kept the same way.
- **The triangle's state work runs once per run of triangle commands:** the combiner lookup, the texture loop (tile sizes, clamp bits, an integer division per texture) and the shader's inputs. The next triangles of the run reuse the first one's results. Its GL state changes, texture imports and flushes still happen on the first triangle, as before.

The same code computes every float in the same order, so the output does not change. `mister/f3dtest.cpp` checks this.

**Changed in the renderer:** a demoted stage constant's average over the batch (an approximated plan) now uses the vector recipes instead of the scalar `load_work` + `slot_value`, the same numbers to the bit. That loop took ~15 percent of the renderer's ARM instructions on the captured pnd_600 frame (0.89 M of ~6 M).

**The check, `tools/f3dtest.sh <patched turok-port tree> <out>`** (`mister/f3dtest.cpp`, ARM static under qemu-arm, since display-list addresses are 32-bit words):
- It runs Turok-like display lists through `gfx_run`: the game's combiners (the two-texture LOD blend, texture × shade, cut-outs, prim/env mix, shade), fog, lighting, culling, G_TRI1 / G_TRI2 / G_TRI4, texture and fill rectangles, matrices, and a moving camera. That is 589 batches and 9,506 triangles over 3 frames.
- It fingerprints every call Fast3D makes into its renderer, plus, with the Pinedra renderer, pndbench's stub-GL fingerprint, and, with the software rasterizer (the hybrid build's), a checksum of each finished frame.

| Interpreter | Pinedra: interpreter / GL | Hybrid (gfx_soft): interpreter / frames |
|---|---|---|
| before (turok-port as built) | `cbd86f91d8951ba6` / `d7e1fecc3777e670` | `7509d7c89306f712` / `13568766c583a467` |
| after (round 5) | `cbd86f91d8951ba6` / `d7e1fecc3777e670` | `7509d7c89306f712` / `13568766c583a467` |

**ARM instructions** (qemu, the f3dtest scene, 3 frames):

| | Before | After |
|---|---|---|
| `gfx_sp_tri1` | 15.30 M | 10.90 M |
| `gfx_run_dl` | 4.40 M | 4.79 M (+ the epoch bump per command) |
| `memcpy` (the copied vertices) | — | 1.32 M |
| **total** | **19.70 M** | **17.01 M** |

So the interpreter does 14 percent less work on this scene. The real reuse (2.7) and the longer runs of G_TRI4 should give more. The renderer's fingerprints on the captured frames are unchanged (`5d6cc10977bd183d`, `d8c0c7c1395fabb1`).

**The round-5 builds:**
- Pinedra: `~/ionfury/third/turok-pinedra-build-mh/turok`, md5 `779e06eaf1c3793206416c16393d2882` (round 4 kept in `old_cfa469ac/`).
- Hybrid: `tools/build_mister.sh ~/ionfury/third/turok-port ~/ionfury/third/turok-build-r5`, `turok` md5 `34e58d4b7654cd8ac8b585fc0b8ef381`. `tools/check_build_idempotent.sh turok` says OK and rebuilt `~/ionfury/third/turok-build/turok` with the same md5; the earlier one is kept in `turok-build/backup_20261209/`.
- `pndbench_arm`: md5 `cec391de0aeb3c6bfb1f358c23961255`.

## On the MiSTer (Jess runs these)

The game needs the Pinedra core loaded and the driver of the same SDK release in `LD_LIBRARY_PATH`. `run.sh` uses `Turok_PND/lib/` if it holds `libGL.so.1`, otherwise `/media/fat/pinedra/lib` (Pinedra Collection's driver, for its core). It reads the ROM from `/media/fat/games/dnk/Turok` (`TUROK_DATA`), shares the saves there (`turok.pak`), and keeps its own settings in `turok_pnd.cfg`, first copied from `turok.cfg`. Test switches go into `Turok_PND/env.sh`, which `run.sh` sources.

Copy `pkg/Turok_PND/` to `/media/fat/Turok_PND/`. Then pick one of these routes:

1. **Pinedra Collection installed** (release 20261121 or later; no system files changed): add a line `Turok PND Dev|/media/fat/Turok_PND/run.sh` in a file in `/media/fat/pinedra/cores.d/`, then load the collection's core under that name (a `.mgl` with `<rbf>pinedra/config/Pinedra Collection</rbf>` and `<setname same_dir="1">Turok PND Dev</setname>`). `lib/` stays empty, and the collection's driver is used.
2. **An SDK release** (`core/` and `lib/` copied in with `PINEDRA_SDK`), started by hand at MENU: `echo "load_core /media/fat/Turok_PND/core/Turok_PND.rbf" > /dev/MiSTer_cmd`, then over ssh `/media/fat/Turok_PND/run.sh`. One program at a time on the GPU. To stop, kill it and load the menu.
3. **The full install**: `/media/fat/Scripts/turok_pnd_setup.sh` (from `pkg/Scripts/`). It writes a line into `/media/fat/linux/user-startup.sh`, a system file, so it needs Jess's OK. It starts the SDK's launcher and adds `_Other/Turok (Pinedra).mgl`. `--off` undoes it.

Logs: the program's stderr (route 2: the ssh session; route 3: `/tmp/pnd-launcher-*.log`).

Suggested `env.sh` for the first test:

```sh
export PND_HUD=1            # the driver's overlay: FPS, frame time, CPU and GPU time
export PND_STATS=300        # the driver's statistics every 300 frames: draws, uploads, unsupported calls, where the time went
export TUROK_PND_STATS=1    # the backend's line every 300 frames: draws, batches, merged, vertices, fog-coordinate draws, approximations, repack ms
export TUROK_WARP=0         # boot level 1 directly (compare with PERF.md: 111 ms a frame with the software rasterizer)
# export PND_240P=1         # 15 kHz CRT
# export PND_MSAA=0         # no multisampling (more fill rate)
# export PND_WAKE_KB=16     # cheaper draw calls for programs that work between draws (09-emulators.md)
# export TUROK_PND_EXACT=1  # fog by fog coordinate instead of per-vertex products
# export TUROK_PND_DUMP=/tmp/pnd:600,900   # capture frames 600 and 900 for tools/pndbench.sh ("Speed")
# export TUROK_PCPROFILE=1  # sample the game's thread: [pc] lines every 300 frames
# export TUROK_PND_INDEXED=1  # a test: indexed draws, each distinct vertex sent once
# export TUROK_PND_CHECK=1  # the old scalar combiner beside the new one, differences logged (slower)
# export TUROK_PND_MODE=640x480 TUROK_PND_VSYNC=1 TUROK_CROSSHAIR=1 TUROK_PND_LOG=1 TUROK_PND_MERGE=1 TUROK_PND_FOGCOORD=1
```

What to look at: the title screen and level 1 against the hybrid build's pictures. The `[pnd] shader … APPROX` and `FALLBACK` lines. The `[pnd] frame` line (draws a frame, repack ms). The driver's `PND_STATS` lines (unsupported calls must be 0). A crash writes its PC and LR into the log through `lib/segv_report.so`: `arm-linux-gnueabihf-addr2line -f -e turok.sym <pc>`.

## Hybrid features (OSD cheats, rumble, FPS counter, messages)

The standalone build has the game's own cheat menu, but no OSD cheat lines: Pinedra's OSD string has no room for them yet, `framework_design.md` §4.3. Rumble goes to SDL, which Pinedra's SDL ignores so far. The hooks for the hybrid library's Pinedra backend (`shared/Hybrid_MiSTer/hps/mister_pinedra.h`, written separately) are in `gfx_pinedra_wm.cpp` under `TUROK_PINEDRA_MH`. They cover `MH_Open` at start, `turok_rumble` → `MH_Rumble`, `turok_osd_cheats` → `MH_OSDStatus` / `MH_OSDTriggers`, and `MH_PndOverlay()` before each swap (followed by `gfx_pinedra_reset_state()`). `PINEDRA_MH=1 tools/build_pinedra.sh` links that library (`hps/*.c` with `-DMISTER_PINEDRA` and `pinedra/mister_pinedra_gl.c`). On 2026-12-07 it compiled and linked against the library as it then was. `run.sh` sets `MISTER_HYBRID_PND_AUDIO=off`: the game writes its own sound.

## Expected speed and open risks

- The design estimate for level 1 was the interpreter (24-35 ms), the game (4 ms), the repack and the driver's front end, for about 20-26 fps, against 9 fps with the software rasterizer (`render_design.md` §5.1). The SS1 measured 8 fps, with 78 ms of repack. See "Speed" for what was done about it and what is left.
- Draw calls: Fast3D flushes a batch at every state change, and only consecutive batches with the same GL state are joined (nothing is reordered). If `PND_STATS` shows many hundreds of draws a frame, sorting opaque batches by texture is the next lever.
- Mid-frame depth clears: Fast3D clears depth at each display list after the first in a frame. A clear after drawing costs about 2 ms (`02-the-gpu.md`).
- Fog by fog coordinate (translucent, shaded and fogged draws) takes the driver's exact path. Its cost is unknown: watch `fog-coordinate draws` and the frame time, and try `TUROK_PND_EXACT=0` / `TUROK_PND_FOGCOORD=0`.
- Not tried on hardware: the Pinedra GL context through the runtime's SDL, `GL_FOG_COORDINATE_SOURCE`, `GL_COMBINE` with a disabled unit 0 and an enabled unit 1 (the fog stage of untextured draws), `PND_240P`, the game controller mapping, and the 22050 Hz audio resampled by SDL to 48 kHz.
- The N64 tile clamp (a tile smaller than the uploaded texture) uses the texture edge, so a few texels may bleed on such tiles.

## On the SS1 (2026-12-08)

Pinedra Collection 20261207c (core 1.6.2), started by hand at MENU on the collection's core under a set name its
daemon does not know, `TUROK_WARP=0` (level 1 directly), Pinedra Collection's `lib/`; the pictures with
`/media/fat/pinedra/pinedra_shot.py - out.png` (MiSTer's own screenshot saves noise on this core). Level 1 is drawn
right: textures, fog, the HUD and the crosshair at 640x480.

| build | ms a frame (Pinedra's 300-frame lines) | repack | Fast3D + GL calls | driver thread | GPU |
|---|---|---|---|---|---|
| a1837621 (first) | 92-128 (7.8 fps) | 78.4 ms | 129 ms | 20-22 ms | 8-12 ms |
| 19b18342 (NEON repack, "Speed") | 56-65 (15.5-17.7 fps) | 20-32 ms | 35-75 ms | 14-16 ms | 8-10 ms |

The software rasterizer (hybrid core) takes 111 ms a frame at the same spot (PERF.md), so this build is about twice
as fast. What is left: the repack (about 25 ms), Fast3D's interpreter (shared with the hybrid build), and the driver's
own thread (about 14 ms, 210-280 draws). Memory: 41 MB resident. Installed as `/media/fat/Turok_PND/turok`
(`turok.prev` the first build); `_Other/Turok (Pinedra).mgl` starts it through
`/media/fat/pinedra/cores.d/boomer_shooter_collection.txt`.

### On the SS1, round 4 installed and the clock (2026-12-09)

Round 4 (cfa469ac, `TUROK_PND_DEDUP=1` and `TUROK_PND_GLSHADOW=1` by default) is installed; turok.prev is round 1.
In-game A/B at 800 MHz, the same spot, back to back: round 1 79-81 ms a frame, round 4 with the distinct-vertex lookup
75-76 ms, without it 80-87; the GL-call reduction alone makes no difference. (Round 2's first in-game number was
inflated by the GL-call timing of TUROK_PND_STATS: a clock read, a syscall, per draw.) Every build measured slower
than on 2026-12-08 afternoon (round 1 then 56-65 ms) for a reason outside the game, not found.

**The ARM's clock** (`PND_CPU_MHZ`, which Pinedra's driver applies to other programs' games; its Collection's own
"Processor clock" in all.cfg applies only to Collection's games): 5 minutes of level 1 each:
800 MHz 74-79 ms a frame; **1000 MHz 59-63 ms, stable**; 1200 MHz 36-42 ms but the game crashed after ~4 minutes
(SIGBUS in a worker thread) and Main_MiSTer died with it, the clock left at 1200 until set back by hand. run.sh now
sets `PND_CPU_MHZ=${PND_CPU_MHZ:-1000}`; the driver restores the clock when the game ends.

**SS1 result (2026-12-09 18:34-18:48, level 1 start via TUROK_WARP=0, two rounds each):** Pinedra round 4 (cfa469ac)
62.2 ms -> round 5 (779e06ea) 58.9 ms a frame; hybrid (195cc6db -> 34e58d4b) interpreter 23.9 -> 21.7 ms, gfx 105.9 -> 103.9 ms.
Installed 18:50: /media/fat/Turok_PND/turok and games/dnk/{Turok,jfSW_TUROK}/turok, `.prev` kept.

## Center View, L4/R4, the Cheats page (2026-12-13)

- R3 levels the view (`g_look_center`, `mister/patch_turok_centerview.py`); L4 is the quick save and R4 the quick
  load (`MH_ReadPaddles`); the stick clicks and a right stick the core did not pass on are read from Linux too.
  Tested on the SS1 with the virtual 8BitDo (`TUROK_PADLOG=1`).
- The run script maps Pinedra Collection's Cheats page onto `turok_osd_cheats()`'s bits (God mode, No clipping =
  fly mode, Infinite ammo, Give all, Next level) and asks for the page (`MISTER_HYBRID_PND_HIDE=1`). Tested with
  `MISTER_HYBRID_PND_TESTPULSE` (Next level warped). The page itself needs our patched Pinedra core, not installed.
- `config/inputs/Turok (Pinedra)_input_2dc8_6006_v3.map` on the SS1: a copy of Ion Fury's (the 8BitDo in D-input).
- Profile (`PND_PROF`, level 1, 50 ms a frame): game thread 78 % busy: `gfx_sp_tri1` 23 %, `draw_range` 14 %,
  `gfx_run_dl` 14 %; the driver thread 24 %.
