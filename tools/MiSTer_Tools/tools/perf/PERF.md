# Frame rates on the SS1 (MiSTer hybrid cores)

The measure: the hybrid core's diagnostic report. While a game runs, open the OSD and pick *Save Diagnostic
Report* (the last line); the core writes `games/dnk/diagnostics/<Engine>_<date>_<time>.zip` with the last 60
seconds, one row a second (`pacing.csv`: frames, frames shown twice = a frame that missed its field, so the
picture stutters, frames never shown, the game thread's CPU, CPU0/CPU1, audio underruns, music, mode, OSD open).
The record is always on, nothing to switch on first. Summaries:
`python "IonFury\games\dnk\EDuke32_FURY\build-tools\perf_report.py" --perf MiSTer_Tools	oolsperfPERF.md <zip>...`
(the rows below). The target is 59.6 frames a second with 0% shown twice at the OSD's video mode (640x200 or
640x240 at 15 kHz); video quality is not traded for speed: no lower resolution, no fewer details.

Also in the game logs when a set's `eduke32_env.sh` has `MISTER_HYBRID_PACE=1` (A.W.O.L. and Witchaven II since
2026-11-24): every 300 frames `mister: 300 frames to the core: in the same field as the one before N, the next N,
later N; at most X ms into a field` (later = late frames).

## Changes made for speed (and what to verify)

- 2026-11-24 A.W.O.L.: `MISTER_HYBRID_RENDERTHREAD=1` again (the 3D view drawn on CPU1 while the game moves on, as in
  every other EDuke32 set; it had been 0 since 2026-11-18 as a test for a once-a-second flashing that was never
  pinned on it). Verify: a report with many enemies in view, and no flashing of walls/floors/sprites. The old env
  is `EDuke32_AWOL/eduke32_env.sh.rt0` on the SS1.
- Open: A.W.O.L. "large slowdown with 4 enemies in a room" (the CON A* in awol_astar.con; profile with
  `MISTER_HYBRID_CONPROFILE=1`), Witchaven II stutter report, Electric Highways at 8.8 fps in the 2026-11-20 report
  (game thread 93% of CPU0: CPU-bound in the game, not the renderer).

## Measurements

| When | Set | Mode | fps avg | worst s | best s | shown twice | never shown | game thread CPU | CPU0 / CPU1 | music | report |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 2026-11-15 14:17 | EDuke32_FURY | 640x240 15kHz | 0.1 | 0.0 | 1.0 | 100% | 0% | 92% (max 97%) | 100% / 100% | none | EDuke32_20261115_141733.zip |
| 2026-11-15 22:03 | EDuke32_FURY | 640x200 15kHz | 52.6 | 47.5 | 56.6 | 18% | 5% | 77% (max 81%) | 87% / 100% | none | EDuke32_20261115_220329.zip |
| 2026-11-16 23:41 | jfSW_WHAVEN | 640x200 15kHz | 59.6 | 58.6 | 60.6 | 0% | 0% | 27% (max 31%) | 46% / 100% | synthesizer | jfSW_20261116_234158.zip |
| 2026-11-16 23:42 | jfSW_WHAVEN | 640x200 15kHz | 59.6 | 58.6 | 60.6 | 0% | 0% | 27% (max 31%) | 46% / 100% | synthesizer | jfSW_20261116_234201.zip |
| 2026-11-16 23:49 | jfSW_WHAVEN | 640x200 15kHz | 59.7 | 58.6 | 60.6 | 0% | 0% | 27% (max 28%) | 47% / 100% | synthesizer | jfSW_20261116_234927.zip |
| 2026-11-16 23:49 | jfSW_WHAVEN | 640x200 15kHz | 59.7 | 58.6 | 60.6 | 0% | 0% | 27% (max 28%) | 47% / 100% | synthesizer | jfSW_20261116_234930.zip |
| 2026-11-17 00:02 | jfSW_TEKWAR | 640x200 15kHz | 59.6 | 58.6 | 60.6 | 0% | 0% | 52% (max 60%) | 66% / 100% | synthesizer | jfSW_20261117_000247.zip |
| 2026-11-17 00:02 | jfSW_TEKWAR | 640x200 15kHz | 59.6 | 58.6 | 60.6 | 0% | 0% | 52% (max 60%) | 66% / 100% | synthesizer | jfSW_20261117_000250.zip |
| 2026-11-20 01:12 | EDuke32_EHIGHWAYS | 640x200 15kHz | 8.9 | 8.0 | 10.1 | 100% | 0% | 93% (max 96%) | 100% / 100% | none | EDuke32_20261120_011210.zip |

## Candidates prepared, not installed

- 2026-11-24 `IonFury\games\dnk\EDuke32_FURY\build-tools\eduke32.lto` (md5 442d08b3, 4.26 MB against the shipped 5.20 MB): the Duke-family engine built with LTO=1 (whole-program
  optimization; the shipped builds use LTO=0). Same source as the installed 205dca33/fa030627 line, same picture. A/B: copy it
  over one set's `eduke32` (keep `.prev`), play the same spot, save a diagnostic report in each, compare `fps avg` and
  `shown twice` in the table above. Install everywhere only if it measures better and plays clean.
- Electric Highways (8.9 fps, game thread 93%): its only level is `scene.map` (2503 sectors, 16375 walls, 4221 sprites);
  only 16 sprites carry scripted actors, so the load is not the actors' per-tic code. Next suspect: SCREEN.CON's
  EVENT_DISPLAYREST (700 lines of 2D drawing a frame on the game thread) and EVENT_PROCESSINPUT. The CON profiler is on in
  the set's env (MISTER_HYBRID_CONPROFILE=1): the next run's log says which.

## Measured runs (perftest.ps1: the level start, standing still, r_showfps on the screenshots; pacing from the log)

| When | Set | Change | fps (counter) | frame ms | frames late of 300 | game tic (CON profile) | notes |
|---|---|---|---|---|---|---|---|
| 2026-11-24 22:56 | AWOL | render thread OFF (old env) | 60 | 7-9 ms into the field | 0 | - | first level start, no enemies in view: both settings idle at 60 |
| 2026-11-24 22:58 | AWOL | render thread ON (now the default again) | 60 | 7-10 ms into the field | 0 | - | same spot; the difference shows only under load (enemies): needs a report from play |
| 2026-11-24 23:00 | EHIGHWAYS | before: engine c856de43, stock scripts | 7.7 | 132.4 | 266-300 | update 110 ms: SKYBOX_SPRITE 1.5 s of every 2 s | the whole-map texture walk every tic |
| 2026-11-24 23:05 | EHIGHWAYS | patch_ehperf.py: the walk once per level | 32.1 | 29.5 | 192-237 | update 19 ms; EVENT_DISPLAYREST 7.5 ms a frame | same picture; 4.2x; next: the per-frame overlay draws |
| 2026-11-24 22:50 | LIQUIDATOR | engine c856de43 (userdef table fix) | 59.5 | 16.4 | - | - | scripts compile (10 warnings, 0 errors); the player starts unarmed by design (REVOLVER pickup) |
| 2026-11-24 22:47 | FURY | engine fcbe2cf6 (userdef table fix) | - | - | - | - | scripts compile clean (no warning/error line); the build of 21:30 had 64 errors |
| 2026-11-24 23:58 | jfSW_ROTT | 320x200 15kHz | 8.0 | 0.0 | 40.8 | 59% | 1% | 91% (max 100%) | 99% / 100% | synthesizer | jfSW_20261124_235840.zip |
| 2026-11-24 23:58 | jfSW_ROTT | 320x200 15kHz | 8.0 | 0.0 | 40.8 | 59% | 1% | 91% (max 100%) | 99% / 100% | synthesizer | jfSW_20261124_235843.zip |
| 2026-12-01 13:49 | jfSW_TUROK | 320x240 15kHz | 0.5 | 0.0 | 1.0 | 0% | 0% | 8% (max 16%) | 26% / 100% | none | jfSW_20261201_134940.zip |

## 2026-12-04: the frame pacing of every set, and the two slow games (goal renewed: "every hybrid game core as performant as possible")

Every set's env now has `MISTER_HYBRID_PACE=1`, so each play leaves pacing lines in `/media/fat/logs/dnk/<set>/*.log`
("later N" of 300 = frames that missed their field). The logs of the day (the ones that had the switch already):

| Set | frames | late | worst ms into a field | note |
|---|---|---|---|---|
| EDuke32_AWOL | 14100 | 0% | 16.2 | after the ART packing (tiles001/002.art): the level in 8 s, 60 fps at the start |
| ReNFS_OUTRUN | 14700 | 0% | 7.9 | |
| OpenScreamer | 600 fields | 0% | 14.1 | 59.6 pictures a second (its own log) |
| EDuke32_EHIGHWAYS | 5400 | 46% | 16.1 | 32-44 fps: see below |
| jfSW_ROTT / ROTTTARA | 900 | 70% | - | a 35 Hz game: 70% late is its design, not a fault |
| Turok (own core) | 13800 | 99% | 7.2 | 6-10 fps in play (gfx 130-210 ms a frame): see below |

| 2026-12-04 20:30 | jfSW_ROTT | 320x200 15kHz | 13.7 | 0.0 | 86.0 | 52% | 8% | 43% (max 101%) | 55% / 100% | synthesizer | jfSW_20261204_203053.zip (mostly the menu) |

**Turok** (the software rasterizer, `Turok/mister/gfx_soft.cpp`): `Turok/mister/softbench.cpp` + `tools/build_softbench.sh`
time the rasterizer on the SS1 itself with a frame like the game's (its shaders by id, 1204 triangles, two textures;
`scp softbench_arm root@$SS1_HOST:/tmp/ && ssh ... /tmp/softbench_arm 8`, at MENU with the lock). Found: the
two-texture shaders of play (40% of the shaded pixels) went through the generic path at 2 us a pixel; the NEON span's
block loop had 626 instructions with 72 spills and 16 float compares. "Span 2" (`span2_t`, `TUROK_SOFT_SPAN=1` keeps
the old): direct two-texture kinds, 16-pixel blocks, NEON reciprocal, the row setup as one vector, pixel loops
without run-time flags. Benchmark frame (two threads): 278 ms -> 137 ms, the picture the same to within 4/255.
Per shaded pixel still ~650 ns (the Cortex-A9 NEON latency chain; the texture size hardly matters: 16x16 651 ns,
256x256 822 ns), the walk of a hidden pixel ~60 ns. Next: two pixels per NEON vector. The game is rebuilt with span 2
and installed in both Turok sets (`.prev` kept) with a title-screen test; the in-play number needs Jess.

**Electric Highways**: the tic is 18-20 ms (30 tics/s = 55% of the game thread) of which CON actors 6.5 ms;
`patch_worldprofile.py` (the "world 2 s:" part of the `mister con:` line, with `aexec`/`vmmove`) shows G_MoveActors
~17 ms a tic: the engine's own per-actor work, not the scripts. EVENT_DISPLAYREST costs 7.5 ms a frame only during the
level intro (full-screen alpha sprites), 0.8 ms in play.

**clock_gettime is a system call on the SS1** (the clocksource is "timer1", no vDSO): 1.3 us a call measured idle
(10.6 us when another core run was loading the machine), and a system call in a hot loop costs more than itself: the
caches and the branch predictor pay afterwards. EDuke32's CON profiler (`MISTER_HYBRID_CONPROFILE=1`, two reads per
actor and event) plus the world-phase profiler (six reads per actor) took Electric Highways from 143-178 late frames
of 300 to 212-241: a profiler that reads the clock per actor distorts what it measures here. The set's env had the
CON profiler on since 2026-11-20 (off now; on only for a measurement). Turok's per-path timers read the clock twice
per triangle and thread (24,000 reads a frame of 6,000 triangles); off now unless `TUROK_SOFT_PATHS=1`. For the
engine's hot spots a sampling profiler (a SIGPROF histogram of the program counter) is the honest tool.

**Electric Highways, sampled** (`patch_pcprofile.py`, 2026-12-04 21:50, the level start, no CON profiler): of ~1800
samples a 2 s, half are the classic renderer's column routines on the render thread: `mvlineasm4` (masked walls)
275, `tvlineasm2` (translucent columns) 240, `tspritevline`/`tsetupspritevline` (translucent sprites) 235,
`vlineasm4` 70, `hlineasm4` 30, `renderDrawRoomsQ16` 78; the game's own work (`VM_Execute`, `G_MoveActors`,
`inside`) is under 100. The level is render-bound in its translucent, masked drawing (windows, neon, 4221 sprites),
not script-bound as the CON profiler suggested while it ran. The game thread idles waiting for the render thread.
Levers without a quality loss: a faster engine build (LTO/PGO: `eduke32.lto` A/B), NEON or table-friendlier
translucent column routines; not fewer sprites or lower resolution.

**LTO: no.** Electric Highways at the level start, late frames of 300 (lower is better): the shipped engine (LTO=0)
143-178; `eduke32.lto` of 2026-11-24 (r10680) 179-229; an LTO build of the current tree (r10681-dce2c78, 2026-12-04)
186-234. Whole-program optimization makes the Build renderer slower here (its inlining of the column routines,
presumably); the candidate is dropped and the shipped builds stay LTO=0.

**Ion Fury** (perftest FURY, the level start, 2026-12-04 22:00): 300 of 300 frames in the next field, none late: 60 fps.
The 52.6 fps of 2026-11-15 is history.

**Turok, the evening's end**: span 2 complete (bilinear, the general sampler, two pixels at a time, the block's pass
mask up front): benchmark 278 -> 125 ms; title screen 43 -> 31 ms a frame; the in-play number needs Jess's report.
**Turok, bisected** (TUROK_SOFT_SKIP in softbench, 22:40): removing the whole shading of a pixel leaves the frame time
unchanged; the time is the walk of hidden and outside pixels (~100 ns each) with the depth buffer's DRAM reads behind
it, plus the per-row and per-block setup. The block's depth test is NEON now and hidden blocks are skipped whole (big
triangles 13 percent faster). Next: a coarse per-block depth to skip without reading, and cheaper rows.
**Sweep of 2026-12-04 23:20** (perftest, each set's first level for 40 s, frames of 300 arriving late):
Duke Nukem 3D 0, Liquidator 0, Extreme Paintbrawl 0, Age of Evil 0 (all 60 fps); NAM 103-123 (sampled next).
Unreal Tournament must never be in such a sweep: its leak took the SS1 down for four minutes until the OOM killer
ended it.
**NAM, sampled** (23:45, its first level, 121-132 late of 300): the classic renderer again, spread wide:
`classicDrawSprite` ~210 of 1800 samples, `vlineasm4`/`mvlineasm4` 190, `hlineasm4` 43, `renderDrawRoomsQ16` 58,
`sortsprites` 25, `classicDrawBunches` 23, and `tabledivide64` 70 (the software 64-bit divide: the Cortex-A9 has
no divider; used in the sprite setup). The jungle's many sprites. Skilander and Fate title screens: 300 of 300
on time.
Witchaven II's title screen: 300 of 300 on time (its lines are in /tmp/whaven2.log until the launcher's savelog copies
them). Wolfenstein 3D (ECWolf) prints no pacing line at its title in 50 s; its play logs (Dune II had one) do.
Not measured: NBlood, Chocolate Quake, Crispy Doom, DXX, Dethrace, OpenMotoRacer, TFE, Xash3D, YQuake2 (Danik's
ports, no pacing switch in their envs) - a play session's log of each is the next data.
**Turok in play, measured at last** (2026-12-05 00:30, `TUROK_WARP=0` in the set's env boots level 1 directly, the
scratchpad's turok_inplay.sh: 120 s standing at the start, both spans): the old span 176 ms a frame (5.7 fps), span 2
156 ms (6.4 fps). The scene: 4110 triangles, 355,000 pixels walked, 165,000 shaded, 224 texture uploads a frame. So
in play the pixels are a third of the time at most; the rest is per triangle (both threads set up all 4110) and per
row (a span call with its setup for rows of ~9 pixels). Next: a small-triangle path (affine, one setup per triangle,
rows stepped in integers, no span call per row), and the triangle setup split between the threads instead of done
by both.
**Turok in play, split** (00:50-01:05, level 1 start, gfx ms a frame, two rasterizer threads): everything before any
rasterization (the game's display list through fast3d's gfx_pc: vertex transforms, lighting, 224 texture uploads a
frame, the recording) 59; the triangles' planes and setup +13; the small-triangle path (bounding box within 32) +31;
the spans of the big triangles +31; total 133 (was 157 before the small path, 176 with the old span). The next
levers are outside the span: the 224 texture uploads a frame (the interpreter's texture cache), fast3d's per-vertex
float work, and the setup done by both threads.
**Turok, 02:00**: + the small-triangle path 133 ms, + the RGBA16 texture import in NEON (the hottest spot sampled in
play) 119-124 ms a frame at the level-1 start: 5.7 fps at dusk, 8.3 now. Interpreter 31-35 ms, rasterizer ~84 ms,
the game's own 4 ms. Installed (57b1cb0b) in both sets.
**Danik's own ports, their titles and attract demos** (2026-12-05 01:25; the launch daemon restarted for the sweep
with MISTER_HYBRID_PACE=1 in its environment, since their launchers read no env file, and restarted plain after;
60 s each, frames of 300 arriving late): Doom (Crispy) 0, Quake II 0-1, Quake Scourge of Armagon (Chocolate) 0,
Blood (NBlood) 0, Descent (DXX) 0, Moto Racer 0, Dark Forces (TFE) 0; Carmageddon (Dethrace) 77-78 and Half-Life
(Xash3D) 92-93 at their title scenes (Carmageddon's "0.0 ms into a field" looks like a frame cap of its own rather
than a stall). Play data for them still needs a diagnostic report from the OSD. To log pacing in them for good, the
daemon's environment would need the switch (a line in linux/user-startup.sh: not done, a system file; Jess's call).

**Turok, 02:10**: the texture cache keyed by content (224 re-imports a frame -> 0): level-1 start 114 ms a frame, 8.8 fps
(5.7 at dusk). Installed 38efddd2.
**Turok, 03:25**: the small-triangle rows as a pass mask (set bits only): level-1 start 111 ms a frame, 9.0 fps (176 ms,
5.7 fps at dusk). Tried without gain and left as switches: opaque calls sorted near to far (TUROK_SOFT_SORT), wider
thread stripes (TUROK_SOFT_STRIPE). Installed 223f47e3.

## 2026-12-07/08: every game played on the SS1, and the classic renderer's wall loops

**The sweep** (`scratchpad sweep.sh`: each of the 77 menu entries loaded, Esc then Enter x5 on a virtual keyboard
(`uinput_kbd.py`), 45 s of walking, turning and firing, two screenshots, the log's pacing lines; the launch daemon
with `MISTER_HYBRID_PACE=1` for Danik's ports). 52 of 77 every frame on time. Slow in play: Turok (~290 late of 300;
the Pinedra work), WWII GI Platoon Leader (16-163), WWII GI (0-103), NAM (to 77), Ion Fury (one window of 300).
Slow at their menus: Half-Life (~225, the quit dialog over the menu scene), Blue Shift (~55), Electric Highways
(150-185, the menu over the 3D city). Capped by design (late but "0.0 ms into a field"): both Rise of the Triad
(35 Hz), Dune II, Descent (~60), Screamer (~33). Returned to the menu (the sweep's Esc+Enter took each one's quit
prompt; no crash in the logs): Blood Cryptic Passage, Carmageddon, Carmageddon Splat Pack, OutRun, Witchaven.
Descent II stayed at its difficulty menu. Unreal Tournament profiled on its own (games/UnrealTournament/NOTES.md).

**WWII GI Platoon Leader, sampled** (`perftest.ps1 -Set PLATOONL`, Hill 41 standing, 145-172 late of 300; 48,844
samples): `mvlineasm4` 6,460, `classicDrawSprite` 5,167 (its own code: the loops over the walls drawn so far),
`hlineasm4` 2,400, `vlineasm4` 1,698, `tabledivide64` 1,316, `sortsprites` 552; 18% of samples outside the
program's text. `shared/EDuke32/build-tools/patch_smostx.py`: the screen x range of each wall stored beside
`smostwall[]` when it is appended, and the six sprite / mask-wall loops reject on it first (two arrays read straight
through instead of three scattered loads a wall). A/B, the same spot, two runs each, late of 300: before
145,139,125,130,142,166 / 140,138,123,132,141,163; after 136,134,120,125,133,151 / 137,134,117,123,134,148 (about 5%
fewer). The pictures differ only where the scene moves (rain, sway), as two runs of the old build do. Installed
4501a9e1 in every set of the shared engine (12; `eduke32.prev_20261207` = 45dfdb7a beside each); Ion Fury's own
build not. NAM's first level after it: 93-107 late (103-132 on 2026-12-04); Duke Nukem 3D still 0.

## 2026-12-08: the three slow menus (Half-Life, Blue Shift, Electric Highways)

None of the three is a cap: the late frames of the sweep were handed over 8.7 to 10.1 ms into a field (a cap shows
0.0 ms). Measured on the PC (WSL, host builds against fakecore, callgrind with Cortex-A9-like caches: 32 KB L1,
512 KB L2, 32-byte lines; the game data copied from the SS1), counts per frame of the game thread.

**Half-Life / Blue Shift (Xash3D, the engine forked: `games/HalfLife/README.md`).** The 640x480 menu takes a frame at
every field at 480i (`MH_SetFieldRate`); `fps_max` plays no part (`Host_Autosleep()` returns at once while the
library paces). Steam's 25th anniversary data turns on `hd_background` (105 pictures of 256x256 shrunk to 0.3 every
frame: 2.8 MB read a frame from 13.7 MB of pictures) and `animated_title` (the moving logo and its blurred glows,
~190,000 pixels blended a frame through the 1.5 MB `alphamap`); the quit question adds a darkening fill of all
307,200 pixels. Changed in `ref/soft/r_draw.c` (the same pixels: `MISTER_STRETCH_CHECK=1` counted 0 different over
hundreds of thousands of copied draws, host and ARM): the stretched pictures' cache (an opaque picture drawn the same
way again is copied from the rows it drew), the blended pictures' cache (a draw over the same pixels at the same
place is copied; one that moved is drawn as before), the fill two pixels a word (6 ARM instructions a pixel, was 9).

| Half-Life main menu, a frame (PC, callgrind) | instructions | L2 misses (read + write) | 2D pictures | of them L2 read misses |
|---|---|---|---|---|
| Danik's engine | 8.5 M | 150,000 | 6.1 M | 90,000 |
| fork 2026-12-08 | 6.1 M | 100,000 | 3.4 M + 0.15 M copies | 16,000 + 22,000 (copies, read straight through) |
| with the quit question, Danik's | 12.8 M | 163,000 | 6.1 M (fill 3.9 M) | 89,000 |
| with the quit question, fork | 10.1 M | 120,000 | 3.5 M + 0.16 M copies (fill 3.6 M on the PC) | 16,000 + 23,000 |

Under callgrind the title moves at every frame (the frames are slow), so its glows are blended every time; at 60 a
second it stands still for a few frames now and then and is copied then. What is left is those glows, the
question's fill and the frame's conversion for the core (`R_BlitRows16`, 1.5 M on the game thread, the same on the
helper). Expected on the SS1 (not measured yet): the main menus on time or nearly, the quit question still late
but fewer (its fill is a whole-screen pass that no cache can skip).

The ARM build: `games/HalfLife/build-tools/pgo_train.sh` trained the profile-guided build under qemu-arm (the menus
of Half-Life and Blue Shift, the benchmark's six scenes, Blue Shift's tram; Danik's counts were taken on his MiSTer
and are not public), GCC 14 instead of the container's GCC 10, stripped: `games/HalfLife/games/dnk/Xash3D/Xash3D.menucache` (md5 68cc014f, 5.69 MB; Danik's installed `Xash3D` is a51e0cb7, 4.9 MB; glibc symbols up to 2.27, libstdc++/libgcc static; the unstripped copy for `tools/profile.py` is WSL `~/xash3d-mister/build/mister/xash3d.pgouse`). Under qemu-arm it shows the menus (0 pixels different with the check on) and plays c1a0. Check play as well (c1a0 standing, the tram): a
slower in-play frame would be the compiler/profile, not the menu change.

How to measure on the SS1: the Xash3D launcher reads no env file. Either add one line to
`/media/fat/games/dnk/Xash3D/danik_hybrid_launch.sh` after `export MISTER_HYBRID_JN=...` (keep a copy, put it back
after): `export MISTER_HYBRID_PACE=1 MISTER_HYBRID_FPSLOG=1` (the `mister: 300 frames to the core ...` lines, and every
300 fields the milliseconds per stage: `hud` is the menu's drawing, `blit` the conversion), or start the launch daemon
with `MISTER_HYBRID_PACE=1` in its environment as on 2026-12-05. The lines are in `/tmp/xash3d.log` while the game
runs and in `/media/fat/logs/dnk/Xash3D/xash3d.log` after it quits. A/B in one binary: the same line with
`MISTER_STRETCH_CACHE=0` (both caches off; the fill change stays) against the default; `MISTER_STRETCH_STATS=1` logs
how many pixels were copied and drawn.

**Electric Highways.** Its main menu (CON, `MENU_SCREEN` 2/3) draws tile 3280 translucent (orientation 1, palette 4:
`rotatesprite x y zoom ang tile shade pal orientation`) over the whole screen, so the city behind it is seen, darkened,
and moves: the 3D view is needed every frame (skipping it changed 14,500 pixels of a 640x200 frame). A frame on the PC
(640x200, render thread on): the game thread 13.8 M instructions, the render thread 4.6 M (tvlineasm2 1.7 M,
mvlineasm4 / vlineasm4 0.8 M each, hlineasm4 0.6 M). On the game thread: the full-screen translucent overlay
(`tspritevline`, 128,000 pixels) 3.7 M; the CON VM ~1.7 M; `inside()` 1.3 M with 32,000 L2 misses, almost all from
`updatesector_tryremaining`'s scans of all 2,503 sectors (a position that is in no sector near where it was; which actor or effector asks was not pinned down);
the memcpy of the frame 0.8 M. So the menu is bound by the game thread: the overlay and the level's own logic.
`shared/EDuke32/build-tools/patch_transcols.py` (not built or installed yet): `tspritevline` with its column read
from one pointer when it does not step in x (every unrotated rotatesprite) and the loop's globals in locals,
`tvlineasm2` likewise: 3.7 M -> 2.7 M on the PC, the column loop 18 -> 14 ARM instructions a pixel (no spills, no
multiply); `test_transcols.py` builds the old and new loops side by side, 200,000 random runs each on x86 and on ARM
(qemu): no byte different. It applies after `patch_colloops.py` (checked). Next levers, in order: the
`updatesector` full scans (game logic, also in play), the overlay itself (3.05x zoom: each texel is three rows),
then the render thread's column loops (`patch_colloops.py`).

**EDuke32 column loops, 2026-12-08** (`shared/EDuke32/build-tools/patch_colloops.py`, ARM only): mvlineasm1/4,
vlineasm4 and hlineasm4 as better-scheduled C (immediate shifts folded into the loads, saturation templates, any
tile height without the stack reloads; NEON does not help with per-pixel gathers). Identical output: randomized
unit tests on x86 and ARM (qemu, including the shipped a-c.o), a shadow check of every call in play and frame-exact
double drawing in Platoon Leader, NAM and WWII GI. On the SS1, WWII GI Platoon Leader at Hill 41 (perftest, 60 s,
two A/B pairs, same tree with and without the patch): late frames per 300 **base 115-185 (avg 150 / 149), new
113-151 (avg 136 / 129)**, about 12% fewer. Installed in all 13 EDuke32 sets as 2cdcc67b (eduke32.prev =
f1621dfc, the paddle quick-save build).

**Half-Life menus on the SS1, 2026-12-08** (games/HalfLife/xash3d, the picture caches in ref/soft; launcher switched
to MISTER_HYBRID_PACE=1 for the run only): Half-Life's main menu **82-88 late frames of 300 with Danik's a51e0cb7, 0
with 68cc014f**; Blue Shift's menu 0 with both; in play (c1a0 tram, `+map c1a0`) 0 with both. Installed 68cc014f
(Xash3D.prev = a51e0cb7).
Half-Life's quit prompt ("Do you wish to stop playing now?", Esc at the main menu through a uinput keyboard), 70 s:
**Danik's a51e0cb7: 218-220 late frames of 300; 68cc014f: 0.**

## 2026-12-09: second rounds (EDuke32, Unreal Tournament, Turok, Carmageddon) and the Pinedra GPU ports

**EDuke32 engine 5bda673e** (round 1 + paddles + `patch_transcols.py` + `patch_smostidx.py`, the drawn-wall list indexed
by 32-column blocks for the sprite/mask-wall loops; identical pictures in shadow and double-drawing checks). Perftest,
2 x 8 windows of 300 frames, late frames: **Electric Highways' main menu 151 -> 127**, Platoon Leader 141 -> 145
(noise). Installed in all 13 sets (eduke32.prev = 2cdcc67b). Electric Highways' remaining game-thread cost:
LIGHT_SPRITE (GAME.CON ~2417) flies off the map and every tic's setsprite scans all 2,503 sectors; no exact engine
early-out without a versioned map bounding box (a CON change is the other way; both wait for Jess).

**Unreal Tournament (jfSW_UT).** Bot decisions spread over frames (f7153bc823): worst tick 91-211 -> 65-103 ms. Bot
reachability cache (`SURREAL_BOTREACHCACHE`, 5f86adae16), utprof DM-Deck16][ 4 bots, off/on x2: bot `tick` share
29.6 -> 19.4 and 51.4 -> 39.4 ms a frame, whole frames 136 -> 115 and 154 -> 141 ms (the matches differ, compare the
tick share). Installed 07af17f5 (surrealengine.prev = 59bf7a98). Next: one bot's marking split across frames (the
single worst tick is unchanged by the cache).

**Turok.** Hybrid round 5 (34e58d4b, Fast3D vertex cache + per-run triangle state): level 1 start, interpreter
23.9 -> 21.7 ms, gfx 105.9 -> 103.9 ms. Installed in games/dnk/Turok and jfSW_TUROK (turok.prev = 195cc6db).

**Pinedra GPU ports** (Pinedra Collection core, ARM at 1000 MHz via PND_CPU_MHZ; 1200 crashed Turok and Main_MiSTer):
Turok level 1: 128 ms (software rasterizer) -> round 4 62.2 -> **round 5 58.9 ms** (779e06ea, installed
/media/fat/Turok_PND, .prev = cfa469ac). Unreal Tournament practice match 48-50 ms a frame. Carmageddon live race:
Pinedra 19.47 ms (51.4 fps, p95 24.6) vs the hybrid core 17.01 ms (58.8 fps): keep the hybrid core.

**Carmageddon (Dethrace hybrid).** e9191640: Carmageddon race 25.65 -> 24.09 ms, Splat Pack 36.04 -> 31.28 ms
(fixed-step bench); the render thread stays opt-in (slower on the SS1). The Splat Pack span experiment (texel offset
kept shifted, ae45650f) was about 1% slower on the A9 (23.63 -> 23.89, 31.09 -> 31.29 ms; same checksums): not
installed, kept as games/Carmageddon/build-tools/experiments/zpt_shift_persp_cheat.patch.

**Half-Life** (68cc014f, 2026-12-08, installed): main menu 82-88 -> 0 late, quit prompt 218-220 -> 0.

**NAM with engine 5bda673e** (perftest, level 1 start, 2 x 8 windows): **81 and 102 late of 300** (was 103-123 on
2026-12-04 with the stock column loops), about 20-30% fewer; still about 30% late. A PC-sampler run (nam_pcprof,
MISTER_HYBRID_PCPROFILE=1) is in runs/; it could not be symbolized tonight (the r2 build kept no unstripped binary
and the docker cross toolchain was not reachable). The 12-04 profile had NAM render-bound (classicDrawSprite, vline,
tabledivide64).

**Unreal Tournament through Pinedra with the bot cache** (30c5f36c, cache off/on x2, 120 s practice matches): bot
`tick` 17.9 / 16.9 ms off, 26.8 / 15.3 ms on; frames 73 / 64 ms off, 87 / 70 ms on. The matches play out
differently and the first "on" match ran heavier: no clear gain, so the Pinedra build stays a593f482 until a longer
A/B (with the next bot build).

**Unreal Tournament: a bot's marking made over frames** (`SURREAL_BOTSLICE`, 3 practice matches each, off vs 300):
no clear gain on the SS1. Hybrid bot tick share: off 28.5 / 19.5 / 34.0 ms, on 44.5 / 14.9 / 25.5 ms; worst tick off
~90-93 ms, on 86-181 ms. Pinedra frames: off 65.9 / 41.7 / 67.6 ms, on 69.9 / 66.9 / 43.5 ms. The code is kept but off
by default; the installed binaries are unchanged (hybrid 07af17f5, Pinedra a593f482). Details in games/UnrealTournament/NOTES.md.

**Electric Highways: LIGHT_SPRITE removed past the end of the map** (CON change, games/ElectricHighways/build-tools/
patch_ehperf.py). The road lights move 256 units a tic for 200 tics; from tic 186 they are past the end of the map and
the engine walked all 2,503 sectors for each of them every tic. `eh_lightpath.py` traces the 8 spawners through
scene.map: none comes back onto the map after tic 100 (one crosses a gap at tics 70-77), so the light is removed at
its first off-map tic after tic 100, which gives the same picture. SS1 perftest at the level start, old/new
interleaved, 2 x 8 windows of 300 frames, late frames: old 191 / 176, new 146 / 113 (about -30%). Installed in
EDuke32_EHIGHWAYS 2026-12-09 22:52 (GAME.CON d5c5f8b5, DEFS.CON 3f03a503; GAME/DEFS.CON.prev_20261209 kept).

## 2026-12-10: Carmageddon on Pinedra, the overlay

The Pinedra build was CPU-bound on both cores (claude-ce's breakdown: 2D overlay ~20 % of the game thread). One flush
of the overlay a frame (tiles under the pratcam and the dimmed boxes flushed just before those 3D quads), a NEON band
scan that reads each row once, and batched `mprotect()`: live race 18.2-21.2 ms -> 18.0-18.4 ms a frame (7-9 % against
the old paths in the same binary), same picture on the PC. Installed 26ff7385 (`.prev` b0a3ac32). The optional
low-res HUD (`DETHRACE_GL1_HUD_LOWRES=1`, 320 x 200 2D art over the 640 x 480 3D) reaches 60 fps (16.9 ms); on in
run.sh since 2026-12-10 (Jess's choice). games/Carmageddon/PINEDRA.md.

## Sweep of every hybrid port at 1000 MHz (2026-12-21)

Since 2026-12-21 the SS1 runs its ARM at 1000 MHz for everything (`ss1_cpu.sh` at start-up, WindyCityJess's
instruction; before, hybrid ports ran at 800 MHz and only Pinedra programs at 1000). Every hybrid menu entry
(82, without Unreal Tournament and the MIDI player) was started from its `.mgl` for about 57 s at its title or
attract mode and its pace lines summed (`hyb_sweep.sh`). All 82 started. "Late" counts frames that reached the
core later than the next field; the first line of most ports has 17 or 18 late frames from the start-up. Titles
and attract modes only: this says a port runs at the new clock, not how it plays. Games that run at 35 frames a
second by design (Doom family, Rise of the Triad) show a third to two thirds late for that reason.

| Entry | Set | Frames | Late | Late share | Worst of 300 |
|---|---|---|---|---|---|
| AWOL | EDuke32_AWOL | 2700 | 17 | 1 % | 17 |
| Age of Evil | EDuke32_AGEOFEVIL | 2700 | 27 | 1 % | 18 |
| Alien Trilogy | jfSW_ALIENTRI | 600 | 598 | 100 % | 299 |
| AlienResurrection | jfSW_ALIENRES | 3000 | 365 | 12 % | 54 |
| Blood Cryptic Passage | NBloodD_CP | 2700 | 1 | 0 % | 1 |
| Blood | NBloodD_BLOOD | 2700 | 3 | 0 % | 2 |
| Borg Nukem | EDuke32_BORGNUKEM | 2700 | 26 | 1 % | 18 |
| Carmageddon Splat Pack | Dethrace_SPLAT | 2100 | 539 | 26 % | 79 |
| Carmageddon | Dethrace_CARMA | 2100 | 539 | 26 % | 80 |
| Corridor 7 | ECWolf_CORR7 | 900 | 10 | 1 % | 4 |
| Corridor 8 | jfSW_CORR8 | 0 | 0 | no pace line | 0 |
| DN3D Duke It Out in D.C. | EDuke32_DC | 2700 | 26 | 1 % | 18 |
| DN3D Duke!ZONE II | EDuke32_DZ2 | 2700 | 26 | 1 % | 18 |
| DN3D DukePlus | EDuke32_DUKEPLUS | 2700 | 17 | 1 % | 17 |
| DN3D Life's a Beach | EDuke32_VACA | 2700 | 27 | 1 % | 18 |
| DN3D Nuclear Winter | EDuke32_NW | 2700 | 26 | 1 % | 18 |
| DN3D Penthouse Paradise | EDuke32_PP | 2700 | 26 | 1 % | 18 |
| Dark Forces | none | 2700 | 1 | 0 % | 1 |
| Descent II | DXXRebirth_d2 | 600 | 442 | 74 % | 300 |
| Descent | DXXRebirth_d1 | 2700 | 1 | 0 % | 1 |
| Doom - SIGIL II | CrispyDoom_sigil2 | 2400 | 146 | 6 % | 145 |
| Doom - SIGIL | CrispyDoom_sigil | 2400 | 146 | 6 % | 146 |
| Doom II - Master Levels | CrispyDoom_master | 2400 | 298 | 12 % | 210 |
| Doom II - No Rest for the Living | CrispyDoom_nerve | 2400 | 296 | 12 % | 209 |
| Doom II | CrispyDoom_doom2 | 2400 | 296 | 12 % | 209 |
| Doom | CrispyDoom_doom | 2400 | 146 | 6 % | 146 |
| Duke Nukem 3D | EDuke32_DN3D | 2700 | 26 | 1 % | 18 |
| Dune II | ECWolf_DUNE2 | 300 | 272 | 91 % | 272 |
| Electric Highways | EDuke32_EHIGHWAYS | 2700 | 121 | 4 % | 22 |
| Extreme Paintbrawl | EDuke32_PAINTBRAWL | 2700 | 26 | 1 % | 18 |
| Fate | jfSW_FATE | 2700 | 0 | 0 % | 0 |
| Final Doom - Plutonia Experiment | CrispyDoom_plutonia | 2400 | 297 | 12 % | 209 |
| Final Doom - TNT Evilution | CrispyDoom_tnt | 2400 | 298 | 12 % | 210 |
| Freedoom - Phase 1 | CrispyDoom_freedoom1 | 2400 | 145 | 6 % | 145 |
| Freedoom - Phase 2 | CrispyDoom_freedoom2 | 2400 | 297 | 12 % | 210 |
| HL Blue Shift | Xash3D_BS | 2700 | 0 | 0 % | 0 |
| HL Opposing Force | Xash3D_OF | 2700 | 0 | 0 % | 0 |
| Half-Life | Xash3D_HL | 2700 | 2 | 0 % | 2 |
| Heretic | CrispyDoom_heretic | 2400 | 387 | 16 % | 210 |
| Hexen - Deathkings | CrispyDoom_hexdd | 2400 | 345 | 14 % | 209 |
| Hexen | CrispyDoom_hexen | 2400 | 345 | 14 % | 209 |
| Ion Fury | EDuke32_FURY | 2700 | 1 | 0 % | 1 |
| Liquidator | EDuke32_LIQUIDATOR | 2700 | 26 | 1 % | 18 |
| Moto Racer | none | 2700 | 2 | 0 % | 2 |
| NAM | EDuke32_NAM | 2700 | 17 | 1 % | 17 |
| Need for Speed SE | none | 2700 | 54 | 2 % | 9 |
| OutRun | ReNFS_OUTRUN | 2700 | 0 | 0 % | 0 |
| Plunder and Pillage | EDuke32_PLUNDER | 2700 | 26 | 1 % | 18 |
| PowerSlave (Exhumed) | NBloodD_EX | 300 | 107 | 36 % | 107 |
| Q2 Ground Zero | YQuake2_GZ | 2400 | 2 | 0 % | 1 |
| Q2 The Reckoning | YQuake2_RK | 2400 | 3 | 0 % | 1 |
| Quake - Dissolution of Eternity | ChocolateQuake_ROGUE | 2700 | 2 | 0 % | 2 |
| Quake - Scourge of Armagon | ChocolateQuake_HIPNOTIC | 2700 | 1 | 0 % | 1 |
| Quake II | YQuake2_Q2 | 2700 | 1 | 0 % | 1 |
| Quake | ChocolateQuake_QUAKE | 2700 | 1 | 0 % | 1 |
| Redneck Rampage Rides Again | NBloodD_RRRA | 2700 | 18 | 1 % | 18 |
| Redneck Rampage | NBloodD_RR | 1500 | 334 | 22 % | 290 |
| Rise of the Triad (Taradino) | jfSW_ROTTTARA | 900 | 640 | 71 % | 217 |
| Rise of the Triad (rottexpr) | jfSW_ROTT | 900 | 634 | 70 % | 218 |
| Rock'n Shaolin | jfSW_SHAOLIN | 2700 | 0 | 0 % | 0 |
| SW Twin Dragon | jfSW_TD | 2700 | 1 | 0 % | 1 |
| SW Wanton Destruction | jfSW_WT | 2700 | 0 | 0 % | 0 |
| Screamer 2 | OpenScreamer_S2 | 2700 | 44 | 2 % | 17 |
| Screamer | OpenScreamer_S1 | 2700 | 0 | 0 % | 0 |
| Shadow Warrior | jfSW_SW | 2700 | 0 | 0 % | 0 |
| SiN | none | 2700 | 1 | 0 % | 1 |
| Skilander | jfSW_SKILANDER | 2700 | 0 | 0 % | 0 |
| Smash TV | jfSW_SMASHTV | 2400 | 230 | 10 % | 30 |
| SoD Return to Danger | ECWolf_SD2 | 300 | 7 | 2 % | 7 |
| SoD Ultimate Challenge | ECWolf_SD3 | 300 | 7 | 2 % | 7 |
| Spear of Destiny | ECWolf_SOD | 300 | 8 | 3 % | 8 |
| Strife | CrispyDoom_strife | 1500 | 1060 | 71 % | 218 |
| TekWar | jfSW_TEKWAR | 0 | 0 | no pace line | 0 |
| Terminator Future Shock | jfSW_FSHOCK | 2700 | 0 | 0 % | 0 |
| Terminator SkyNET | jfSW_SKYNET | 2700 | 0 | 0 % | 0 |
| Turok | jfSW_TUROK | 1200 | 1199 | 100 % | 300 |
| WWII GI Platoon Leader | EDuke32_PLATOONL | 2700 | 26 | 1 % | 18 |
| WWII GI | EDuke32_WW2GI | 2700 | 26 | 1 % | 18 |
| Witchaven | jfSW_WHAVEN | 0 | 0 | no pace line | 0 |
| Witchaven2 | jfSW_WHAVEN2 | 0 | 0 | no pace line | 0 |
| Wolfenstein 3D | ECWolf_WL | 300 | 6 | 2 % | 6 |
| Zombie Crisis | EDuke32_ZOMBIECRISIS | 2700 | 17 | 1 % | 17 |

### Level starts at 1000 MHz (2026-12-21, `perftest.ps1`, 45 s standing at the start)

| Game, level | Late frames of 300, at 800 MHz | Late frames of 300, at 1000 MHz |
|---|---|---|
| NAM, E1L1 | 103 to 123 (2026-12-04) | 0 to 11 (0 in four of six lines) |
| Electric Highways, E2L11 | 146 / 113 (2026-12-09, after the CON fix) | 5 to 27 |
| Duke Nukem 3D, E1L1 | 0 | 0 |

Not run again: Turok in play (its title has every frame late at 1000 MHz too).


### Level starts at 1000 MHz: slow and unmeasured titles (2026-12-22)

Eight hybrid ports that the title-screen sweep of 2026-12-21 showed as slow (Dune II, Descent II, Strife, PowerSlave) or without any pace line (Witchaven, Witchaven II, TekWar, Corridor 8), measured again inside a level on the SS1, ARM clock 1000 MHz (`cpuinfo_cur_freq` 1000000 before and after every run). Each game was started from its menu entry, taken into a level, and the player left standing at the start. The pace lines (`MISTER_HYBRID_PACE=1`, one line per 300 frames) were read with the time each one appeared from the live run log `/tmp/<name>.log`. Counting starts at the first pace line seen after a screenshot showed the level and runs for about 45 s, so every counted line lies wholly inside the level. "Late" is the line's `later N` (frames that came more than one field after the frame before); frames per second is frames divided by the time between the first and the last counted line.

| Title (set) | Level, and how it was reached | Seconds | Pace lines | Frames | Late | Worst late of 300 | Frames per second | Note |
|---|---|---|---|---|---|---|---|---|
| Dune II (`ECWolf_DUNE2`) | House Ordos, first mission (map with the construction yard); virtual pad: Start skips the intro, A on "Play a Game", click on Ordos, left stick to "Yes", clicks through the briefing | 38.7 | 3 | 900 | 746 | 259 | 23.3 | Not a missed-deadline figure, see below the table |
| Descent II (`DXXRebirth_d2`) | Descent 2: Counterstrike, level 1; virtual pad through pilot, mission and level pages, Start skips the briefing movie | 45.3 | 9 | 2700 | 0 | 0 | 59.6 | Title: intro movie, 144 late in its one line |
| Strife (`CrispyDoom_strife`) | MAP02 (where a new game starts); virtual pad: New Game, skill, character slot 2 | 45.3 | 9 | 2700 | 0 | 0 | 59.6 | Title: story slide show, 219 late of 300 |
| PowerSlave (Exhumed) (`NBloodD_EX`) | Level 1, by the program's own `-1` argument ("Jumping to level 1..." in the log); started by a copy of the launcher that runs `pcexhumed` with the dispatcher's command line plus `-1` | 45.3 | 9 | 2700 | 0 | 0 | 59.6 | Title: intro movie and main menu, 91 to 300 late of 300; the virtual pad could not start a new game from the menu |
| Witchaven (`jfSW_WHAVEN`) | Level 1 (`level1`); virtual pad: A on "New Game" | 45.3 | 9 | 2700 | 0 | 0 | 59.6 | Title menu: 0 late |
| Witchaven II (`jfSW_WHAVEN2`) | Level 1 (`level1`); virtual pad: Start skips the intro video, A on "New Game" | 45.3 | 9 | 2700 | 0 | 0 | 59.6 | Title: 0 late |
| TekWar (`jfSW_TEKWAR`) | First mission (Marty Dollar), the station where it starts; virtual pad: Start twice past the intro videos, A on the mission, Start past the briefing | 45.3 | 9 | 2700 | 0 | 0 | 59.6 | Title and intro: 0 to 2 late |
| Corridor 8 (`jfSW_CORR8`) | Map 1 (`ABLEV1.MAP`), Allied side, first mission; virtual pad: Start, then A on each of five menu pages (`C8_MENULOG=1` for this run to see the pages) | 45.3 | 9 | 2700 | 0 | 0 | 59.6 | Title demo: 0 to 2 late; the new-mission menu pages: 280 late in one line |

For comparison, the level figures of 2026-12-21 at 1000 MHz: NAM 0 to 11 late of 300, Electric Highways 5 to 27, Duke Nukem 3D 0. Seven of the eight titles are at the full field rate in their first level with no late frame; what the sweep saw as slow were intro movies, slide shows and menus.

Dune II is the exception, and its figure needs care. OpenDUNE hands a frame to the core only when the picture has changed (`Video_DrawScreen()` returns at once when the screen is not dirty, `patch_opendune_perf.py`), so a quiet map produces about 23 frames a second and almost every one of them counts as "later". During the measurement the game used about 5 % of a processor (one `top` sample) and logged no `s_timer_count` warning after the one at start-up. That the late count here is unchanged picture rather than lost time is inferred from those three facts; it was not measured directly.

**Why Witchaven, Witchaven II, TekWar and Corridor 8 showed no pace lines in the sweep.** All four do print pace lines, at the title too (seen today in the live run log within the first 45 to 50 s of each). The lines never reached the log on the SD card, which is what the sweep read. A launcher keeps the game's output in `/tmp/<name>.log` and copies it to `/media/fat/logs/dnk/<set>/` only after the game has left. When the menu core is loaded, `danik_hybrid_ports.sh` sends SIGTERM to the launcher's process group and SIGKILL two seconds later if it is still there. These four games were still there, so the launcher was killed before its copy step: `/tmp/danik_hybrid_ports.log` has "had to kill the launcher of jfSW_WHAVEN / jfSW_WHAVEN2 / jfSW_TEKWAR / jfSW_CORR8" for the sweep (19:10, 20:19, 20:25, 20:26 on 2026-12-21) and again for each of today's four runs, and after today's runs the SD logs held only the "Game data in ..." line (45 to 47 bytes, 0 pace lines) while the live run logs held 30, 33, 50 and 36 pace lines. Why these programs take more than two seconds to exit was not looked into. A sweep that reads `/tmp/<name>.log` before it returns to the menu gets their lines.

### Dune II in play at 1000 MHz (2026-12-22)

Dune II (`ECWolf_DUNE2`, OpenDUNE) measured on the SS1 with the ARM clock at 1000 MHz, from the story intro into House Ordos' first mission, with a line the program now prints itself (`MISTER_DUNE2_STATS=1`: every 5 s the game ticks, video ticks, presents and what kind they were, draw and present times, the longest loop iteration) next to the pace lines (`MISTER_HYBRID_PACE=1`). One virtual pad drove the same course in every run: intro 28 s, Start, "Play a Game", Ordos, "Yes", the briefing, then on the map 27 s standing, 16 pointer strokes of 0.5 s across the map, 12 edge scrolls with the button held (the map is 14 tiles wider than the view, so the view runs from border to border), and one concrete slab built. The first stats line after each step of the course is left out (it straddles the step). "Before" is the same program with `MISTER_DUNE2_TIMER=0` (the old timer arithmetic), "after" is the program as installed; two runs after (the test build and the installed file, same md5), one before with this course and one earlier before-run with a shorter course that agrees with it.

**The game is not short of processor time.** It runs at its nominal speed in every scene: 60.0 game ticks and 60.0 video ticks a second (0.5000 video ticks per 120 Hz timer signal over each whole run, before and after), no `s_timer_count` warning after start-up, no `DSP_Play` conversion over 4 ms. It uses 9.1 % of a processor standing on the map and 11.8 % while the map scrolls (all threads; `perf` on the quiet map: 9 % of a processor, a third of it `memcpy` of the frame, an eighth the palette conversion in `Video_Tick`). A frame takes 0.3 to 0.65 ms to draw (2.8 ms at most) and 0.24 ms to hand over (2.3 ms at most): the present copies the frame and queues it for the library's thread on the second processor, it does not wait for the field. The longest loop iteration in any run was 4.9 ms and the longest video tick in play 3.4 ms, scene changes included.

**The pace line's "later" count is not lost time for this game.** OpenDUNE presents only when the picture or the palette changed. Standing on the map 23 frames a second reach the core and two thirds of them are palette steps only (the windtrap and selection colors change 10 and 15 times a second); in the menus 17, in the intro 6. The frames in between were never drawn because nothing had changed, and each one after such a pause counts as "later". Read the stats line for this game, not the pace line.

**What was uneven, and is fixed: the timer.** OpenDUNE's timers run from a 120 Hz signal, and it measured the time between two signals in whole milliseconds (8 or 9 ms for 8.33 ms). The video tick and the 60 Hz game tick are due at every second signal; with the rounded times they came after two signals or after three. A quarter of all video ticks came 25 ms after the one before, and the next one then 8 ms later. While the picture changed at every tick (pointer moving, map scrolling) frames were handed over 8, 17 or 25 ms apart, so some were replaced before the core showed them and some fields got none. `patch_opendune_perf2.py` takes the time between signals in microseconds and runs a timer at the signal nearest to its due time, carrying the remainder: the mean rates are exactly as before, and the ticks are 16.7 ms apart. The picture and the rules are untouched (the end screenshot of the before-run and of the installed build are identical in all 256,000 pixels).

| Scene (seconds counted) | Frames per second to the core, before / after | Palette-only frames | Video ticks over 20 ms after the one before, before / after | Presents under 12 / 12 to 21 / 21 to 29 ms after the one before, before | The same, after (two runs) | Pace lines in the scene, same field / next / later, before | The same, after | Longest loop iteration | Processor | Warnings |
|---|---|---|---|---|---|---|---|---|---|---|
| Story intro (20) | 5.8 / 5.8 | 13 % | 28.3 % / 0.2 % | 1 / 1 / 3 | 0 / 3 / 0, 0 / 3 / 0 | not counted | not counted | 0.9 ms | not sampled | one `s_timer_count = 2` at start-up in two of four runs |
| Main menu, house choice, mentat (30) | 16.8 / 17.2, 17.1 | 48 % | 26.5 % / 0.0 % | 21 / 64 / 60 | 0 / 121 / 0, 0 / 124 / 0 | 7 / 103 / 489 | 2 / 108 / 489, 1 / 110 / 488 | 3.6 ms | not sampled | 0 |
| Mission briefing (15) | 23.2 / 23.3, 23.0 | 71 % | 26.8 % / 0.0 % | 13 / 26 / 41 | 0 / 50 / 0, 0 / 43 / 0 | 5 / 54 / 241 | 1 / 43 / 256, 0 / 39 / 261 | 0.6 ms | not sampled | 0 |
| First Ordos mission, standing (20) | 23.3 / 23.2, 23.3 | 67 % | 28.5 % / 0.0 % | 26 / 29 / 73 | 0 / 61 / 0, 0 / 62 / 0 | 18 / 103 / 479 | 1 / 87 / 512, 3 / 79 / 518 | 2.1 ms | 9.1 % / 9.1 % | 0 |
| Pointer strokes across the map (10) | 47.7 / 48.0, 47.6 | 11 % | 27.9 % / 0.0 % | 116 / 179 / 127 | 0 / 413 / 0, 0 / 408 / 0 | 88 / 322 / 190 | 8 / 244 / 48, 5 / 250 / 45 | 2.1 ms | not sampled | 0 |
| Map scrolling border to border (25) | 39.4 / 39.4, 39.0 | 24 % | 26.6 % / 0.0 % | 193 / 311 / 244 | 0 / 697 / 0, 0 / 689 / 0 | 124 / 406 / 370 | 17 / 613 / 270, 17 / 393 / 190 | 1.9 ms | 11.9 % / 11.8 % | 0 |
| Building a concrete slab (10) | 23.7 / 23.6, 23.3 | 70 % | 28.2 % / 0.0 % | 12 / 28 / 51 | 0 / 48 / 0, 0 / 44 / 0 | 15 / 87 / 198 | 2 / 83 / 215, 2 / 77 / 221 | 2.8 ms | not sampled | 0 |

The frame rates of the strokes and the scrolling include the quarter second the pad rests between two strokes; inside a stroke a frame comes at every video tick (60 a second). The pace-line columns count the pace lines that ended inside the scene (300 frames each), so their sums differ from scene to scene and between runs; the "later" that remains after the fix is the pauses in which nothing changed. Longest time between two video ticks in play: 26 to 28 ms before, 18.4 to 19.6 ms after, with one of 29.5 and one of 31.0 ms in the last seconds of the two after-runs (6 and 3 ticks over 20 ms out of 10,830; cause not looked into).

**Found and left as it is.** At start-up one video tick takes 5.1 s (every run, before and after): the game's first present waits in the hybrid library until the core has handed the screen over. OpenDUNE then replays the game ticks it missed in one go (306 extra ticks, 75 a second averaged over the first 20 s), so whatever the intro shows first loses about 5 s of its time. Which picture that is was not looked at. A stall inside a timer callback also never prints the `s_timer_count` warning (the counter is cleared without the message), so "no warning" covers the game loop only; the stats line covers the video tick. Not reached with the virtual pad: a battle with explosions and units ordered to move.

**Reading the pace line for games that draw on change.** A program of this kind could tell the library that a tick had nothing to draw, so that the frame after the pause is not counted as late; until then such a title belongs in this table with its own figures (ticks apart, presents apart while the picture moves) and not in the "late of 300" columns.

### Alien Syndrome (Pinedra) on the SS1 at 1000 MHz (2026-12-22)

The port (`games/AlienSyndrome`, program `as_view`, 640x480 on the Pinedra core, runtime 0.5.83) measured with its own frame counter, 40 s a run, sound on. "Worst 2 s" is the slowest of the log's two-second intervals. Nobody has played these by hand; the play runs use the port's test autopilot (`AS_AUTOPILOT=1`, no damage, no time limit, strongest weapon), the boss runs a player standing in the boss room.

| Scene | Frames per second | Worst 2 s | Triangles a frame | Note |
|---|---|---|---|---|
| Stage 1, play | 58.3 | 54.2 | 9,046 | |
| Stage 2, play | 51.7 | 41.0 | 12,155 | 59.6 with the effects left out |
| Stage 3, play | 59.2 | 53.1 | 10,472 | |
| Stage 4, play | 51.1 | 38.3 | 12,674 | 59.4 with the effects left out |
| Stage 5, play | 56.2 | 50.2 | 10,009 | |
| Stage 6, play | 58.9 | 52.6 | 11,712 | |
| Stage 1 boss | 56.8 | | 19,361 | |
| Stage 2 boss | 59.4 | | 14,930 | |
| Stage 3 boss | 60.0 | | 13,142 | |
| Stage 4 boss | 59.2 | 56.3 | 12,767 | |
| Stage 5 boss | 57.1 | | 14,419 | |
| Stage 6 boss | 59.7 | | 13,431 | |
| Stage 7 boss | 48.4 / 49.0 | 44.2 / 47.3 | 16,490 | 58.7 without the boss's second (shine) passes |
| Stage 7 boss's death scene to the ending | 52.7 over 62 s | 44.8 | | 45 to 48 while the boss is on screen, 60 in the scene's quiet parts |
| Stage 2, standing at the start | 51.4 | | 21,021 | 49.7 without the two culls |
| Escape scene (34 s) | 55.8 | 36.4 | | the blast's six seconds 36 to 40; 60 after it |

What the runs showed:

- **The test autopilot bent the first play figures.** Its floor searches ran every game step and took 6 to 9 ms a step on the ARM (`AS_SPIKELOG=1`: in the slow frames "logic 15 to 20 ms, autopilot 12"). With the old search the same runs gave 45.8 (stage 2) and 46.7 (stage 4), and the very first table had 41.7 to 51.5 with frames of 50 to 68 ms. The searches' results are now kept while the cells asked for stay the same (`AS_AUTONOCACHE=1` for the old way); on the PC the autopilot plays the same line for line either way. Figures taken with the autopilot before this date are too low.
- **In play the effects are the rest of the cost** (blood sprites of hits and kills are the largest part by area, PC count): stages 2 and 4 reach 59.6 and 59.4 with `AS_DRAWSKIP=256`. Discarding effect pixels of zero alpha before blending (`AS_NOFXALPHATEST=1` turns it off) made no measurable difference on this GPU (45.3 against 45.4, 44.9 against 46.5, old autopilot).
- **Stage 7's fight:** drawing the boss before its room, sorting the room's solid runs and the culls (`AS_NOBOSSFIRST`, `AS_NOROOMSORT`, `AS_NOROOMCULL`, `AS_NOMODELCULL`) keep the picture and are worth about 1 frame per second (48.4 and 49.0 against 47.5). By leaving one thing out at a time (`AS_DRAWSKIP`): without the boss 60.0, without its second passes 59.2, without the room 57.2, without the player models 59.2, without effects 49.7, without the HUD 50.2. Leaving out the boss's second passes as the bosses of stages 1, 3 and 5 already do on the MiSTer gives 58.7 but changes the picture; not applied.
- **Escape blast:** the MiSTer's lighter blast (half the sprites, `AS_FULLFX=2` for the one before, `AS_FULLFX=1` for the original's full count) runs its six seconds at 36 to 40 against 31 to 36 before and far below that with the full count (44.2 over the whole scene, one interval at 6.7). The time is in the buffer swap (22 ms of a 26 ms frame), that is, the GPU filling about three screens of added blending.
- Processor use of the menu program under a game (MiSTer_ConsoleMode main thread: 100 % of processor 1 at the menu, 57 % under the game) is by design of its polling loop and was left alone.

Decided by Jess the same evening and measured again (40 s each, same runs):

- **Stage 7 boss room without the second passes on the MiSTer** (as bosses 1, 3 and 5; `AS_MATFXALL=1` draws them): the fight runs 59.7 (worst 2 s 58.0) against 48.3 with them. The boss loses its shine layer.
- **Half the blood sprites at full alpha** for hits and "into pieces" deaths on the MiSTer (`AS_FULLFX=2` for the full count): stage 2 play 52.3 against 51.2, stage 4 play 51.9 against 51.4, that is, about 1 frame per second, within the spread between runs. The blood sprites are therefore not what holds stages 2 and 4 at 51; what does among the effects (floor marks, shots, explosions) is not yet split up.
- Stage 1 play with the starting weapon: 59.7 (worst 2 s 56.5).

#### Dune II: the start-up wait is no longer replayed as game ticks (2026-12-22, addition)

The 5.1 s video tick at start-up (the game's first present waits in the hybrid library until the core has handed the screen over) was followed by OpenDUNE running the 306 game ticks of that time in one go. With the stats line on, the program now also logs the start and the end of every animation step, which shows what that cost. The intro's first step is 2 s of black before the title (120 ticks). It had just begun when the wait started and was over, with 307 ticks, when the wait ended: the title animation started the moment the screen was handed over. The text step after the title then ran 4.25 s instead of its 5.0 s (why that step and not another was not looked into). No picture of the intro was skipped; what was lost is the black lead-in and 0.75 s of that text step.

`patch_opendune_perf2.py` now leaves the time of a stalled timer callback out of the game's clock: a callback that takes over 100 ms has its whole time taken off the next signal's time. The bound is 30 times the longest callback measured in play (3.4 ms) and a fiftieth of the wait it is meant for, so nothing in play reaches it; every shorter delay is caught up exactly as before. `MISTER_DUNE2_STALL=0` replays as before. Same course as above, same program for both columns (the switch off, then on), and the installed file as a second run with the rule on:

| At start-up | Replayed (`MISTER_DUNE2_STALL=0`) | Not replayed (test build) | Not replayed (installed) |
|---|---|---|---|
| The stalled video tick | 5101 ms | 5102 ms | 5090 ms |
| Game ticks per 120 Hz signal over the whole run | 0.5134 (11,739 / 22,864: 306 extra) | 0.5001 (11,434 / 22,864) | 0.5000 (11,434 / 22,866) |
| Step 0, black before the title (planned 2.0 s, 120 ticks) | 5.10 s, 307 ticks: all of it inside the wait | 7.08 s, 120 ticks: the wait, then 2.0 s | 7.07 s, 120 ticks |
| Step 1, title animation `INTRO1` (planned 4.5 s) | 4.42 s, 265 ticks | 4.42 s, 265 ticks | 4.42 s, 265 ticks |
| Step 2, text (planned 5.0 s) | 4.25 s, 255 ticks | 5.02 s, 301 ticks | 5.02 s, 301 ticks |
| Step 3, `INTRO2` (planned 8.0 s) | 7.86 s, 471 ticks | 7.86 s, 471 ticks | 7.86 s, 471 ticks |
| Step 4 (planned 2.0 s) | 1.25 s, 75 ticks | 1.25 s, 75 ticks | 1.25 s, 75 ticks |
| Screenshot 2.7 s after the wait | the title "DUNE II" turning in | black | black (8 pixels of the title's first frame) |

Play is unchanged. Standing on the map: 23.2 / 23.1 / 23.0 frames a second to the core, no video tick over 20 ms after the one before, presents under 12 / 12 to 21 / 21 to 29 ms apart 0 / 63 / 0, 0 / 55 / 0 and 0 / 61 / 0, 9.2 / 9.1 / 9.3 % of a processor. Map scrolling: 39.7 / 39.0 / 39.4 frames a second, 0 / 714 / 0, 0 / 682 / 0 and 0 / 704 / 0, pace lines same field / next / later 10 / 633 / 257, 7 / 635 / 258 and 8 / 635 / 257, 11.8 / 11.7 / 11.7 % of a processor. Pointer strokes: 0 / 413 / 0, 0 / 418 / 0 and 0 / 420 / 0. Sixty game ticks and sixty video ticks a second in every scene, video ticks at most 18.8 ms apart in play (one of 26.0 and one of 22.4 ms in the last seconds of the two runs with the rule on, as in the table above), longest loop iteration 3.9, 4.0 and 5.3 ms. The end screenshots show the same scene; they differ in where one infantry figure stands (124 to 344 pixels) and, in two of the four runs compared (one with the switch off, one with it on), in the view having ended two tiles further down, which is the pad course and not the program.

Not tried: a present that waits in the library during play (if opening the core's menu makes it wait, the game now stands still for that time instead of running the missed ticks at once afterwards; inferred from the code, not tested).

Later the same evening (WindyCityJess's decisions after seeing the figures): Alien Syndrome draws the full blood sprite count again (half of it had gained about 1 frame per second); the stage 7 boss room stays without second passes. Dune II's rule "the start-up wait is not replayed" is off unless `MISTER_DUNE2_STALL=1`: with it the title came 7 s after the start instead of 5 s, and no picture of the intro is lost without it; the even timers stay on.

## Leaving on the quit event (2026-12-23)

Witchaven, Witchaven II, TekWar and Corridor 8 never read the engine's quit event (TekWar only in two screens), so when the menu core was loaded they played on until the launcher's SIGKILL, and the run log's last lines (the pace lines among them) never reached the SD card. Measured on the SS1 at 1000 MHz with the old programs: still running 6 s after a SIGTERM, the main thread at about 100 % of a processor; the daemon's kill came 2.5 s (TekWar, Corridor 8), 4.5 s (Witchaven) and 8.4 s (Witchaven II) after its stop line (its 20 waits of 0.1 s stretch under that load). Each game now takes its own way out on the quit event (`patch_whexit.py`, `patch_wh2exit.py`, `patch_tekexit.py`, `patch_c8exit.py`).

| Title | Before | After: bare SIGTERM, game / launcher gone | After: menu load command to game gone, in play |
|---|---|---|---|
| Witchaven | killed 4.5 s after the daemon's stop | 0.27 / 0.37 s | 0.97 s and 1.13 s |
| Witchaven II | killed 8.4 s after | 0.23 / 0.37 s | 2.91 s and 1.55 s |
| TekWar | killed 2.5 s after | 0.16 / 0.25 s | 0.90 s |
| Corridor 8 | killed 2.5 s after | 0.06 / 0.14 s | 0.77 s |

No "had to kill" line in any run after the change; the SD logs are complete; `whaven.ini`, `pref.dat` and `tekwar.ini` are byte-identical after an exit. Not tried: an exit during a level load, a film or a menu. Witchaven II's first run (2.91 s) was still inside the daemon's limit; why it was slower than the second was not found. The same symptom shows in the daemon's log for `jfSW_ROTT` and `jfSW_ROTTTARA` (Rise of the Triad, another engine): not looked into. Descent II and the other fast titles leave because they notice the core is gone, before any signal.

## Dune II in a small fight at 1000 MHz (2026-12-23)

Only a small fight could be reached by the virtual pad (Ordos mission 1: two trikes against a Harkonnen trooper, then three soldiers firing on the player's own construction yard; the set has no saved game). A large battle (many units, rockets, vehicle explosions) is still unmeasured.

| Scene | Game / video ticks per s | Video ticks over 20 ms apart | Presents per s | Draw mean / max ms | Present mean / max ms | CPU |
|---|---|---|---|---|---|---|
| Two trikes attack a trooper | 59.96 / 59.96 | 0 | 34.9 | 0.41 / 1.03 | 0.25 / 2.28 | 12.2 % |
| Three soldiers firing, no input | 59.97 / 59.97 | 0 | 22.9 | 0.59 / 2.73 | 0.25 / 2.31 | 9.7 % |
| The same with edge scrolling | 59.97 / 59.97 | 0 | 44.9 | 0.34 / 1.05 | 0.24 / 1.33 | 13.2 % |

Correction to the 2026-12-22 start-up figure: started through the menu entry, the title animation begins 7.9 and 8.6 s after the program starts (about 10.5 s after the core's load command), not 5 s; the 5 s was measured with the core already loaded before the program started. Outside the measured scenes two stretches lost video ticks (211 to 297 per 5 s instead of 301) while game ticks held 300: other jobs were reading the SD card at the time; cause not shown. D-pad and right-stick scrolling moves one tile per press and does not repeat while held.


## Alien Syndrome: the effects pass by kind (2026-12-23)

Which kind of effect holds stage 2 and stage 4 play at about 51 frames per second (without the whole effects pass: 59)? Test switch `AS_FXSKIP=<bits>` leaves one part of the pass out. SS1 at 1000 MHz, 40 s runs, the test autopilot with weapon 5, the same chance seed, the baseline three times per stage. The logic is the same in every run; only the drawing differs.

| Left out | Stage 2 fps | Stage 4 fps |
|---|---|---|
| Nothing (three runs) | 50.6, 53.2, 51.7 | 51.1, 52.1, 51.4 |
| The whole pass (1023) | 59.6 | 59.4 |
| Blended particles: blood, smoke (8) | 56.3 | 55.6 |
| Floor marks (4) | 55.6 | 53.5 |
| Added particles (16) | 54.3 | 53.0 |
| Enemy shots (128) | 54.0 | 51.6 |
| Debris, numbered buffers, thin lines (32) | 53.5 | 50.6 |
| Blob shadows (1) | 53.3 | 52.1 |
| Player shots (2) | 53.1 | 52.0 |
| Bursts of the fx list (64) | 53.0 | 51.9 |
| Auras, cure (512) | 52.3 | 50.3 |

The baseline varies by about 2.5 frames per second from run to run, so only two rows stand clear of it: the blended particles (about 4 more) and the floor marks (about 2 to 4 more). No single kind is the cause; the cost is the sum of the blended area of all of them (the earlier test with half the blood sprites gained about 1). A first batch the same night is not used: other jobs ran on the SS1 alongside it and the SS1 restarted during it.

