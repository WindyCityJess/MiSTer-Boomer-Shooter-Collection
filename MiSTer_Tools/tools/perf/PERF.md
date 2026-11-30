# Frame rates on the SS1 (MiSTer hybrid cores)

The measure: the hybrid core's diagnostic report. While a game runs, open the OSD and pick *Save Diagnostic
Report* (the last line); the core writes `games/dnk/diagnostics/<Engine>_<date>_<time>.zip` with the last 60
seconds, one row a second (`pacing.csv`: frames, frames shown twice = a frame that missed its field, so the
picture stutters, frames never shown, the game thread's CPU, CPU0/CPU1, audio underruns, music, mode, OSD open).
The record is always on, nothing to switch on first. Summaries:
`python "IonFury\games\dnk\dnk-IonFury\build-tools\perf_report.py" --perf MiSTer_Tools	oolsperfPERF.md <zip>...`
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

- 2026-11-24 `IonFury\games\dnk\dnk-IonFury\build-tools\eduke32.lto` (md5 442d08b3, 4.26 MB against the shipped 5.20 MB): the Duke-family engine built with LTO=1 (whole-program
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
