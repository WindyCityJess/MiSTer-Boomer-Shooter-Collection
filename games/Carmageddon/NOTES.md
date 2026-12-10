# Carmageddon on the SS1: making races faster

Notes of the work on ItsDanik's Dethrace hybrid port (2026-12-08). The source is in `dethrace/` (a copy of
[ItsDanik/Dethrace_MiSTer](https://github.com/ItsDanik/Dethrace_MiSTer) with its submodules expanded, origin and
commits in [ATTRIBUTION.md](../../ATTRIBUTION.md)); the scripts written here are in `build-tools/`. Game data is never in
the repository: the PC runs used a copy of the SS1's set in WSL (`~/dethrace-data`).

## What the game waits for

- **The cap is the harness's frame limiter, 60 fps by the wall clock** (`limit_fps()` in
  `src/harness/platforms/mister.c`, `harness_game_config.fps`, default 60; `--fps=N` on the command line or
  `FPSLimit` in `[General]` of `dethrace.ini`, 0 = off). It is not tied to the core's fields (15.625 kHz, 59.6 fields
  a second). Only the OSD's *Lock to 30 FPS* waits for fields (`wait_two_fields()`).
- **"at most 0.0 ms into a field"** in the pacing report (`MISTER_HYBRID_PACE=1`) is not a cap: the library only
  measures how late a frame is against a field the game has looked at (`MH_WaitFrame()` / `MH_FieldCounter()`), and
  this game reads the field counter only with *Lock to 30 FPS* on. So the number is always 0.
- **The title scene** runs at 47.5 fps on the SS1 (the log: 95 frames every 2 s, worst 22.7 ms): its frames take
  about 21 ms to draw, so about a quarter of them stay up for two fields ("later 77-82" of 300). That is drawing time,
  not a limit.
- So the target is a steady 60: a race frame has to be done in 16.7 ms. Measured on the SS1 (Jess): Carmageddon 49-55
  fps in a race (18-20 ms), the Splat Pack 38-40 (25-26 ms).
- Side note, not changed: at 60.0 fps against 59.6 fields, a game that is fast enough still drops a frame about every
  2.5 s (a frame "in the same field"). Pacing by the field counter would fix that; it changes timing, not pictures.

## Where the time goes

Profiled on the PC: the host build (`./build_host.sh`, the same C paths as the ARM build: the platform has no ARM-only
code besides the profiler) playing Danik's scripted benchmark race `bench/bench.txt` (Carmageddon's first race from
the menus, 33 ms of game time per frame, full detail, the same frames every run), measured from the race's start to
its end (the script's `prof_on` / `prof_off`), with callgrind and the CPU's instruction counter.

Carmageddon (8.45 G instructions for the race, Danik's code):

| | share (about) |
|---|---|
| perspective textured triangles, ZPT (`zpt_trapezium`, Danik's rewrite) | 49% |
| triangle setup (`SETUP_FLOAT*`, `TriangleSetup_*`) | 10% |
| affine textured ZT / lit ZTI (`FastDraw_*`) | 13% |
| original perspective lit ZPTI, arbitrary width ZT (`zb8awtm`) | 8% |
| fog pass, depth clear | 5% |
| geometry, clipping, the rest of the game | 15% |

The Splat Pack's race (the same script, Mayan level) is 18.94 G instructions, more than twice as much, and **40% of it
is one thing: blended perspective textured triangles (ZPTB)**, still drawn by the transliterated x86 loops
(`TrapeziumRender_ZPT_I8_D16` with `eBlend_yes`): every interpolant a global in memory, about twice the cost of
the same loop rewritten. That is why the Splat Pack is so much slower than Carmageddon.

Most of the frame is pixel loops (Carmageddon about 75%), on CPU0 only; CPU1 runs the audio mixer, the frame copy to
the core (0.7 ms) and Main_MiSTer, and is idle most of the time.

## What changed

All of it gives the same pictures and the same game as before: checked with a checksum of every frame
(`DETHRACE_MISTER_FRAMECRC=1`) over the whole fixed-step benchmark race, on the PC and for the ARM builds under
qemu-arm (below).

1. **ZPTB rewritten** (`drivers/pentprim/fastprim.c`, `FastTrapezium_ZPTB_I8_D16`; `fti8pizp.c`): Danik's exact ZPT
   trapezium with a blend variant (the texel through the blend table with the pixel under it, depth tested, not
   written). Checked against the original with Danik's `PENTPRIM_VERIFY=1` (every call drawn by both, colour, depth
   and rasteriser state compared): no mismatch in the whole Splat Pack race. The original stays behind
   `PENTPRIM_REFERENCE=1` and the OSD's *Original* renderer.
2. **A render thread on CPU1** (`drivers/pentprim/fpgarast.c`, `PENTPRIM_FPGA=3` / `FpgaRast_StartThread()`).
   Danik's FPGA rasteriser work (paused) left a complete command stream for the triangles (`fpgarast.h`) and a
   software model of the hardware that draws pixel for pixel what the Optimized renderer draws, plus every place
   where the game touches the buffers itself marked (`FpgaRast_Sync`). The render thread uses that:
   - the game thread sets up each triangle as before and queues its command; **both CPUs draw every command, each its
     own rows**: of every 32 rows of the colour buffer the worker on CPU1 draws those in its pattern, CPU0 the others.
     A pixel is drawn by one thread only and in the order of the commands, so the picture is the one a single thread
     draws. With the rows interleaved both have a share of every triangle, so neither runs far ahead.
   - The share adapts (only while the worker has nothing queued, so it never changes who draws a pixel in flight):
     fewer rows for the worker when the game thread had to wait for it, more when the worker ran out of work.
   - The model draws straight into the game's buffers (no copies). Every place that syncs for the FPGA waits for the
     worker instead; a different pair of colour and depth buffers waits too. Textures are read in place (the game
     changes them between frames, when the worker is idle).
   - The model was made fast enough for this: the perspective texel by an error term instead of two 64 bit
     divisions per pixel (a library call on the Cortex-A9), spans specialized by direction, lighting and blend, the
     fog pass 8 pixels at a time, fills by halfwords, the depth clear in the command stream.
   - ZPTB is drawn by the thread as well (one more flag in the command, `FR_PTRI_BL`; not in the hardware).
   - **Off by default since the SS1 measurement below (it made races slower there)**: opt-in with
     `DETHRACE_MISTER_RENDER_THREAD=1`, then on for the Optimized renderer (on CPU1 when the process may use it, the
     launcher's `taskset 0x03`), off for the Fast and Original renderers (the OSD switches it between frames). The
     thread runs at nice 0 next to Main_MiSTer (`DETHRACE_MISTER_RENDER_NICE`), not the game's -20: Main_MiSTer
     passes the controllers to the core.
3. **The build**: the same CMake options as Danik's `build.sh` (RelWithDebInfo `-O2 -g`, `-mcpu=cortex-a9 -mfpu=neon
   -mfloat-abi=hard`, sound on, network off), in WSL without Docker with the collection's toolchain (gcc 14, glibc
   2.27 sysroot: the binary needs GLIBC_2.27 at most; Danik's needs 2.29), `-static-libgcc`, and profile guided like
   Danik's releases, trained under qemu-arm with the benchmark race of both games on one CPU (`build-tools/build_arm_pgo.sh`; the game ends
   with `_exit()`, so the training build dumps its counts itself, `-DDETHRACE_GCOV_DUMP` in `mister_at_exit()`).
   `dethrace/tools/build_mister_wsl.sh` is the plain build.

The build to install (2026-12-08, render thread off by default, trained with it off): `~/dethrace-mister/build/mister-pgo/Dethrace`
in WSL, MD5 e9191640d7f28869e156dc712924353e (the one measured on the SS1 below was 264e97ea, thread on by default)
(stripped; NEEDED librt, libdl, libm, libpthread, libc; GLIBC_2.27). It replaces `Dethrace` in
`/media/fat/games/dnk/Dethrace/` and nothing else: the launcher, `mh_message` and the core stay Danik's (the launch
contract is unchanged: same name, same arguments, same exit codes, same environment).

Not done: NEON for the perspective span (its texel steps depend on the pixel before; the error terms keep it exact),
the 64 bit error terms of the model as 32 bit ones where they fit (cheaper on the Cortex-A9, an x86 instruction
count does not show it), pipelining frames (the game would draw frame N+1 while CPU1 finishes N: changes timing).

## Numbers on the PC

Instructions for the benchmark race (x86, the CPU's counter; wall clock times on this PC mean little, other jobs run
next to it). "Two threads" is the game thread's own instructions plus the time it waits for the worker, from
`PENTPRIM_SIM=1`: the worker's share is drawn on the same thread and timed on its own clock, so the count shows how
the two CPUs would share the work, independent of what else runs.

| | Danik (20261028 code) | one thread now | two threads (critical path) | worker busy |
|---|---|---|---|---|
| Carmageddon | 8,450 M | 8,450 M | 6,690 M (x1.26) | 4,260 M |
| Splat Pack | 18,940 M | 14,990 M (x1.26) | 11,460 M (x1.65) | 7,440 M |

That estimate did not hold on the SS1 for the two threads (below): x86 instructions are not Cortex-A9 cycles, and the
second CPU shares the L2 cache and the DDR3 with the first, and CPU1 with Main_MiSTer.

## Numbers on the SS1

`build-tools/ss1_race_bench.sh`, the fixed-step benchmark race (ms per frame, full detail, 33 ms of game time per
frame, so heavier than a race at the player's settings), build 264e97ea (2026-12-08). The picture checksums matched
Danik's in every run.

| | Carmageddon avg (p95) | Splat Pack avg (p95) |
|---|---|---|
| Danik's 20261028 release | 25.65 ms (29.2) | 36.04 ms (46.8) |
| this build, render thread on | 30.42 ms (40.0) | 39.39 ms (57.0) |
| this build, `DETHRACE_MISTER_RENDER_THREAD=0` | 24.06 ms (27.6), 6% faster | 32.67 ms (41.5), 9% faster |

So the render thread is off by default now (opt-in, `=1`), and the build that goes to the SS1 is trained with it
off. The gain that is left is the ZPTB rewrite (the Splat Pack) and the build.

## The Splat Pack's remaining cost (2026-12-09)

Installed on the SS1 since 2026-12-08: e9191640, bench race Carmageddon 24.09 ms, Splat Pack 31.28 ms. Before
choosing, the PC profile of the Splat Pack race after the ZPTB rewrite (15.0 G instructions): ZPT (Danik's rewrite)
about 40%, ZPTB about 24%, the triangle setup about 8%, ZTI 4%, the fog pass 3%. Jess approved three steps:

1. **ZPT / ZPTB span loops, exact.** Their error terms were already 32 bit (Danik's loops; the 64 bit ones were in
   the render thread's model only). What was left: the texel offset went back and forth through its byte lanes on
   every pixel (`source <<= pre`, then `>>= post1`, `&= post2`). Where that round trip loses nothing (32, 64 and 256
   texel textures, `pre == post1`) the offset now stays shifted for the whole scanline and only the fetch takes it
   back (one shifted AND on the Cortex-A9); the lanes' spare bits above the texture are masked there.
   `fastprim.c`, `zpt_scanline`. Instructions for the race: Splat Pack 14,990 M -> 14,764 M (1.5%), Carmageddon
   8,450 M -> 8,392 M (0.7%). Small: the rest of the loop is the error terms themselves, which the original's
   arithmetic fixes.
2. **`ActorRayPick2D`, not changed.** The 0.8 G of the earlier note was callgrind's inclusive count of a recursive
   function (it counts the recursion again at every level). Its own cost and its callees' are about 0.1 G of 15 G
   (0.5%), and it already tests every model's bounding box before its faces. Nothing worth taking there.
3. **The perspective cheat for blended triangles, an option, off by default.** `DETHRACE_MISTER_PERSP_CHEAT=1`
   (`gPentprim_blend_cheat`, `ENABLE_PERSPECTIVE_CHEAT_FOR_BLEND` at runtime): a blended perspective triangle that is
   nearly affine is drawn affine (ZTB, the original's loop), as the original does for unblended ones. Not the same
   pictures. On the Splat Pack race: 1,005 of the race's 1,093 frames differ, 244 pixels of 64,000 a frame on
   average (0.38%), at most 1,087 (1.7%); Carmageddon's race has no ZPTB, its pictures do not change. The gain is
   nothing worth having: 14,990 M -> 14,976 M instructions (0.1%), because few blended triangles qualify and ZTB is
   the original transliterated loop, about as slow per pixel as the rewritten ZPTB. Recommendation: leave it off.

What would still move the Splat Pack: the ZPT / ZPTB loops are most of the frame and already near what their exact
arithmetic allows, so a real step needs inexact rendering (Danik's Fast renderer, `PENTPRIM_FAST` / the OSD's Fast:
subdivided perspective, not the same pictures, and today it leaves ZPTB on the exact path) or lower detail settings.

The build to install (2026-12-09, thread off by default, profile trained with it off):
`~/dethrace-mister/build/mister-pgo/Dethrace` in WSL, MD5 ae45650fd19b77240a7f67105ffbd6c7.
Under qemu-arm the fixed race gives Danik's checksums (Carmageddon 373872cc..., 320x240 c48c9098..., Splat Pack
faabe7c6...; with `DETHRACE_MISTER_RENDER_THREAD=1` Carmageddon 373872cc... too); with
`DETHRACE_MISTER_PERSP_CHEAT=1` the Splat Pack's is 759f945a..., the picture-changing one. On the PC
`PENTPRIM_VERIFY=1` over the whole Splat Pack race: no mismatch.


**SS1 result (2026-12-09 18:11-18:20, `ss1_race_bench.sh` fixed, two rounds, installed e9191640 vs ae45650f):** the
kept-shifted texel offset is about 1% SLOWER on the A9 (Carmageddon 23.63/23.73 -> 23.89/23.99 ms, Splat Pack
31.09/31.02 -> 31.29/31.24 ms), same picture checksums. Not installed; the sources were returned to the committed
state and the change (with the `DETHRACE_MISTER_PERSP_CHEAT` switch) is kept as
`build-tools/experiments/zpt_shift_persp_cheat.patch`.

## Checking

- `build-tools/crc_suite.sh <host binary> <dir>`: the benchmark race with one and two threads, Carmageddon at 320x200
  and 320x240 and the Splat Pack; each pair the same checksum (2026-12-08: Carmageddon 6eaa00d7..., 320x240
  3af3bed1..., Splat Pack e30dfa68..., the same as Danik's code).
- `build-tools/qemu_bench.sh`: the same race of an ARM build under qemu-arm. Danik's source built here unchanged, and
  the final profile guided build with the thread and without it: Carmageddon 373872cc..., 320x240 c48c9098...,
  Splat Pack faabe7c6..., the same for both (ARM floats differ from x86, so the ARM checksums are not the PC's).
  Danik's release binary itself (gcc 10, glibc 2.31) would not get past loading under qemu here ("Unable to find
  required palette"), so it is compared through its source, not directly; on the SS1 `ss1_race_bench.sh installed`
  prints its checksum of the fixed race.
- ThreadSanitizer on the PC (`-fsanitize=thread`, the real thread, the whole Splat Pack race): no reports. An earlier
  run found an unsynchronized flag of the share controller (fixed).

## On the SS1

`build-tools/ss1_race_bench.sh <binary|installed> <label> [fixed|live] [CARMA|SPLAT] [VAR=value ...]`: loads the core,
plays the scripted race with no input (`DETHRACE_MISTER_SCRIPT`), prints the frame times, back to the menu.
Nothing is installed (the binary goes to `/tmp`); it refuses unless the SS1 is at its menu.

- `fixed`: the benchmark race, 33 ms of game time per frame (ms per frame, comparable run to run, the picture
  checksum of the run should be the ARM one above); `live`: a real-time race with sound and the 60 fps limit, fps every
  2 s and the pacing report.
- A/B: the same with `DETHRACE_MISTER_RENDER_THREAD=1` (the render thread) and `installed` (Danik's binary).

By hand, as the launcher starts it (core loaded, `touch /tmp/dethrace_nolaunch` first):
`cd /media/fat/games/dnk/Dethrace && MISTER_HYBRID_CORE=Dethrace MISTER_HYBRID_SET=Dethrace_CARMA DETHRACE_MISTER_SCRIPT=<copy of bench/drive.txt> nice -n -20 taskset 0x03 ./Dethrace --dir .`
(the log's `mister: t=... fps` lines; `MISTER_HYBRID_SET=Dethrace_SPLAT` for the Splat Pack). The script's times are
milliseconds of game time from the start; `stats` resets the frame statistics, `quit` ends it (bench/*.txt).

## Risks

- The render thread was slower on the SS1 (above); it stays in the code, off, for later work.
- CPU1 is shared with Main_MiSTer, the audio mixer and the frame copy. The thread sleeps when it has nothing to draw,
  runs at nice 0, and the game thread waits for it at the end of a scene; a busy CPU1 makes frames slower, never
  wrong.
- Exactness: the checksums cover the benchmark race of both games (and 320x240), Danik's verifier the ZPTB rewrite.
  Places that touch the buffers outside those covered by the FPGA work's sync points would show only in other scenes.
- PGO trained on the PC under qemu, not on the MiSTer (the same branch counts); the SS1 numbers above include it.
- Danik's `test_on_mister.sh` / `hwbench.sh` / `bench.sh` assume his MiSTer's paths and address; use
  `build-tools/ss1_race_bench.sh` for the SS1.

This project was developed with the assistance of AI.
