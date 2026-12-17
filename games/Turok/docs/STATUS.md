# Turok core: status (2026-11-29, evening)

Scaffolded with `hybrid/new_core.sh Turok "Turok - Dinosaur Hunter"`. Game source: colbyshores/turok-port
(master, da8f3ae); the engine with the MiSTer work is in this repository as `turok/` (moved in from the fork WindyCityJess/turok-port on 2026-11-30; edit it here).

Done (PC, cross compiler only; nothing has run on a MiSTer yet):
- All 77 game files and 13 port files compile for ARMv7 hard-float (`tools/build_game_arm.sh`; the WSL
  crosstool-NG gcc 14 of this PC, no Docker).
- Renderer: `mister/gfx_soft.cpp`, a software rasterizer behind Fast3D's `GfxRenderingAPI`: the GL backend's
  fragment shader on the CPU (two-cycle colour combiner, fog, texture edge / threshold / noise alpha, grayscale,
  blur, decal offset, source-alpha and modulate blending, nearest / bilinear / three-point sampling, the N64 wrap
  modes), perspective-correct, 320x240. `mister/softtest.cpp` draws known triangles on the PC
  (`tools/build_mister.sh <tree> <out> host`): texture, shading, blending, fog, decal and perspective verified.
- Window manager: `mister/gfx_mister.cpp` over the hybrid SDL2 (the RGB565 window surface presented per field,
  SDL_MISTER_DIRECT; joystick, keyboard, mouse with gfx_sdl2.cpp's bindings; the pad's buttons found by name in
  MISTER_HYBRID_JN, so the game runs on any hybrid core).
- The whole game links for the MiSTer: `tools/build_mister.sh` -> `turok` (3.5 MB, glibc <= 2.27, the MiSTer has
  2.31) + `turok.sym` + `mh_message`. Builds: e0c4cc14 (19:40), 1a8ca143 (19:45, the MISTER_HYBRID_JN button lookup; staged in games/dnk/jfSW_TUROK).
- A test set on the jfSW core while the Turok core has no bitstream: `games/dnk/jfSW_TUROK/` (launcher with the
  ROM check on the purple screen, switches) and `dnk-Turok.mgl`. The ROM (baserom.us.v12.z64, USA v1.2) goes in
  the set folder; the launcher exports it as TUROK_ROM.

Not done:
- Run on the SS1: install the set (at MENU), the ROM, play; read logs/dnk/jfSW_TUROK/turok.log (the frame
  pacing and the rasterizer's triangle/pixel counts every 300 frames). Expect it slow at first: the shading is
  generic float code; the fast paths (fixed point, NEON, specialised combiners) come after the first measurement.
- Audio: upstream's build needs `turoksnd/abi/*.c` (the N64 libaudio of the leaked source), not in the
  repository. `port/src/audio_lib_stub.c` (silence) is linked. See NOTES.md on turoksnd/abi.
- OSD: `CONF_STR` of core/Turok.sv (cheats, HUD rows), logos, the launch script's GAME lines for the own core.
- FPGA core (`core/build_core.sh`) needs Quartus; not built here.

## 2026-11-30 morning: the rasterizer's second pass



- The game runs on its own core on the SS1 (the memset fix of 40835ea made it start).

- The pixel path is integer; rows are walked across the span only; the PC port's menu blur is off

  (TUROK_SOFT_BLUR=1); the common combiner shapes are coded directly; the perspective divide is done

  every 8 pixels; the draw calls of a frame are recorded and two threads rasterize them in stripes of

  8 rows, the second thread on CPU 1 (the hybrid library pins the game to CPU 0).

- Title screen (578 triangles, 270,000 shaded pixels a frame, 3.5 screens of overdraw): 4 fps at the

  start of the day, 10-12 fps now (gfx 80-100 ms a frame, present 1.6 ms, game logic nothing).

  Per-thread cost is still about 600 ns a pixel. The in-game overdraw is unknown until someone plays.

- Switches: TUROK_SOFT_STATS=1 (the per-frame line with the time split), TUROK_SOFT_THREADS=1,

  TUROK_SOFT_FAST=0 (the generic path), TUROK_SOFT_LOG=0 (no shader lines).

- Next: NEON for the pixel loop, or less work per pixel (the texture fetch and the eight clamp/shift

  conversions are the biggest remaining pieces); the OSD button names of the core; audio.

## 2026-11-30 evening: sound



- The build links the game's own libaudio when `port/src/turoksnd/abi` (or `turoksnd/abi`) is present in the

  tree; without it the stub links and the game is silent. Verified with the port's WAV dump on the SS1:

  the title music plays (peaks near full scale) after 17 s of silence through the logos.

- The library is user-supplied (the game's 1997 source archive), see NOTES.md. The audio thread costs

  about 4 percent of a CPU; the frame rate did not change.

## 2026-12-01: NEON spans

- The fast path's span is NEON now (`fast_span_neon_t` in `mister/gfx_soft.cpp`): colours as 8-bit lanes,
  the texel filtered on lanes (bilinear bit-exact to the scalar code, three-point within 1), the interpolants
  evaluated and converted in NEON lanes once per eight pixels, the edges 9.23 integers and the depth 2.30
  integers (the depth buffer too; the scalar paths convert). One instance per combiner kind, texture and
  fog (a template), never inlined: inlined into raster_triangle every per-pixel decision was a stack load.
  TUROK_SOFT_NEON=0 is the scalar fast path, to compare.
- Measured on the SS1 (gfx ms a frame, two threads): the Acclaim logo (554 triangles, 265,000 shaded
  pixels) 100 -> 68; the title screen (624 triangles, 180,000) 100 -> 87. The direct path is at about
  300 ns a pixel (78 ms of CPU for 265,000 pixels), down from 425.
- Where the time goes (TUROK_SOFT_STATS=1 prints the pixels and microseconds of the three paths): with
  the shading cut out entirely the loop still cost 170 ns a pixel, so the colour arithmetic was never the
  bulk. A calibration program on the SS1: the ARM runs at about 750 MHz on a dependent chain, sequential
  reads cost 1-2 ns, random reads over 1 MB 140-180 ns (the L2 is 512 KB). The NEON chain per pixel is
  latency-bound (in-order unit, 2-5 cycles an instruction, one pixel at a time).
- The title screen's other third: 16,000-25,000 pixels a frame of two-texture shaders on the generic
  path at 2 us a pixel (46 of 110 ms of CPU). In-game (the 13:49 diagnostic report): 578 triangles,
  270,000 shaded pixels, 3.5 screens of overdraw, all on the fast path, 10.7 fps.
- Next: two pixels per vector (lanes 0-3 and 4-7) to halve the chain cost; a direct path for the
  two-texture shaders; the in-game rendering artifacts (reported 2026-12-01, not yet seen here: a
  diagnostic report taken while they show, OSD "Save Diagnostic Report", would have the screenshot).

## 2026-12-04: span 2 and the benchmark

- `mister/softbench.cpp` + `tools/build_softbench.sh`: the rasterizer timed on the SS1 itself with a frame like the
  game's (the shaders of the in-game logs by id, two textures, 1204 triangles of 6-40 px, two screen quads), no game:
  `scp softbench_arm root@$SS1_HOST:/tmp/ && ssh ... /tmp/softbench_arm 8` at MENU with the lock. Switches:
  SOFTBENCH_SIZE (triangle scale), SOFTBENCH_FILTER, SOFTBENCH_TEXSIZE, TUROK_SOFT_THREADS/NEON/SPAN as the game.
- Found with it: the two-texture shaders of play (mix(in1, in2, tex1) with a = tex0 * in1; (tex0 + (tex1 - tex0) *
  in1) * in2; tex0 * in1 with a = tex1 * in1) were 40 percent of a frame's pixels on the generic path at 2 us each;
  the NEON span's block loop compiled to 626 instructions with 72 spills and 16 float compares; the per-path timers
  cost two clock_gettime (a system call here, 1.3 us) per triangle and thread.
- Span 2 (`span2_t`, the default; `TUROK_SOFT_SPAN=1` is the old one): the two-texture kinds direct
  (CK_MIX_IN_TEX1, CK_TEX_LERP_TEX1_X_IN2, AK_TEX1_SHADE; `classify_direct2`), 16-pixel blocks, the reciprocal in
  NEON, the row setup as one vector, one instance per combiner kind, fog, filter (nearest, bilinear, three-point),
  sampler (both axes power-of-two WRAP by masks, or general) and pixel loop (plain opaque, plain alpha-tested, or
  general with the flags), the edge test only near a span's ends, a triangle whose rows are all the other thread's
  leaves before its setup, the per-path timers only with TUROK_SOFT_PATHS=1. Benchmark frame 278 -> 131 ms, the
  picture the same to within 4/255. Tried and dropped: the rows' spans and edges stepped in integers (slower, a pixel
  off at some edges).
- Later the same evening: bilinear in span 2 (the port runs with FILTER_LINEAR, not the N64's three-point: the
  one-texture shaders had fallen back to the old span and the two-texture ones to the generic path), the sampler
  general again (MASK), the second texture's own filter (FILT1), the plain opaque loop two pixels at a time
  (`sample2x`, lanes 0..3 and 4..7, `neon_lerp8`), the block's pass mask (edges and depth) computed before the pixel
  loop, the texture's fields in locals. Benchmark frame 278 -> 125 ms. Title screen 43 -> 31 ms, the menu 58 -> 49 ms.
- The riddle solved by bisection (TUROK_SOFT_SKIP=1..8 in the benchmark, the stages removed one at a time): the
  shading of a pixel costs next to nothing (the whole pixel body removed: the same frame time); the cost is the
  WALK of the pixels that end up hidden or outside, ~100 ns each scalar, and behind it the depth buffer's reads from
  DRAM (300 KB of depth plus 300 KB of colour do not fit the 512 KB L2) and the per-block and per-row setup. The
  bench's SIZE=6 frame walks 19.4 M pixels to shade 450,000. Now: the depth test of a block of 16 in NEON (four
  compares, the results as bits, one crossing) and a hidden block skipped whole: big triangles 13 percent faster,
  small ones unchanged. Next: a coarse depth (one value per 16x8 block, kept on the writes) to skip hidden blocks
  without reading their depths, and the per-row setup (the lo/hi of a row through float compares, the span call's
  prologue of some thirty registers).
- Installed in both sets (games/dnk/Turok and jfSW_TUROK, .prev kept). The title screen: logo 64 ms a frame (465
  big triangles, 265,000 pixels: the per-pixel chain), title 43 ms. The in-play figure needs Jess (the diagnostic
  report, or the log's "[soft] frame" lines).
- 2026-12-05 00:10: the coarse depth (`zmax_buf`: per row and aligned block of 16, a value no pixel is behind; a
  block of a triangle whose nearest depth is behind it is skipped without reading its depths; exact again after a
  block written whole). Blocks on the grid of 16 now. Benchmark: big triangles 5 percent, small ones unchanged,
  the picture the same. The gain in play depends on the draw order; the title screen will tell little.
- 2026-12-05 00:30-02:00, IN PLAY at last: `TUROK_WARP=0` in the set's env (jfSW_TUROK: the menu entry's set) boots
  level 1 directly, so the frame can be measured standing at its start (the scratchpad's turok_inplay.sh). Level 1
  start, gfx ms a frame: the old span 176; span 2 157; + the small-triangle path (`span2_small_t`, bounding box within
  32, affine, one setup per triangle, `TUROK_SOFT_SMALL`) 133; + the RGBA16 texture import in NEON (patch_turok_mister.py,
  gfx_pc.cpp: 224 imports a frame were the game's hottest spot) 119-124. That is 5.7 -> 8.3 fps. The stats line now
  splits the frame (the game's own 4 ms, the interpreter 31-35, the rasterizer ~84); `TUROK_PCPROFILE=1` samples the
  program counter ("[pc]" lines, addr2line against turok.sym). Next: the rasterizer's per-triangle work done by both
  threads (draw_cmd/project/planes ~7 percent of samples), the interpreter's per-triangle gfx_sp_tri1, the two-texture
  lerp shader that dominates level 1, the present's RGB565 conversion in NEON.

- 2026-12-05 02:10: the interpreter's texture cache keyed by the content signature instead of the address (Turok
  streams textures through reused addresses: 224 imports a frame, now 0; patch_turok_mister.py, gfx_pc.cpp).
  Level-1 start 119 -> 114 ms a frame (8.8 fps); the interpreter 31 -> 24 ms. The setup split by skip points
  (in play, both threads): the record's replay with projection 10 ms, the planes +2.5, the fast-path arguments
  +5.7, the span choice and vectors +4, the rows and spans 61. Installed 38efddd2 in both sets.
- 02:40: runs of opaque draw calls sorted near to far (`TUROK_SOFT_SORT=1`): no change at the level-1 start (164,000
  shaded against 165,000), off by default. The remaining rasterizer time is the rows and spans themselves (61 ms of 85,
  ~100 ns a pixel walked, memory and branches), the setup 22, the interpreter 24, the game 4: 114 ms, 8.8 fps.
  Structural next steps for a fresh session: the triangle setup done once (not by both threads), a tiled split of the
  work instead of row stripes, the interpreter's per-triangle vertex path in NEON.
- 03:00: the stripe height as a switch (`TUROK_SOFT_STRIPE`, log2 rows; 3 = 8 rows, the default). At the level-1 start:
  16 rows 114 ms, 8 rows 114-115, 32 rows 118, 64 rows 117: a wider stripe spares the setup of a small triangle to
  one thread (fewer triangles counted, fewer pixels walked) but the two threads' loads drift apart and the frame is
  no shorter. So the duplicated setup is not the lever either; the rows and spans are (61 ms), and after them the
  interpreter (24 ms).
- 03:25: the small-triangle path's rows as a branch-free pass mask with only the set bits visited (the interpolants
  advanced by the gap): level-1 start 114 -> 111 ms (9.0 fps), the picture the same. Installed 223f47e3.
- 04:00: the big spans' blocks visited by set pairs only (as the small path's rows): no change at the level-1 start
  (111-112 ms); kept, the picture the same. Installed acceeaf3. The cheap levers are exhausted; what remains is in
  the list above.
- 2026-12-05 22:20: a triangle hidden behind the coarse depth skipped whole before its setup (`TUROK_SOFT_OCCLUDE`,
  on by default): its nearest vertex depth at or behind the coarse depth of every 16-pixel block of its box in the
  thread's rows. Level-1 start 115.3 -> 109.9 ms a frame (rasterizer 85.2 -> 79.6; 4,105 -> 3,212 triangles set
  up; shaded pixels the same, 165,382 / 165,368). Installed 7efd22e0 in both sets.
- 22:45: the interpreter's per-vertex float divisions (texture size and shift, colours and fog by 255) as
  multiplications by reciprocals made once per triangle (patch_turok_mister.py): interpreter 26.0 -> 25.0-25.3 ms,
  level-1 start 109.9 -> 109.0-109.2 ms. Installed 7e90c978 in both sets.
- 23:10: the sampler prints the top 64 buckets (gfx_mister.cpp). By function at the level-1 start: span2_t 35 %,
  draw_cmd 24 %, gfx_sp_tri1 17 % (its vertex emit loop), span2_small_t 8 %, gfx_run_dl 5 %, raster_triangle 4 %.
  Tried and dropped: gfx_sp_tri1's colour inputs resolved once per triangle into slots (interpreter 25 -> 27.6 ms,
  slower than the compiler's switch). Installed 0e65ddb4 (the sampler change only).
- 23:40: tried and dropped: the attributes projected only after the early-outs (positions first): 109.1-109.3 ms
  against 108.4-109.2, no gain. Back on 0e65ddb4.
- 00:00 (12-06): experiment, the colour traffic: every row's colour written into one row per thread
  (`TUROK_SOFT_XCOLOR`, not kept): 109.7 -> 108.3 ms. The colour buffer's memory traffic is ~1.5 ms, so a 16-bit
  colour buffer (to fit colour and depth in the L2) is not worth its rewrite; the spans' cost is compute and
  branches. Back on 0e65ddb4.
- 00:30: tried and dropped: span2_t's end-block edge test in NEON, folded into the depth mask (109.7-110.0 ms, no
  gain). Back on 0e65ddb4.
