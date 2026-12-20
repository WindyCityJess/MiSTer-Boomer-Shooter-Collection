# Alien Syndrome (PS2): stage 4 regular enemies (the Spitters)

How the regular enemies of stage 4 are spawned and how they behave, read from the decompiled listing
(`data/ghidra/annotated`), the tables in `AS.ELF` and the unpacked files. This document only says what
differs from [logic_enemies_stage0.md](logic_enemies_stage0.md),
[logic_enemies_stage1.md](logic_enemies_stage1.md), [logic_enemies_stage2.md](logic_enemies_stage2.md) and
[logic_enemies_stage3.md](logic_enemies_stage3.md); the enemy ids, the placement record, the enemy control
task, the wave function, the model pools, the node and per-enemy block "B" layouts, the states,
`hdAsEnemyApplyHits`, the push helpers and the sound table are described there and are the same here. Same
conventions: **[H]** the code or data shows it directly, **[M]** mechanics shown and meaning inferred, **[L]**
a guess that fits; `(0x......)` is the function a claim comes from. "dt" is the frame scale (about 1.0 per
1/60 s frame, times the enemy time scale). All speeds and timers are per 1/60 s frame. Everything marked [H]
was read in the listing or in the data; nothing here was verified by running the game. The stage 4 boss
(Boss04) is not covered.

## What a port needs

| Item | Value |
|---|---|
| Enemy kinds in stage 4 | SpitAA (id 0x29, path walker), SpitAB (id 0x2A, the same creature running free: it charges in a straight line), SpitB (id 0x2B, a stationary thing that stays hidden until a player comes near, then lobs shells), Spitter Gen (id 0x2C, an invisible task that makes SpitAB at 13 fixed points) |
| Projectiles | only SpitB's shell, a `VFXND_EnmBullet_Parabola` effect (not an enemy node, cannot be shot). Neither SpitterA kind shoots or spits |
| Path walkers | exactly 21 SpitAA, one per spline `STAGE04.FBC/Path.fbc/0000.spl`..`0020.spl`, created once, never respawned; only the 5 nearest to the players have a model and move |
| SpitB | exactly 21, at fixed points from a table in the program, created once, never respawned; only the 5 nearest have a model and act |
| Wave spawner | same timer and chance as stage 0 (first try after 300 frames; then every 60 / 30 / 15 / 0 frames; chance 60 / 80 / 90 / 99 %). The screen point is drawn **anywhere inside the screen enlarged by 128 pixels on every side**, not on an edge. One SpitAB per success |
| Generator | 13 points, each with its own timer of 120..240 frames; when a timer ends and the nearest player is within 800 units of that point, one SpitAB appears there |
| Live caps (model pools) | SpitAA 5, SpitAB 5 (shared by the wave spawner and the generator), SpitB 5 |
| Hit points | SpitAA 2.0, SpitAB 2.0, SpitB 20.0; difficulty 3: 0.001 for all |
| Collision radius | SpitAA 64, SpitAB 128, SpitB 128 |
| Center height | SpitAA and SpitB y = 100; SpitAB y = 64; models drawn at y = 0 |
| Speed | SpitAA 12 per frame along its spline; SpitAB 12 per frame straight ahead; SpitB does not move |
| Contact damage | SpitAA 10 (test distance 71.1), SpitAB **34** (128.7), SpitB 10 (128.7) |
| SpitAB steering | none: heading set once toward the nearest player when it is created; re-aimed at the nearest player only when it runs into a wall or door |
| SpitB wake-up | nearest player within 640 units: emerges (90 frames), then waits; it never hides again |
| SpitB shot | first try 120 frames after emerging, later tries every 180..300 frames; needs the nearest player within 960 units and a clear line; shell lands after 86 frames on the spot where the player stood, 32 damage within 167.5 units (3D) of the landing point |
| Score | 200 per kill for all three |
| Despawn | SpitAB is removed without effect when more than 2000 units (x, z) from the players' average position; the others never |
| Animation speed | 0.5 authored frame (24 per second in the file) per game frame for all three |
| Model scale | SpitAA and SpitAB 20.0 uniform; SpitB 1.0 (never set) |
| Sounds (bank 2 slots) | 0x49 hit (SE044.vag), 0x38 killed (SE027.vag), 0x31 shell fired (SE020.vag), 0x3D shell landing (slot empty in bank 2) |
| Drops | none |

## 1. Spawning

### Type table and ids [H] (table `0x3A26E0`, 48-byte records, `0x191960`)

| Id | Table index | Routine | Table name | Stats name | Word 9 (extra work) |
|---|---|---|---|---|---|
| 0x28 | 37 | empty | - | - | - |
| 0x29 | 38 | `Enemy38_SpitterA_proc` 0x17F6B0 | "SpitterA proc" | "SpitAA" | 0x2800 |
| 0x2A | 39 | `Enemy39_SpitterA_proc` 0x17EE70 | "SpitterA proc" | "SpitAB" | 0 |
| 0x2B | 40 | `Enemy40_SpitterB_proc` 0x17E270 | "SpitterB proc" | "SpitB" | 0x2800 |
| 0x2C | 41 | `Enemy41_SpitterGen_proc` 0x17DF40 | "SpitterGen proc" | (none) | 0 |
| 0x2D | 42 | `Enemy42_hdAsBoss04Proc` 0x174B30 | boss, not covered | - | 0 |
| 0x2E | 43 | empty | (a model-only id of the boss room) | - | - |

The two "SpitterA proc" entries are two behaviors of one creature: id 0x29 is one task that owns the 21 path
walkers, id 0x2A is one task per free-running Spitter. Nothing else belongs to the stage [H]: id 0x2A is
created only by the wave spawner `0x1800F0` and by the generator (grep of the listing for the template
`0x2D5EBC`); ids 0x29 and 0x2B are created only by their own routines; nothing creates another enemy id in
these four routines. The boss room tables hold only the boss: pools `0x2D3E10[4]` = `0x3A13E0`: ids 0x2D x 1,
0x2E x 10; placements `0x2D3E50[4]` = `0x3A17B0`: one record, id 0x2D at the origin [H].

### Placement records (table `0x2D3E30[4]` = `0x3A1E50`) [H]

| # | Id | Position x, y, z | Rotation | Words 8-10 | Word 11 |
|---|---|---|---|---|---|
| 0 | 0x29 | 0, 0, 0 | 0, 0, 0 | 1, 1, 1 | 0 |
| 1 | 0x2B | 0, 0, 0 | 0, 0, 0 | 1, 1, 1 | 0 |
| 2 | 0x2C | 0, 0, 0 | 0, 0, 0 | 1, 1, 1 | 0 |

The list ends with id 0x3C; words 1 and 12-14 are 0. Each record only starts one task; none of the three
routines reads its record. All real positions come from the path splines (SpitAA) and from two tables in the
program (SpitB, generator), below.

What each task does [H]:

- Record 0, `Enemy38_SpitterA_proc`: its own node gets id 0x29, state 0x12 and flags `0x3F` (never hit, never
  drawn, skipped by the pool logic); it creates and updates the 21 SpitAA walkers (section 3).
- Record 1, `Enemy40_SpitterB_proc`: the same kind of owner node (id 0x2B, state 0x12, flags `0x3F`); it
  creates and updates the 21 SpitB (section 5).
- Record 2, `Enemy41_SpitterGen_proc`: the generator (section 6).

### Model pools (table `0x2D3DF0[4]` = `0x3A11E0`) [H]

| Model index | Id | Instances | Model file |
|---|---|---|---|
| 0 | 0x29 SpitAA | 5 | `enm04AA.dff` |
| 1 | 0x2A SpitAB | 5 | `enm04AB.dff` (byte-identical to `enm04AA.dff`) |
| 2 | 0x2B SpitB | 5 | `enm04B.dff` |

Three records (the next address, `0x3A1210`, is stage 5's table). `hdAsEnemyCtlProc` calls
`0x192A70(0x29, 0)` and `0x192A70(0x2B, 2)` each frame for stage 4 (not during the boss fight, game flag
`0x1000`) [H] (0x191BA0): of the nodes with id 0x29, the 5 nearest to the players' average position have a
model instance and all others give theirs back; the same for id 0x2B with model 2. The owner nodes are
skipped (flag `0x10`). SpitAB instances are taken and returned by its own task.

### SpitAA start points: the 21 path splines [H] (`STAGE04.FBC/Path.fbc`, container order = file number)

Walker `i` is bound to path record `i`. All 21 splines are closed (type 2), every point has y = 1.0, and the
segments of one spline are equally long. "Start" is control point 0, where the walker stands until it gets a
model.

| # | Points | Start x, z | Segment | Loop length | x range | z range |
|---|---|---|---|---|---|---|
| 0 | 4 | -1118, -592 | 240 | 960 | -1118 | -592..-112 |
| 1 | 12 | 898, 867 | 240 | 2880 | 418..1138 | 387..1107 |
| 2 | 10 | -2504, -2819 | 160 | 1600 | -2504..-2117 | -2819..-2545 |
| 3 | 8 | -1247, -1770 | 160 | 1280 | -1520..-1134 | -1770..-1383 |
| 4 | 10 | 2052, -2433 | 160 | 1600 | 1939..2325 | -2433..-2047 |
| 5 | 8 | 1471, -1891 | 160 | 1280 | 1358..1744 | -1891..-1505 |
| 6 | 8 | -2984, -1194 | 200 | 1600 | -2984..-2584 | -1194..-794 |
| 7 | 8 | -3200, -1002 | 200 | 1600 | -3200..-2800 | -1002..-602 |
| 8 | 8 | -3500, 410 | 200 | 1600 | -3500..-3100 | 410..810 |
| 9 | 8 | -2796, 594 | 240 (closing 244) | 1924 | -2796..-2310 | 351..834 |
| 10 | 8 | -1596, 919 | 280 (closing 284) | 2244 | -1877..-1314 | 919..1483 |
| 11 | 4 | -113, 1575 | 240 | 960 | -113..367 | 1575 |
| 12 | 8 | 2139, 1858 | 160 | 1280 | 2026..2412 | 1858..2244 |
| 13 | 4 | 3083, 2508 | 240 | 960 | 3083 | 2028..2508 |
| 14 | 4 | 2623, 2260 | 240 | 960 | 2623 | 2020..2500 |
| 15 | 10 | 2212, 740 | 180 | 1800 | 2212..2519 | 305..740 |
| 16 | 4 | 2603, 225 | 240 | 960 | 2603..3083 | 225 |
| 17 | 4 | 3501, -473 | 220 | 880 | 3061..3501 | -473 |
| 18 | 4 | 2794, -603 | 290 | 1160 | 2504..3084 | -603 |
| 19 | 4 | 3410, -987 | 240 | 960 | 2930..3410 | -987 |
| 20 | 4 | 3100, -1230 | 210 | 840 | 2680..3100 | -1230 |

The 4-point splines are back-and-forth lines (all points on one line), as in stage 0. A loop takes
`loop length / 12` frames, 70 to 240 frames [M, arithmetic]. From the player start (10, 230) the nearest
start points are #1 at 1093, #11 at 1350 and #0 at 1396 units [M, arithmetic].

### SpitB positions (table `0x2D5FE0`, 21 pairs x, z) [H] (0x17E270)

| # | x, z | # | x, z | # | x, z |
|---|---|---|---|---|---|
| 0 | -3000, -2200 | 7 | 200, -2600 | 14 | -2200, 1800 |
| 1 | -3200, -450 | 8 | 1200, -1800 | 15 | 200, 2200 |
| 2 | -2900, 400 | 9 | 1700, -2200 | 16 | 1600, 2200 |
| 3 | -1600, -2000 | 10 | 2200, -1600 | 17 | 1400, 1800 |
| 4 | -1400, -1800 | 11 | -600, 1200 | 18 | 3000, 800 |
| 5 | 0, -3000 | 12 | -1100, 1200 | 19 | 2800, 600 |
| 6 | 800, -3000 | 13 | -1800, 1400 | 20 | 2800, -800 |

Rotation: yaw = a random 0..360 degrees per SpitB, set once; it never turns. Nearest to the player start:
#11 at 1146, #12 at 1474, #15 at 1979 units [M, arithmetic], so none is awake at the start.

### Generator points (table `0x2D6090`, 13 pairs x, z) [H] (0x17DF40)

| # | x, z | # | x, z | # | x, z |
|---|---|---|---|---|---|
| 0 | -2650, -1850 | 5 | 1400, -1200 | 10 | 3400, 700 |
| 1 | -1900, -2450 | 6 | -3300, 850 | 11 | 400, 3000 |
| 2 | -1000, -3200 | 7 | -2100, 300 | 12 | 1100, 3200 |
| 3 | -500, -1450 | 8 | -1400, 2000 | | |
| 4 | 800, -1400 | 9 | 1200, 1600 | | |

Nearest to the player start: #3 at 1756, #4 at 1811, #9 at 1815 units, all outside the 800-unit range
[M, arithmetic].

### The wave function in stage 4 [H] (0x192570)

Timer, chance, floor test, wall test and return value are as in stage 0. Two things differ:

1. **Screen point.** For stage 4 only, no edge is drawn. Instead
   `x = 320 + r1 * 448`, `y = 240 + r2 * 368` with `r` = `(rand % 2000 - 1000) * 0.001`, a random -1.0..0.999.
   So x is uniform in -128..768 and y in -128..608: any point of the 640 x 480 screen or of the 128-pixel
   band around it. About half of the points (640 x 480 of 896 x 736 = 47 %) are on the visible screen
   [M, arithmetic]. The other steps are unchanged: the point is unprojected onto the floor (no floor: no
   spawn), its y is replaced by the y of the players' average position, and no wall or door may lie between
   it and the players' average position.
2. **Spawner** `0x1800F0(point)`: if a SpitAB model is free (`0x191A50(0x2A)`):
   `0x1917C0(0x2A, template 0x2D5EBC, stats 0x2D5DB8, animation 1, loop)`, position = the point, rotation
   (0, 0, 0); then `0x152DA0(64, 64, point)` (the point is on screen or within 64 pixels of it; 64 is half
   the template radius): yes -> state 7 (emerging), no -> state 0 (already running). With no free model
   nothing is created and the timer still restarts. No chance split: it is always SpitAB.

So in stage 4 the wave enemies mostly come up out of the floor in plain view, with a clear line to the
players, instead of walking in from outside the screen. About 71 % of the screen points
(768 x 608 of 896 x 736) give state 7 [M, arithmetic].

## 2. Shared data for stage 4

### Templates and stats [H]

| Stats / template | Name | Hit points | Second | Speed | Radius | Score |
|---|---|---|---|---|---|---|
| `0x2D5D80` / `0x2D5E30` | SpitAA | 2.0 | 2.0 | 12.0 | 64 | 200 |
| `0x2D5DB8` / `0x2D5EBC` | SpitAB | 2.0 | 2.0 | 12.0 | 128 | 200 |
| `0x2D5DF0` / `0x2D5F48` | SpitB | 20.0 | 20.0 | 12.0 (never used) | 128 | 200 |

The other stats words are as in stage 0 (1, state 0, 1.0, 10.0, resistance 0). Nothing varies by difficulty
except the 0.001 hit point rule `0x18CEB0`, which all three routines call for every enemy they own [H].
The same model is used for SpitAA and SpitAB, but SpitAB's collision radius is twice SpitAA's.

### Block B values set by the stage 4 routines [H]

| Offset | SpitAA | SpitAB | SpitB |
|---|---|---|---|
| `0x04` target, `0x30` distance | not used | target used only as a temporary | nearest player and its 3D distance, refreshed every frame |
| `0x1C` color | 255, 255, 255, 255 | the same | the same |
| `0x2C` effect size | 1.0 | 1.0 | 1.0 |
| `0x58` | not set | 160.0, -1.0 (filled in; `hdAsPlayersHitByCone` is never called) | not set |
| `0x60` hit description, word 1 (damage) | 10.0 | **34.0** | 10.0 |
| `0x90` animation event | not used | not used | type 0, frame 0.0 (never written, so the block's cleared value), done flag cleared when a shot starts |

### States used in stage 4

| State | SpitAA (walker) | SpitAB | SpitB |
|---|---|---|---|
| 0 | walking its spline | running | hidden |
| 1 | - | - | firing (attack animation) |
| 3 | dying | dying | dying |
| 4 | - | - | emerging |
| 5 | - | - | awake, waiting to fire |
| 7 | - | emerging | - |
| 0x11, 0x12, 0x13 | fading, finished, told to end (as in stage 0) | the same | the same |

The routines also test states 1, 2, 6 and 8 for the SpitterA kinds, but nothing enters them [H].

Animation-end callbacks [H]:

- `0x180030` (both SpitterA kinds): state 3 -> stop the attached effects, state 0x11. State 7 -> state 0,
  animation 1 started with a blend (`0x14C990(0, 1.0, model, 1, 0)`), loop mode, node flags `0x1 | 0x2 | 0x4`
  cleared.
- `0x17FF60` (SpitB): state 3 -> stop the attached effects, state 0x11. States 1, 4 or 5 -> state 5,
  animation 3 started with a blend, loop mode, node flags `0x2 | 0x4` cleared (they are never set for SpitB).
- The callbacks are also called at the end of an animation that is in loop mode: the emerging SpitAB plays
  animation 0 in loop mode and leaves state 7 only through the callback [M].
- `0x17C680`, which logic_enemies_stage3.md calls a Spitter callback, is not: its only user is
  `Enemy53_hdAsBoss06Proc` (grep of the listing) [H].

### Common pieces [H]

- Kill sound 0x38 for ids 0x29, 0x2A and 0x2B (`0x1911D0`). Effect color (`0x191290`) for the three ids:
  (180, 160, 160, 255).
- Hit and death handling by `hdAsEnemyApplyHits` as in stage 0: lockout, hit effect, sound 0x49, flash, 200
  points to the killing player, death effect, kill count, combo.
- No size wobble, no pit test, no push against other enemies (`0x18D080` is not called by any of the four
  routines). Only SpitAB tests walls.
- Animation step `0.5 * dt` for all three kinds (`0x14C0D0`).
- Dying: state 3 with the burn fade (`0x18E830`, 8 * dt) while a flame effect is attached; state 0x11:
  alpha -= 8 * dt, at 0 -> state 0x12 (about 32 frames).

## 3. SpitAA, the path walker (id 0x29, `Enemy38_SpitterA_proc` 0x17F6B0)

The same construction as the Pink Slime of stage 0 (one task, a block of 21 records of 0xAC bytes from the
task heap: node, last model seen, block B, callback argument) [H]. Only the differences are listed.

Start, per walker `i` = 0..20 [H]:

- A node without a task (`0x191720(0x29)`), node flag `0x1`, template `0x2D5E30`, stats `0x2D5D80`.
- Path record `i` (`*0x3E0168 + 0x18`, 0x18 bytes each): record `+4` (speed) = the node's speed 12.0; node
  position = the spline's control point 0.
- B: color 255, effect size 1.0, contact damage 10.0.
- A model instance if one is free (the first 5 walkers get the 5 instances; the pool logic hands them to the
  5 nearest on the first frame): added to the scene, animation 1, loop mode at speed 1.0
  (`0x14C8F0(1.0, model, 0, 0, 0)`), callback `0x180030`, model scale (20, 20, 20).
- `0x18CEB0` (difficulty 3).

Each frame, per walker, when not paused [H]:

- A newly assigned model (different instance from last frame, or an instance whose callback slot is empty):
  animation 1, loop, scale 20, callback.
- Animation advances by `0.5 * dt` (if it has a model).
- **State 0, only with a model**: `hdAsPathAdvance(dt, &p, path)`; yaw turns toward `p` by `0.15 * dt` of
  the angle difference (`0x18EDC0`); position = `p` with y = 100; `hdAsEnemyApplyHits`. On a kill: state 3,
  animation 2 from its start with a blend (`0x14C990(0, 1.0, model, 2, 1)`), "once".
  A walker without a model does not move and its hits are not applied.
- State 3 / 0x11 as in section 2; in either state the walker is finished at once (state 0x12) when it is off
  screen (node `+0x0C` = 0) or has lost its model.
- Contact: `hdAsEnemyBodyHitPlayers` with 10.0 damage while hit points > 0 (test distance
  `0.1 * 135 + 0.9 * 64` = 71.1).
- State 0x12: effects stopped, model returned, node unlinked and freed. A killed walker never comes back; the
  task ends when all 21 are gone or when its own node gets state 0x13 (boss phase).

Drawing [H]: model position = node position with y = 0; node y = 100; model rotation = node rotation; color
from B; a stretched blob shadow (`0x1B6E30`, sizes radius and 2 * radius = 64, 128, turned by the yaw) while
hit points > 0.

No attack other than contact, no wall, door or pit handling (the position comes only from the spline), no
distance removal [H].

| Item | Value |
|---|---|
| Count | 21, 5 active (nearest) |
| Hit points | 2.0 |
| Radius | 64 |
| Speed | 12.0 along the spline (`t += dt * step / (segment / 12)`) |
| Turn rate | 0.15 of the angle difference per frame |
| Contact damage | 10.0 |
| Animation | 1 = walk loop, 2 = death; step 0.5 |
| Scale | 20.0 |

## 4. SpitAB, the free runner (id 0x2A, `Enemy39_SpitterA_proc` 0x17EE70)

One task per enemy. Created by the wave spawner `0x1800F0` or by the generator, always through `0x1917C0`
with a pool instance, animation 1 and state 0 or 7 [H].

### Start [H]

- `0x18CEB0` (difficulty 3); node flag `0x1` cleared; block B cleared and filled (section 2): contact damage
  34.0.
- State 7 (emerging): node flags `0x1 | 0x4` set (not an obstacle, cannot be hit), animation 0 from its
  start, and the dirt burst `0x1801D0(position)` (below). State 0: animation 1.
- Model added to the scene; loop mode at speed 1.0 with callback `0x180030`
  (`0x14C8F0(1.0, model, 0, 0x180030, arg)`); model scale (20, 20, 20).
- Heading: `hdAsEnemyNearestPlayer(position)`; with a player the yaw is set straight to the direction of
  that player (`0x18EDC0` with rate 1.0, which adds the whole angle difference); with none the yaw is a
  random 0..360 degrees.

### Each frame, when not paused [H]

1. Removal: over 2000 units (x, z) from the players' average position (`0x18EE80`): hit list freed, state
   0x13, the task ends (`0x18D8E0`: model returned, node removed). No score, no effect. This is tested in
   every state, also while emerging.
2. Animation advances by `0.5 * dt`.
3. By state:
   - **7 emerging.** Stands still. Four extra shadow requests per frame of radius
     `128 * sin(pi * frame / length)` (frame and length of animation 0 from `0x14C360` / `0x14C220`), so the
     shadow under it swells and shrinks once while it comes up. Ends through the callback at the end of
     animation 0 (30 authored frames = 60 game frames): state 0, animation 1 with a blend, flags cleared.
     No hits, no contact damage in this state.
   - **0 running.** forward = (0, 0, 1) rotated about y by the yaw; position += forward * 12.0 * dt. The yaw
     is **not** changed here: there is no turning toward the player, no target tracking, no timer.
   - 3, 0x11: dying (section 2). There is no off-screen shortcut for this kind.
4. In states 0 (and 1, 6, never entered): `hdAsEnemyApplyHits`; on a kill state 3, animation 2 from its
   start with a blend (`0x14C990(0, 1.0, model, 2, 0)`), "once" (60 game frames, then the 32-frame fade).
5. Walls, in every state: `hdAsStageSphereHitWalls(0.5 * radius = 64, 0, position, 0, 1)` pushes it out of
   walls and doors (y kept). If it touched anything: a line test (`hdAsStageLineHitWalls`) from the position
   to position + forward * radius (128 units ahead). If that hits a wall:
   - position = hit point + wall normal * `0.51 * radius` (65.28), then the sphere push again;
   - `hdAsEnemyNearestPlayer(position)`: with a player the yaw is set straight to the direction of that
     player (rate 1.0); with none the forward vector is reflected on the wall normal (`Vec3Reflect`) and the
     yaw set to the reflected direction, wrapped to 0..360.

   If the sphere touched but nothing lies within 128 units straight ahead (it grazes a wall), it is only
   pushed out and keeps its heading, sliding along the wall.
6. Contact: `hdAsEnemyBodyHitPlayers` with **34.0** damage, in every state except 7, while hit points > 0
   (test distance `0.1 * 135 + 0.9 * 128` = 128.7).
7. Hit timers, flash, hit list freed.

So a SpitAB is a charger: it aims once at the nearest player (at creation, that is before the 60 frames of
emerging), runs straight through that point at 12 per frame, and corrects its aim only each time it hits a
wall head-on. If it misses and no wall stops it within 2000 units it is removed [M for the summary].

### Drawing and end [H]

- Every frame, also while paused: model position = node position with y = 0; node y = that + 64 (so the
  sphere center is at y = 64, not 100); model rotation = node rotation; color from B; a round shadow of
  radius 128 (`hdAsShadowRequest`) while hit points > 0.
- The task ends on state 0x12 (after the death fade) or 0x13 (distance, boss phase) through `0x18D8E0`.

### The dirt burst `0x1801D0(position)` [H]

Effect kind 3 (`VFXND_ScatterSprite`): texture `*0x3DFE6C`, second texture 0, 16 sprites, at the position,
direction (0, 0, 0), parameters `+0x50..+0x88`: 256, 320, 2, 4, 4, 8, 1.0, 2.0, 2.0, 1.0, 0, -10000, 128, 50,
60; color (0, 0, 0, 255), that is black. Used when a SpitAB starts in state 7 (at its node position) and
when a SpitB starts to emerge (at its x, z with y = 0; the argument was read from the machine code at
`0x17E844`, the decompiler dropped it). No sound.

| Item | Value |
|---|---|
| Hit points | 2.0 |
| Radius | 128 (wall sphere 64; contact test 128.7) |
| Speed | 12.0, straight |
| Contact damage | 34.0 |
| Emerging | 60 game frames, cannot be hit, does no damage |
| Animation | 0 = emerge, 1 = run loop, 2 = death; step 0.5 |
| Scale | 20.0 |
| Removal | 2000 units (x, z) from the players' average position |

## 5. SpitB, the hidden shell thrower (id 0x2B, `Enemy40_SpitterB_proc` 0x17E270)

One task owns 21 children, built like the path walkers (21 records of 0xAC bytes), plus five floats per
child on the task's stack: shadow size, shot timer, target x, y, z [H].

### Start, per child [H]

- A node without a task (`0x191720(0x2B)`), node flag `0x1` (not an obstacle), template `0x2D5F48`, stats
  `0x2D5DF0`; position = (table x, 135, table z); yaw random 0..360. State 0 (hidden).
- B: color 255, effect size 1.0, contact damage 10.0.
- A model instance if one is free: added to the scene, animation 2, loop mode (`0x14C8C0(1.0, model, 0)`),
  callback `0x17FF60`. No model scale is written (1.0).
- `0x18CEB0` (difficulty 3).

### Each frame, per child, when not paused [H]

1. Newly assigned model (the pool logic gave it one because it is among the 5 nearest):
   - state 0: the model is taken out of the scene (`0x14D250`, so a hidden SpitB is not drawn) and set to
     animation 2;
   - any other state: the model is put in the scene and set to animation 3;
   - loop mode, callback.
2. Animation advances by `0.5 * dt` (with a model).
3. B target = `hdAsEnemyNearestPlayer(position)`; B distance = the 3D distance to that player (`0x18EE30`).
   Every frame, with or without a model.
4. With a model and in state 1, 5 or 4: `hdAsEnemyApplyHits`; on a kill state 3, animation 1 from its start
   with a blend, "once" (45 authored frames = 90 game frames).
5. With a model, by state:
   - **0 hidden.** If there is a target and the distance is <= 640: state 4, model put in the scene
     (`0x14D2E0`), animation 2 from its start, dirt burst `0x1801D0` at (x, 0, z), shot timer = 120.
   - **4 emerging.** Shadow size += 8 * dt up to 160 (20 frames). Ends through the callback at the end of
     animation 2 (45 authored frames = 90 game frames): state 5, animation 3 with a blend.
   - **5 waiting.** Only while there is a target: shot timer -= dt. When it reaches 0: shot timer =
     `(3 + random 0..2) * 60` = 180..300 frames; then, if the distance is <= 960 and no wall lies between
     its position and the target's position (`0x18CCE0`, both ways): state 1, the target's position
     (`P + 0x3FC`) is remembered, the event's done flag is cleared, animation 0 from its start
     (`0x14CB50(0, model, 0)`, no blend). If a condition fails the next try is 180..300 frames later.
   - **1 firing.** Once, when the animation frame is >= the event frame (`0x18EB60`): the shell is created
     and sound `*0x3CE6AC` = 0x31 plays. The event frame is 0.0, so this happens on the first frame of
     state 1, the frame after the decision. Ends through the callback at the end of animation 0 (30 authored
     frames = 60 game frames): state 5, animation 3. The shot timer does not run in this state.
   - 3, 0x11: dying (section 2); in either state the child is finished at once when it is off screen or has
     lost its model.
6. Contact: `hdAsEnemyBodyHitPlayers` with 10.0 damage while it has a model and hit points > 0, in every
   state (test distance 128.7). Hit timers; flash (with a model).

It never returns to state 0: once awake it stays awake wherever the players go [H]. It does not turn (no
yaw write after the start), does not move, and has no wall or distance tests [H].

Timeline of one SpitB at dt = 1 [M, arithmetic]: player within 640 -> 90 frames emerging -> 120 frames
waiting -> shot (if within 960 with a clear line) -> 60 frames firing animation, during which the timer
stands still -> next shot 180..300 frames after that, so 240..360 frames between shots.

### Things that follow from the model rule [H for the mechanics, M for the consequences]

- A child without a model does nothing but refresh its target: it cannot wake, fire, take hits or do contact
  damage. With more than 5 SpitB nearer than others only the nearest 5 act.
- A child that loses its model while awake keeps its state and timer value; when it gets a model back in a
  state other than 0 it is shown with animation 3 and the next callback puts it in state 5.
- In state 0 hits are never applied, but the node has no "cannot be hit" flag, so player shots that cross an
  on-screen hidden SpitB's sphere (radius 128) are still caught by it (`hdAsEnemyHitByLine` 0x190CF0 only
  tests flag `0x4`, the on-screen flag and hit points > 0); the hit records are thrown away at the end of the
  frame. The same holds for a SpitAA walker without a model. Missiles can also pick them as targets (flag
  `0x2` is clear).
- The first five children (#0-#4) take the five instances at the start and are in the scene with animation
  2 until the pool logic moves the instances to the five nearest on the first frame; they are far from the
  start point.

### Drawing [H]

With a model, every frame: model position = node position with y = 0; node y = 100 (the 135 of the start
only lasts until the first frame with a model); model rotation = node rotation; color from B. In every state
except 0, while hit points > 0: four shadow requests of radius = the shadow size (0 while hidden, growing to
160 in the first 20 frames of emerging, then 160).

### The shell: `VFXND_EnmBullet_Parabola` (effect kind 0x10, 0x134FC0) [H]

The effect itself is described in logic_boss01.md (the stage 1 boss's mortar). SpitB's parameters:

| Field | Value | Meaning |
|---|---|---|
| `+0x10`, `+0x14` | `*0x3DFE64`, `*0x3DFE80` | textures (trail and marker; bursts) |
| `+0x18`, `+0x1C` | 1, 0x20 | counts for the trail effect |
| `+0x20` | description with word 1 (damage) = **32.0**, the other words 0 | |
| `+0x90` | the SpitB's node position (x, 100, z) | start; no bone or muzzle offset, the shell starts at the sphere center |
| `+0x9C` | the remembered target position with **y = 0** | landing point: where the nearest player stood when the shot was decided |
| `+0xA8` | (0, 0, 0) | trail drift direction |
| `+0x50..+0x6C` | 96, 128, -1, -2, 2, 8, 0.1, 1.0 | trail sprite parameters (`VFXND_DischargeSprite`) |
| `+0x70` | 20.0 | initial upward speed |
| `+0x74` | 0.5 | gravity per frame |
| `+0x78` | 100.0 | blast radius term |
| `+0x7C` | 0.5 | size factor of the launch and impact bursts |
| `+0xC0` / `+0xD0` | (180, 160, 160, 255) / (180, 160, 160, 0) | colors (from `0x191290`) |

What that gives [H for the code, M for the arithmetic]:

- The effect first counts the frames `n` of the vertical motion (`y += vy; vy -= 0.5` from y = 100 with
  vy = 20 until y is below 0): **n = 86**. Peak height 510 at frame 40.
- Each frame: x, z += `(target - start) / 86 * dt`; y += vy * dt; vy -= 0.5 * dt. The horizontal speed is
  the distance / 86: at most 11.2 units per frame (960 units), 7.4 at 640 units. No homing.
- When y falls below the target height 0 it is set to 0 and the shell lands:
  `hdAsPlayersHitBySphere(100, point, description)`: every active player with invulnerability timer <= 0
  whose position is nearer than `0.5 * 135 + 100` = **167.5** units in 3D gets 32.0 damage. The landing
  point is on the floor (y = 0) and the test uses the player's position `P + 0x3FC` with its height, so the
  horizontal reach is shorter than 167.5 (about 134 if the player's center is at y = 100) [M].
- At the landing: `hdAsSePlay(0x3D)`, a `VFXND_ScatterSprite` burst (sizes 128..160 = 256..320 * 0.5) and
  four floor splats (`0x1417A0`). A launch burst of the same size plays at the start.
- In flight: a square marker on the floor (y = 1) under the shell, half-size 56, growing more opaque as the
  shell comes down (alpha `255 - 192 * height fraction`), and three shadow requests of size 84.
- The shell cannot be shot, is not stopped by walls or doors, and ends at once without damage while an
  option attack runs (`0x18CDE0`, a player with P flag `0x8`).
- The enemy time scale multiplies its motion (the dt above).

| Item | Value |
|---|---|
| Count | 21, 5 active (nearest) |
| Hit points | 20.0 |
| Radius | 128 (contact test 128.7) |
| Wake range | 640 (3D, nearest player) |
| Fire range | 960 (3D) with a clear line |
| Shot timer | 120 after waking, then 180..300 |
| Shell | 86 frames, 32 damage, 167.5 units, lands on the target's position at decision time |
| Contact damage | 10.0 |
| Animation | 0 = fire, 1 = death, 2 = emerge, 3 = awake loop; step 0.5 |
| Scale | 1.0 |

## 6. Spitter Gen, the generator (id 0x2C, `Enemy41_SpitterGen_proc` 0x17DF40)

Not an enemy in the usual sense [H]: one task, no model, no template, no stats (hit points 0), node flags
`0x1 | 0x2 | 0x4` (not an obstacle, not a missile target, cannot be hit), node position at the origin. It is
invisible and cannot be destroyed, gives no score, and has no radius. It runs until its node gets state 0x13
(boss phase), then unlinks its node and ends.

- Start: 13 timers, one per point of the table `0x2D6090` (section 1), each
  `(2 + random 0..2) * 60` = 120..240 frames.
- Each frame, while game flags `0x9` (pause) and `0x100000` (stage starting) are clear: for each of the 13
  points: timer -= dt. When it is <= 0:
  - timer = a new random 120..240 frames (in every case);
  - point = (x, 0, z); `hdAsEnemyNearestPlayer(point)` must find a player, the 3D distance from the point to
    that player's position must be **< 800**, and a SpitAB model must be free (`0x191A50(0x2A)`);
  - then `0x1917C0(0x2A, template 0x2D5EBC, stats 0x2D5DB8, animation 1, loop)` at the point with rotation
    (0, 0, 0), state 7 if the point is on screen or within 64 pixels of it (`0x152DA0(64, 64, point)`), else
    state 0. The same code as the wave spawner `0x1800F0`.
- No line-of-sight test, no count of spawns, no sound, no effect of its own (the SpitAB makes the dirt burst
  itself when it starts in state 7).

Limits [H]: per point one SpitAB per 120..240 frames while a player is within 800 units; over the whole
stage at most 5 SpitAB alive (the pool, shared with the wave spawner). Because the point's y is 0 and the
player's position has its center height, the horizontal range is slightly under 800 [M].

## 7. Files in ZAKOST04.FBC

Container order [H] (fbc_list.py on the original file):

| Slot | Entry | Contents |
|---|---|---|
| 0 | `zako04Tex.rp2` | texture dictionary: `Monster5_Texture` (256 x 256, 8-bit), `Monster5-2_Texture` (256 x 256, 8-bit); as in stage 3 the file also holds a small clump (24 vertices, 12 triangles, 2 materials) after the dictionary, which the loader does not use [L] |
| 1 | `zako04A.fbc` | group 0 `Model.fbc`: `enm04AA.dff`, `enm04AB.dff`; group 1 `Anm.fbc`: `enm04A_00.anm`, `enm04A_01.anm`, `enm04A_02.anm` |
| 2 | `zako04B.fbc` | group 0 `Model.fbc`: `enm04B.dff`; group 1 `Anm.fbc`: `enm04B_00.anm` .. `enm04B_03.anm` |

Model handles in order (`0x193210`): 0 = `enm04AA`, 1 = `enm04AB`, 2 = `enm04B`; the pool table binds them
to ids 0x29, 0x2A and 0x2B, and the two SpitterA models share the animation set of `zako04A.fbc`.

Models [H] (rwchar.py info):

| Model | Id | Geometry | Texture |
|---|---|---|---|
| `enm04AA.dff` | 0x29 | skinned, 14 bones (vertices use bones 0-7), up to 3 weights per vertex; 328 vertices, 272 triangles, 1 material; bounds x -7.5..1.1, y -0.3..12.4, z -1.2..2.2 (about 250 units tall at scale 20) | `Monster5_Texture` |
| `enm04AB.dff` | 0x2A | the same file byte for byte (SHA-256 equal) | `Monster5_Texture` |
| `enm04B.dff` | 0x2B | skinned, 13 bones, up to 3 weights per vertex; 80 vertices, 38 triangles, 1 material; bounds x -10..10, y -148.9..294.4, z -18.1..127.1 at scale 1 | `Monster5-2_Texture` |

Animations (index in `Anm.fbc`; lengths from rwchar.py anim, converted to the 24-per-second timeline; game
frames at step 0.5) [H for lengths and indexes, M for the roles' names]:

| Index | File | Seconds | Frames (24/s) | Game frames | Used for |
|---|---|---|---|---|---|
| 0 | `enm04A_00.anm` | 1.250 | 30 | 60 | SpitAB emerging (state 7); its end starts the run. Not used by SpitAA |
| 1 | `enm04A_01.anm` | 1.250 | 30 | 60 | SpitAA walk and SpitAB run, looping |
| 2 | `enm04A_02.anm` | 1.250 | 30 | 60 | death (state 3), played once |
| 0 (SpitB) | `enm04B_00.anm` | 1.250 | 30 | 60 | fire (state 1); the shell leaves on its first frame; its end returns to state 5 |
| 1 (SpitB) | `enm04B_01.anm` | 1.875 | 45 | 90 | death (state 3), played once |
| 2 (SpitB) | `enm04B_02.anm` | 1.875 | 45 | 90 | emerging (state 4); also set while hidden (not drawn) |
| 3 (SpitB) | `enm04B_03.anm` | 1.250 | 30 | 60 | awake loop (state 5) |

Key counts: `enm04A_00` 14 nodes / 49 keys, `_01` 14 / 55, `_02` 14 / 85; `enm04B_00` 13 / 35, `_01` 13 / 42,
`_02` 13 / 50, `_03` 13 / 35. The only animation frame number tested by the stage 4 code is SpitB's event
frame 0; the emerging SpitAB reads the frame and length of animation 0 for its shadow.

## 8. Sounds [H]

| Id | Slot file (bank 2) | Used by |
|---|---|---|
| 0x31 (49) | `SE020.vag` | SpitB shell fired (`*0x3CE6AC`, gp - 0x7E44; 0x17E270). The same sample as the Yellow Ball of stage 0 |
| 0x38 (56) | `SE027.vag` | SpitAA, SpitAB or SpitB killed (`0x1911D0`, ids 0x29-0x2B) |
| 0x3D (61) | none: slot 61 is empty in `SE_BANK2.FBC` (it is `SE032.vag` in bank 3, the boss room bank) | shell landing (`0x134FC0`). In the stage itself this id has no sample, so the landing is probably silent [M] |
| 0x49 (73) | `SE044.vag` | any of the three hit by a shot (`0x18DEC0`) |

All through `hdAsSePlay` (0x1B5C70). There is no sound for a SpitAB or SpitB emerging, for the generator, or
for a wall hit.

## 9. Other things a port needs

- Stage start (10, 230): 21 walkers at their spline starts (the 5 nearest moving), 21 hidden SpitB, the
  generator task. Nothing is within reach of the start point: the nearest walker start is 1093 units away,
  the nearest SpitB 1146 (wake range 640), the nearest generator point 1756 (range 800). The first enemies
  the player meets are wave SpitAB, from frame 300 after the start phase.
- The generator timers do not run during the stage's start phase (game flag `0x100000`); the wave timer has
  the same rule (stage 0 document). The SpitB and walker tasks have no such test.
- SpitAB is the dangerous contact: 34 damage against 10 for the walkers and SpitB, and a 128-unit sphere on
  the same model that has a 64-unit sphere as a walker. One hit per 120 frames on the player side as usual.
- The pool of 5 SpitAB is the only cap for the wave spawner and the generator together. An instance comes
  back when its owner finishes dying (about 92 frames after the kill) or is removed by distance.
- Enemies do not push each other in this stage; SpitAB can run through walkers, SpitB and each other.
- Doors: SpitAB is pushed by doors and re-aims at them like walls (the wall functions include doors).
  Walkers ignore them. The shell ignores walls and doors.
- Nothing tests pits.
- On screen and shots: only on-screen nodes can be shot (stage 0 document). An emerging SpitAB cannot be hit
  for its 60 frames; an emerging SpitB (state 4, 90 frames) can.
- The enemy time scale multiplies the walkers' path advance, SpitAB's movement, the SpitB and generator
  timers, the shell's flight and all animation steps; hit lockout and flash timers ignore it.
- Boss phase: every node gets state 0x13; the three owner tasks and every SpitAB end. A shell in flight is an
  effect task, not a node, so this does not end it [M].
- Per-difficulty data: only the 0.001 hit point rule and the wave timing and chance tables.
- Yaw convention as in stage 0 (yaw 0 faces +z). SpitB's random yaw only decides which way the model faces.

## Not determined

- The player's center height (`P + 0x400`), which decides the horizontal reach of the shell blast (167.5 in
  3D from a point at y = 0), of the generator range (800 from y = 0) and, slightly, of SpitB's ranges; 100 is
  assumed from the enemy heights.
- What the two creatures look like and the poses of the animations; the role names (emerge, run, fire, awake
  loop) come from the states that select them. Whether SpitB's animation 2 starts fully under the floor was
  not looked at (the model's y range -148.9..294.4 suggests a part below the origin).
- That the animation-end callback is called on every wrap of a looping animation is inferred from SpitAB's
  state 7 (loop mode, ended only by the callback); the model code (`0x14CC00` and below) was not traced.
- What `hdAsSePlay` does with an empty slot (id 0x3D in bank 2); taken to be silence.
- The looks of the effects (kinds 3, 9, 0x10, the floor marker, `0x1417A0`) and the textures `*0x3DFE64`,
  `*0x3DFE6C`, `*0x3DFE80`; only the parameters were read.
- The words of the shell's hit description beyond word 1: SpitB passes a 3-word stack block (0, 32.0, 0) and
  the effect copies 12 words from it, so words 3-11 are whatever follows on the task's stack before the
  effect overwrites words 3-9 (length, point, direction) at the landing [H for the mechanics]; words 10-11
  were not followed.
- Whether the 21 SpitB points and the 13 generator points lie on the floor and how close to walls; the stage
  collision files were not checked against them.
- How much world area the screen covers in this stage, and so how often a hidden SpitB or a model-less
  walker is on screen and soaks up shots.
- The exact share of wave points that pass the floor and wall tests; only the screen-space numbers (47 % on
  screen, 71 % within the 64-pixel margin) were computed.
- The wall-normal field of the line test result (taken to be at result `+0x14`, with the hit point at
  `+0x08`, as in stage 3) [M].
- The 0xE1C-byte record blocks of the two owner tasks come from a task heap (`0x147D60`) and are not freed
  in the routines; whether the task's end frees them was not followed.
- Placement record words 8-11.

## Proposed names

```
0017f6b0	Enemy38_SpitterA_proc	SpitAA (id 0x29): one task, 21 path walkers on STAGE04 Path.fbc, speed 12
0017ee70	Enemy39_SpitterA_proc	SpitAB (id 0x2A): free runner, straight at 12, re-aims on a wall hit, contact 34
0017e270	Enemy40_SpitterB_proc	SpitB (id 0x2B): one task, 21 hidden shell throwers at table 0x2D5FE0
0017df40	Enemy41_SpitterGen_proc	generator (id 0x2C): 13 points at 0x2D6090, SpitAB every 120..240 frames within 800
00180030	hdAsSpitterAAnimEnd	animation-end callback of SpitAA / SpitAB: 3 -> 0x11, 7 -> 0
0017ff60	hdAsSpitterBAnimEnd	animation-end callback of SpitB: 3 -> 0x11; 1, 4, 5 -> 5
001800f0	hdAsSpitterWaveSpawn	(pos) stage 4: one SpitAB, state 7 if on screen else 0
001801d0	hdAsSpitterDirtBurst	(pos) black ScatterSprite burst of an emerging Spitter
0017c680	hdAsBoss06AnimEnd	(not stage 4) callback used by Enemy53_hdAsBoss06Proc; replaces the name hdAsSpitterAnimEnd proposed in logic_enemies_stage3.md
0014d250	ModelRemoveFromScene	(model)
0014d2e0	ModelAddToScene	(model, scene owner)
0018cde0	hdAsOptionAttackActive	a player has P flag 0x8
002d5fe0	SpitterBPositions	21 pairs x, z
002d6090	SpitterGenPositions	13 pairs x, z
```

---

Part of the [MiSTer Boomer Shooter Collection](../../../README.md).
This project was developed with the assistance of AI.
