# Alien Syndrome (PS2): stage 5 regular enemies (the Twists and the Crow)

How the regular enemies of stage 5 are spawned and how they behave, read from the decompiled listing
(`data/ghidra/annotated`), the tables in `AS.ELF` and the unpacked files. This document only says what
differs from [logic_enemies_stage0.md](logic_enemies_stage0.md),
[logic_enemies_stage1.md](logic_enemies_stage1.md), [logic_enemies_stage2.md](logic_enemies_stage2.md),
[logic_enemies_stage3.md](logic_enemies_stage3.md) and [logic_enemies_stage4.md](logic_enemies_stage4.md);
the enemy ids, the placement record, the enemy control task, the wave function, the model pools, the node and
per-enemy block "B" layouts, the states, `hdAsEnemyApplyHits`, the push helpers and the sound table are
described there and are the same here. Same conventions: **[H]** the code or data shows it directly, **[M]**
mechanics shown and meaning inferred, **[L]** a guess that fits; `(0x......)` is the function a claim comes
from. "dt" is the frame scale (about 1.0 per 1/60 s frame, times the enemy time scale). All speeds and timers
are per 1/60 s frame. Everything marked [H] was read in the listing, in the machine code or in the data;
nothing here was verified by running the game. The stage 5 boss (Boss05, id 0x35) and its room (ids 0x36,
0x37 Boss05Zako) are not covered.

## What a port needs

| Item | Value |
|---|---|
| Enemy kinds in stage 5 | Twist A (id 0x2F, path walker that shoots), Twist B (id 0x30, the same creature wandering around a fixed home point, shoots), Twist C (id 0x31, a chaser that lunges and shoots, made by the generator), Crow (id 0x32, a chaser with a strong bite, made by the wave spawner), Twist Ball (id 0x33, the shot of all three Twists), Twist C Gen (id 0x34, an invisible task that makes Twist C at 17 fixed points) |
| Path walkers | exactly 34 Twist A, one per spline `STAGE05.FBC/Path.fbc/0000.spl`..`0033.spl`, created once, never respawned; only the 10 nearest to the players have a model and act |
| Twist B | exactly 32, at fixed home points from a table in the program, created once, never respawned; only the 8 nearest have a model and act; each wanders inside a circle of 128 units around its home |
| Wave spawner | same timer, chance and screen-edge point as stage 0 (first try after 300 frames; then every 60 / 30 / 15 / 0 frames; chance 60 / 80 / 90 / 99 %). One Crow per success, never anything else |
| Generator | 17 points, each with its own timer: first 600..900 frames, later 180..300; when a timer ends and the point is on the screen, one Twist C appears there and walks out along +z for 80 frames |
| Live caps (model pools) | Twist A 10, Twist B 8, Twist C 5, Crow 3, Twist Ball 5 (shared by all shooters) |
| Hit points | Twist A 1.0, Twist B 3.0, Twist C 3.0, Crow 17.0, Ball 0.01; difficulty 3: 0.001 for all |
| Collision radius | Twist A, B, C 100; Crow 128; Ball 32. Center height y = 100, models drawn at y = 0 |
| Speed | Twist A 5 along its spline, Twist B 2, Twist C 5 (15 during the lunge), Crow 5, Ball 8 |
| Contact damage | 10 for Twist A, B, C (test distance 103.5) and for the Crow (128.7) |
| Twist shot (A, B, C) | a Twist Ball appears 30 frames after the decision, 200 units ahead of the shooter at y = 100, and flies straight at 8 per frame: 25 damage within 67.5 units of a player; ends on a wall, a door, a player or any player shot; no homing, no life timer |
| Shot timers | Twist A and B: first 900..1200 frames, later 180..300; Twist C: 180..300 from the start. All need a clear line to the nearest player and a free ball model |
| Twist C lunge | starts within 270 units when facing the target (dot > 0.95); during animation frames 20..25 (game frames 40..50 of the attack) it moves at 15 per frame and hits every player within 180 units in front (cosine > 0.25) for 30 damage |
| Crow bite | starts within 202.5 units when facing the target (dot > 0.99); at animation frame 14 (game frame 28) every player within 200 units in front (cosine > 0.25) takes **40** damage |
| Does the Crow fly? | not in the code: it moves in the x, z plane with its center at y = 100 like every other enemy, is stopped by walls, doors, other enemies and pits; any height is in the model and its animations only |
| Score | 200 per kill for all five kinds |
| Despawn | Twist C and Crow are removed without effect when more than 2000 units (x, z) from the players' average position; the others never |
| Animation speed | 0.5 authored frame (24 per second in the file) per game frame for all kinds |
| Model scale | Twists 1.0 with the size wobble (0.9..1.1); Crow a random uniform 1.5..1.6 set once; Ball 1.0 with a wobble of 0.5..1.5 |
| Sounds (bank 2 slots) | 0x49 hit (SE044.vag), 0x38 killed (SE027.vag), 0x31 ball fired (SE020.vag), 0x2F Twist C lunge (SE018.vag), 0x3C Crow bite (slot empty in bank 2) |
| Drops | none |

## 1. Spawning

### Type table and ids [H] (table `0x3A26E0`, 48-byte records, `0x191960`)

| Id | Table index | Routine | Table name | Stats name | Word 9 (extra work) |
|---|---|---|---|---|---|
| 0x2E | 43 | empty | (a model-only id of the stage 4 boss room) | - | - |
| 0x2F | 44 | `Enemy44_hdAsTwistAProc` 0x189E80 | "hdAsTwistAProc" | "TWist A" | 0x2800 |
| 0x30 | 45 | `Enemy45_hdAsTwistBProc` 0x1890C0 | "hdAsTwistBProc" | "TWist B" | 0x2800 |
| 0x31 | 46 | `Enemy46_hdAsTwistCProc` 0x1883A0 | "hdAsTwistCProc" | "TWist C" | 0 |
| 0x32 | 47 | `Enemy47_hdAsCrowProc` 0x187B90 | "hdAsCrowProc" | "Crow" | 0 |
| 0x33 | 48 | `Enemy48_hdAsTwistBulletProc` 0x186F30 | "hdAsTwistBulletProc" | "TWist BALL" | 0 |
| 0x34 | 49 | `Enemy49_hdAsTwistCGenProc` 0x1878B0 | "hdAsTwistCGenProc" | (none) | 0 |
| 0x35 | 50 | `Enemy50_hdAsBoss05Proc` 0x177CB0 | boss, not covered | - | 0 |
| 0x36 | 51 | empty | (a model-only id of the boss room) | - | - |
| 0x37 | 52 | `Enemy52_hdAsBoss05ZakoProc` 0x177210 | boss room, not covered | - | 0 |

Ids 0x2F-0x34 are the stage; 0x35-0x37 are the boss room [H]: stage pools `0x2D3DF0[5]` = `0x3A1210` hold
ids 0x2F-0x33 only; boss room pools `0x2D3E10[5]` = `0x3A1400` hold 0x35 x 1, 0x36 x 1, 0x37 x 15; boss room
placements `0x2D3E50[5]` = `0x3A1860`: one record, id 0x35 at the origin. Who creates what [H] (grep of the
listing for the templates): Twist C only the generator (template `0x2D6C88`); Crow only the wave spawner
`0x18ABE0` (template `0x2D6DA0`); Twist Ball only `hdAsTwistBallBornProc` 0x187620, started by the three Twist
routines (template `0x2D6D14`); Twist A and B only their own owner tasks.

### Placement records (table `0x2D3E30[5]` = `0x3A2550`) [H]

| # | Id | Position x, y, z | Rotation | Words 8-10 | Word 11 |
|---|---|---|---|---|---|
| 0 | 0x2F | 0, 0, 0 | 0, 0, 0 | 1, 1, 1 | 0 |
| 1 | 0x30 | 0, 0, 0 | 0, 0, 0 | 1, 1, 1 | 0 |
| 2 | 0x34 | 0, 0, 0 | 0, 0, 0 | 1, 1, 1 | 0 |

The list ends with id 0x3C; words 1 and 12-14 are 0. Each record only starts one task; none of the three
routines reads its record. All real positions come from the path splines (Twist A) and from two tables in the
program (Twist B, generator), below.

What each task does [H]:

- Record 0, `Enemy44_hdAsTwistAProc`: its own node gets id 0x2F, state 0x12 and flags `0x3F` (never hit, never
  drawn, skipped by the pool logic); it creates and updates the 34 Twist A walkers (section 3).
- Record 1, `Enemy45_hdAsTwistBProc`: the same kind of owner node (id 0x30); it creates and updates the 32
  Twist B (section 4).
- Record 2, `Enemy49_hdAsTwistCGenProc`: the generator (section 8).

### Model pools (table `0x2D3DF0[5]` = `0x3A1210`) [H]

| Model index | Id | Instances | Model file |
|---|---|---|---|
| 0 | 0x2F Twist A | 10 | `enm05A.dff` (first entry of `zako05A.fbc/Model.fbc`) |
| 1 | 0x30 Twist B | 8 | `enm05A.dff` (second entry, same name, byte-identical) |
| 2 | 0x31 Twist C | 5 | `enm05B.dff` |
| 3 | 0x32 Crow | 3 | `enm05C.dff` |
| 4 | 0x33 Twist Ball | 5 | `enm05D.dff` |

Five records (the next address, `0x3A1260`, is the first boss room pool table). `hdAsEnemyCtlProc` calls
`0x192A70(0x2F, 0)` and `0x192A70(0x30, 1)` each frame for stage 5 (not during the boss fight, game flag
`0x1000`) [H] (0x191BA0): of the nodes with id 0x2F, the 10 nearest to the players' average position have a
model instance and all others give theirs back; the same for id 0x30 with model 1 and 8 instances. The owner
nodes are skipped (flag `0x10`). Twist C, Crow and Ball instances are taken and returned by their own tasks.

### Twist A start points: the 34 path splines [H] (`STAGE05.FBC/Path.fbc`, container order = file number)

Walker `i` is bound to path record `i`. All 34 splines are closed (type 2) and every point has y = 1.0.
"Start" is control point 0, where the walker stands until it gets a model. "Segment" is the distance between
neighboring control points.

| # | Points | Start x, z | Segment | Loop length | x range | z range |
|---|---|---|---|---|---|---|
| 0 | 10 | -2750, 599 | 240 | 2400 | -2750..-1930 | 20..599 |
| 1 | 14 | -1991, -501 | 240 | 3360 | -1991..-1581 | -501..798 |
| 2 | 4 | -2980, -171 | 240 | 960 | -2980..-2500 | -171 |
| 3 | 10 | -2175, -398 | 240 | 2400 | -3209..-2175 | -619..-398 |
| 4 | 16 | -3376, -385 | 240 | 3840 | -3376..-2505 | -1606..-385 |
| 5 | 9 | -3413, -1600 | 240 (closing 324) | 2244 | -3413..-3021 | -1770..-866 |
| 6 | 12 | -2591, -2031 | 240 | 2880 | -2591..-1941 | -2031..-1400 |
| 7 | 16 | -3126, -1768 | 240 | 3840 | -3126..-2886 | -3208..-1768 |
| 8 | 4 | -2339, -3299 | 240 | 960 | -2339..-1859 | -3299 |
| 9 | 24 | -1624, -3297 | 120 | 2880 | -1624..-1024 | -3297..-2817 |
| 10 | 24 | -745, -2997 | 120 | 2880 | -985..-385 | -2997..-2517 |
| 11 | 4 | -1170, -2199 | 240 | 960 | -1170..-690 | -2199 |
| 12 | 12 | -406, -2148 | 124..200 (first 200, closing 124) | 2324 | -406..394 | -2548..-2148 |
| 13 | 19 | 735, -2882 | 120 (closing 240) | 2400 | 615..855 | -2882..-2282 |
| 14 | 20 | 1035, -2267 | 120 | 2400 | 1035..1275 | -2867..-2267 |
| 15 | 20 | 1557, -2751 | 120 | 2400 | 1437..1677 | -2871..-2271 |
| 16 | 20 | 1382, -1806 | 120 | 2400 | 1382..1622 | -2046..-1446 |
| 17 | 4 | 804, -1352 | 180 | 720 | 804 | -1712..-1352 |
| 18 | 8 | 964, -2212 | 160 | 1280 | 691..1077 | -2212..-1825 |
| 19 | 18 | 2443, -2474 | 200 | 3600 | 2243..2443 | -3274..-2474 |
| 20 | 10 | 2247, -2169 | 200 | 2000 | 2247..2447 | -2169..-1769 |
| 21 | 10 | 2643, -2381 | 200 | 2000 | 2643..2843 | -2381..-1981 |
| 22 | 10 | 2995, -1843 | 200 | 2000 | 2995..3195 | -2243..-1843 |
| 23 | 10 | 2651, -1535 | 210 | 2100 | 2441..2651 | -1955..-1535 |
| 24 | 21 | 1950, -511 | 130..160 (first 160, closing 130) | 3330 | 1950..2703 | -518..562 |
| 25 | 10 | 1822, 784 | 400 | 4000 | 1822..3022 | -16..784 |
| 26 | 8 | 3602, 774 | 240 | 1920 | 3192..3602 | 124..774 |
| 27 | 4 | 3204, 1972 | 400 | 1600 | 3204 | 1972..2772 |
| 28 | 4 | 1267, 2933 | 480 | 1920 | 1267..1747 | 2933..3413 |
| 29 | 10 | 17, 1569 | 280 | 2800 | 17..857 | 1569..2129 |
| 30 | 14 | -27, 865 | 240 | 3360 | -27..933 | 865..1585 |
| 31 | 34 | -849, -104 | 120 | 4080 | -849..-369 | -104..496 |
| 32 | 4 | -640, -841 | 320 | 1280 | -640..0 | -841 |
| 33 | 4 | -324, -1038 | 320 | 1280 | -644..-4 | -1038 |

The 4-point splines #2, #8, #11, #17, #27, #32 and #33 are back-and-forth lines (all points on one line), as
in stage 0; #28 is a square of side 480. A loop takes `loop length / 5` frames, 144 to 816 frames, not
counting the stops for shooting [M, arithmetic]. From the player start (-1990, 2730) the nearest start points
are #0 at 2262, #29 at 2319 and #30 at 2707 units [M, arithmetic].

### Twist B home points (table `0x2D6EC0`, 32 pairs x, z) [H] (0x1890C0)

| # | x, z | # | x, z | # | x, z | # | x, z |
|---|---|---|---|---|---|---|---|
| 0 | -2100, 1550 | 8 | 1900, -2300 | 16 | 2400, -1200 | 24 | 1100, 2900 |
| 1 | -1900, 1800 | 9 | 2000, -2400 | 17 | 2100, -1100 | 25 | 1600, 2900 |
| 2 | -3300, 1900 | 10 | 1900, -2700 | 18 | 1900, -1000 | 26 | -300, 2500 |
| 3 | -3350, 1600 | 11 | 3000, -1500 | 19 | 2000, 1100 | 27 | -150, 2800 |
| 4 | -3100, 1200 | 12 | 2900, -1200 | 20 | 1850, 1400 | 28 | -800, 2900 |
| 5 | -3300, 1000 | 13 | 3300, -1200 | 21 | 2000, 1750 | 29 | -600, 3100 |
| 6 | -2800, -3350 | 14 | 2000, -1500 | 22 | 3000, 1800 | 30 | -500, 600 |
| 7 | -2600, -3400 | 15 | 1800, -1350 | 23 | 3000, 3000 | 31 | 650, 650 |

The table ends at `0x2D6FC0`, where the damage constants start. Each Twist B starts on its home point with
rotation (0, 0, 0). Nearest to the player start: #1 at 934, #0 at 1185, #28 at 1202, #29 at 1438 units
[M, arithmetic].

### Generator points (table `0x2D6E30`, 17 pairs x, z) [H] (0x1878B0)

| # | x, z | # | x, z | # | x, z |
|---|---|---|---|---|---|
| 0 | -1950, 1250 | 6 | -2950, -3550 | 12 | 1550, 1650 |
| 1 | -2500, 450 | 7 | -2450, -3550 | 13 | 500, 1250 |
| 2 | -2250, -550 | 8 | -570, -3150 | 14 | -850, 2450 |
| 3 | -2600, -750 | 9 | 250, -2950 | 15 | 550, -750 |
| 4 | -2500, -2400 | 10 | 3250, 1650 | 16 | 900, -750 |
| 5 | -2300, -2400 | 11 | 1900, 2650 | | |

The table is followed by one zero pair and then the Twist B table. Nearest to the player start: #14 at 1174,
#0 at 1481 units [M, arithmetic].

### The wave function in stage 5 [H] (0x192570)

Timer, chance, screen point (a random point 128 pixels outside one screen edge; only stage 4 differs), floor
test, wall test and return value are as in stage 0. The spawner is `0x18ABE0(point)`: if a Crow model is free
(`0x191A50(0x32)`): `0x1917C0(0x32, template 0x2D6DA0, stats 0x2D6B30, animation 0, loop)`, position = the
point, rotation = the three zero words at `0x39FD10`, state 0. With no free model nothing is created and the
timer still restarts. No chance split: it is always a Crow, and at most 3 are alive.

## 2. Shared data for stage 5

### Templates and stats [H]

| Stats / template | Name | Hit points | Second | Speed | Radius | Score | Stats word 0 |
|---|---|---|---|---|---|---|---|
| `0x2D6A50` / `0x2D6B70` | TWist A | 1.0 | 100.0 | 5.0 | 100 | 200 | 1 |
| `0x2D6A88` / `0x2D6BFC` | TWist B | 3.0 | 100.0 | 2.0 | 100 | 200 | 1 |
| `0x2D6AC0` / `0x2D6C88` | TWist C | 3.0 | 100.0 | 5.0 | 100 | 200 | 1 |
| `0x2D6AF8` / `0x2D6D14` | TWist BALL | 0.01 | 0.01 | 8.0 | 32 | 200 | 1 |
| `0x2D6B30` / `0x2D6DA0` | Crow | 17.0 | 100.0 | 5.0 | 128 | 200 | **0x32** |

The other stats words are as in stage 0 (state 0, 1.0, 10.0, resistance 0). "Stats word 0" is the word after
the 16-byte name, copied to node `+0x74`; it is 1 for every enemy seen so far and 0x32 (50) for the Crow; no
reader was found [L]. Nothing varies by difficulty except the 0.001 hit point rule `0x18CEB0`, which every
routine calls for every enemy it owns [H].

Damage constants at `0x2D6FC0` [H]:

| Address | Value | Used for |
|---|---|---|
| `0x2D6FC0` | 10.0 | Twist C contact (0x1883A0) |
| `0x2D6FC4` | 30.0 | Twist C lunge (0x1883A0) |
| `0x2D6FC8` | 30.0 | no reader found |
| `0x2D6FCC` | 10.0 | Crow contact (0x187B90) |
| `0x2D6FD0` | 40.0 | Crow bite (0x187B90) |

Twist A and B contact damage 10.0 and the ball's 25.0 are constants in the code.

### Block B values set by the stage 5 routines [H]

| Offset | Twist A / Twist B | Twist C | Crow |
|---|---|---|---|
| `0x04` target, `0x30` distance | target = nearest player, set only when a shot is decided | target kept while alive and not frozen; 3D distance refreshed each frame of state 0 | the same as Twist C |
| `0x1C` color | 255, 255, 255, 255 | the same | the same |
| `0x2C` effect size | 1.0 | 1.0 | 1.0 |
| `0x58` cone | not set | range 180.0, minimum cosine 0.25 | range 200.0, minimum cosine 0.25 |
| `0x60` hit description, word 1 (damage) | 10.0 | one description for both uses: 30.0 written before each lunge test, 10.0 before each contact test | the same: 40.0 before the bite, 10.0 before each contact test |
| `0x90` animation event | not used (the done flag is cleared by the callback) | type 0, frame 20.0 | type 0, frame 14.0 |

The ball has no block B.

### States used in stage 5

| State | Twist A | Twist B | Twist C | Crow | Ball |
|---|---|---|---|---|---|
| 0 | walking its spline | wandering | chasing | chasing | flying |
| 1 | - | - | lunge | bite | - |
| 3 | dying | dying | dying | dying | - |
| 7 | - | - | walking out of its spawn point | - | - |
| 8 | shooting | shooting | shooting | - | - |
| 0xC | turning toward the shot target | the same | - | - | - |
| 0x11, 0x12, 0x13 | fading, finished, told to end (as in stage 0) | the same | the same | the same | 0x12 and 0x13 end it |

State 0xC is new in this stage. The routines also test states 1, 2 and 6 for kinds that never enter them [H].

Animation-end callbacks [H]:

- `0x18AB10` (Twist A, B and C): state 3 -> stop the attached effects, state 0x11. States 1, 2, 6, 7 or 8 ->
  state 0 (state 1 also clears the event's done flag `B + 0x94`), animation 0 started with a blend
  (`0x14C990(0, 1.0, model, 0, 0)`), loop mode (`0x14C8C0(1.0, model, 0)`).
- `0x18AA30` (Crow): state 3 -> stop the attached effects, state 0x11. States 8, 1 or 2 -> state 0 (state 1
  clears the done flag), animation 0 with a blend, loop mode.
- As in stage 4 the callback is also what ends a state whose animation runs in loop mode (Twist C's state 7
  and, normally, the Twists' state 8) [M].

### Common pieces [H]

- Kill sound 0x38 for ids 0x2F-0x33 (`0x1911D0`; the ball never reaches it, see section 7). Effect color
  (`0x191290`): ids 0x2F, 0x30, 0x31 and 0x33 (192, 160, 64, 255); id 0x32 (160, 150, 150, 255).
- Hit and death handling by `hdAsEnemyApplyHits` as in stage 0: lockout, hit effect, sound 0x49, flash, 200
  points to the killing player, death effect, kill count, combo. The four routines call it in every state,
  also while dying; that is harmless because player shots only register on nodes with hit points > 0
  (`hdAsEnemyHitByLine` 0x190CF0, stage 4 document) [M].
- Animation step `0.5 * dt` for all kinds (`0x14C0D0`).
- Size wobble `0x18E2D0(1.0, 0.1, 0.25 * dt, model)` for Twist A, B (every frame with a model) and Twist C
  (every state except 7): each scale axis moves a quarter of the way toward a new random 0.9..1.1 per frame.
  The Crow has none.
- Dying: state 3 with the burn fade (`0x18E830`, 8 * dt) while a flame effect is attached; state 0x11:
  alpha -= 8 * dt, at 0 -> state 0x12 (about 32 frames).
- Enemy-to-enemy push (`0x18D080`), wall and door push as a sphere of `1.2 * radius` (`0x18D020`) and a floor
  test are done by Twist C and the Crow only. Twist A and B test nothing: their positions come from the
  spline and from the wander rule.

## 3. Twist A, the path walker (id 0x2F, `Enemy44_hdAsTwistAProc` 0x189E80)

The same construction as the Pink Slime of stage 0 and SpitAA of stage 4: one task, a block of 34 records
from the task heap (`0x147D60(0x2310)`), here 0x108 bytes each [H]:

| Record word | Meaning |
|---|---|
| 0 | node |
| 1 | model instance seen last frame |
| 2..0x28 | block B |
| 0x29, 0x2A | callback argument (node, B) |
| 0x2B | Twist B only: wander leg active |
| 0x2C..0x2E | Twist B only: wander target |
| 0x2F..0x31 | shot target (the player's position when the shot was decided) |
| 0x32..0x34 | Twist B only: unit vector from the wander target to the position at the leg's start |
| 0x36 | shot timer |
| 0x37..0x41 | argument block of `hdAsTwistBallBornProc`: parent node, ball pool entry, delay 30.0, ..., word 9 template `0x2D6D14`, word 10 stats `0x2D6AF8` |

Start, per walker `i` = 0..33 [H]:

- A node without a task (`0x191720(0x2F)`), node flag `0x1`, template `0x2D6B70`, stats `0x2D6A50`.
- B: color 255, effect size 1.0, contact damage 10.0.
- A model instance if one is free (the first 10 walkers get the 10 instances; the pool logic hands them to
  the 10 nearest on the first frame): added to the scene, animation 0, loop mode at speed 1.0
  (`0x14C8F0(1.0, model, 0, 0, 0)`), callback `0x18AB10`. No scale is written.
- `0x18CEB0` (difficulty 3).
- Path record `i` (`*0x3E0168 + 0x18`, 0x18 bytes each): record `+4` (speed) = the node's speed 5.0; node
  position = the spline's control point 0.
- Shot timer = `(15 + random 0..5) * 60 * (60 / frame rate)` = 900..1200 frames.

Each frame, per walker [H]:

- A newly assigned model (different instance from last frame): animation 0, callback, and
  `0x14C8C0(1.0, model, 0x10)`. This differs from stages 0 and 4, which set loop mode here: `0x10` is the
  "once" mode, so a walker that got its model from the pool logic plays the walk animation once and the
  callback (state 0) does nothing; loop mode comes back with the next callback after a shot [H for the calls,
  M for what is seen]. An instance whose callback slot is empty gets animation 0 and the callback.
- When not paused, with a model: `hdAsEnemyApplyHits`; on a kill state 3, animation 3 from its start with a
  blend (`0x14C990(0, 1.0, model, 3, 1)`), "once". Then the size wobble and the animation step `0.5 * dt`.
- **State 0, only with a model**:
  - `hdAsPathAdvance(dt, &p, path)`; yaw turns toward `p` by `0.15 * dt` of the angle difference
    (`0x18EDC0`); position = `p` with y = 100.
  - Shot timer -= dt. When it is <= 0: timer = `(3 + random 0..2) * 60` = 180..300 frames;
    target = `hdAsEnemyNearestPlayer(position)`; if there is one and no wall lies between the two positions
    (`0x18CCE0`, both ways): the target's position (`P + 0x3FC`) is remembered and the state becomes 0xC.
    There is no range limit.
- **State 0xC, turning.** It stands still on its spline. `d` = the angle from its yaw to the direction of
  the remembered position (`0x146680`, wrapped by `0x1467B0`).
  - If `|d| < 1.0` degree: if no ball model is free (`0x191A50(0x33)` = 0): state 0, animation 0 with a
    blend. Otherwise state 8: animation 1 from its start with a blend (`0x14C990(0, 1.0, model, 1, 1)`), one
    ball instance is taken (`0x191B20(0x33)`) and removed from the scene (`0x14D250`), and
    `hdAsTwistBallBornProc` starts with a delay of 30 frames.
  - In either case yaw += `0.2 * dt * d`, wrapped to 0..360.
- **State 8, shooting.** Stands still, does not turn. Ends through the callback at the end of animation 1
  (40 authored frames = 80 game frames): state 0, animation 0, loop mode. The ball appears at game frame 30.
- States 8, 1 or 0xC while off screen (node `+0x0C` = 0) or without a model: state 0 at once (the animation is
  not changed, and a ball that is already on its way still appears). So only walkers on the screen shoot.
- State 3 / 0x11 as in section 2; in either state the walker is finished at once (state 0x12) when it is off
  screen or has lost its model.
- Contact: `hdAsEnemyBodyHitPlayers` with 10.0 damage while hit points > 0, with or without a model (test
  distance `0.1 * 135 + 0.9 * 100` = 103.5).
- State 0x12: effects stopped, model returned, node unlinked and freed. A killed walker never comes back; the
  task ends when all 34 are gone or when its own node gets state 0x13 (boss phase).

A walker without a model does not move, does not count its shot timer and its hits are not applied [H].

Drawing [H]: model position = node position with y = 0; node y = 100; model rotation = node rotation; color
from B; a stretched blob shadow (`0x1B6E30`, sizes radius and 2 * radius = 100, 200, turned by the yaw) while
hit points > 0.

No wall, door or pit handling, no distance removal [H].

| Item | Value |
|---|---|
| Count | 34, 10 active (nearest) |
| Hit points | 1.0 |
| Radius | 100 |
| Speed | 5.0 along the spline |
| Turn rate | 0.15 of the angle difference per frame walking; 0.2 while aiming |
| Shot timer | 900..1200 frames first, then 180..300; runs only in state 0 with a model |
| Aim | at the position the nearest player had when the timer ended; fires when within 1 degree |
| Contact damage | 10.0 |
| Animation | 0 = walk loop, 1 = shoot, 3 = death; step 0.5 |
| Scale | 1.0 with the wobble |

## 4. Twist B, the wanderer (id 0x30, `Enemy45_hdAsTwistBProc` 0x1890C0)

The same code as Twist A (block `0x147D60(0x2100)`, 32 records of 0x108 bytes, template `0x2D6BFC`, stats
`0x2D6A88`, callback `0x18AB10`, the same model handling, hits, wobble, states 0xC, 8, 3, 0x11, contact,
drawing and end) with these differences [H]:

- Start position = (home x, 0, home z) from the table `0x2D6EC0`; no path. Shot timer = 900..1200 frames as
  for Twist A.
- **State 0, only with a model**, replaces the path walk by a wander rule with two phases (record word 0x2B):
  - Phase 0, pick a leg: direction = normalize(r1, 0, r2) with `r` = `(rand % 2000 - 1000) * 0.001`;
    wander target = home + direction * 128 (so always on the circle of radius 128 around the home point);
    `u` = normalize(position - target) with y = 0; phase = 1. Nothing else happens this frame.
  - Phase 1, walk the leg: yaw turns toward the target by `0.2 * dt` of the angle difference; forward =
    (0, 0, 1) rotated by the yaw; position += forward * 2.0 * dt. Then, if
    dot(normalize(position - target), `u`) <= 0 (it has reached or passed the target): phase = 0, and **if the
    shot timer is <= 0**: timer = 180..300 frames, target player = nearest; with a player and a clear line
    (`0x18CCE0`): the player's position is remembered and the state becomes 0xC. Last, shot timer -= dt
    (every frame of phase 1).
- So a Twist B only decides to shoot at the end of a wander leg, and the timer does not run while it picks a
  leg, aims or shoots.
- States 0xC and 8 exactly as Twist A (aim within 1 degree at the remembered position, ball after 30 frames).

A leg is at most 256 units (a chord of the circle), 128 frames at speed 2; the first leg is 128 units from
the home point to the circle [M, arithmetic]. Because the turn is gradual the walk curves toward the target.
It never leaves the neighborhood of its home, has no wall test and is not removed by distance [H].

| Item | Value |
|---|---|
| Count | 32, 8 active (nearest) |
| Hit points | 3.0 |
| Radius | 100 |
| Speed | 2.0 |
| Turn rate | 0.2 of the angle difference per frame |
| Wander | targets on a circle of radius 128 around the home point |
| Shot | as Twist A, decided only on reaching a wander target |
| Contact damage | 10.0 |
| Animation | 0 = walk loop, 1 = shoot, 3 = death; step 0.5 |

## 5. Twist C, the chaser (id 0x31, `Enemy46_hdAsTwistCProc` 0x1883A0)

One task per enemy, created only by the generator, always in state 7 at a generator point with rotation
(0, 0, 0) [H].

### Start [H]

- Block B cleared and filled (section 2); `0x18CEB0`.
- Model added to the scene; animation 4 from its start with a blend (`0x14C990(0, 1.0, model, 4, 0)`), loop
  mode, callback `0x18AB10`. Node flags are not touched: it is an obstacle and can be hit from the first
  frame.
- Two effects at the spawn point (below).
- Shot timer = `(3 + random 0..2) * 60` = 180..300 frames.

### Each frame, when not paused [H]

1. Removal: over 2000 units (x, z) from the players' average position (`0x18EE80`): hit list freed, state
   0x13, the task ends (`0x18D8E0`). No score, no effect. Tested in every state.
2. The position is saved; animation step `0.5 * dt`; `hdAsEnemyApplyHits`; on a kill state 3, animation 3
   from its start (`0x14C990(0, 1.0, model, 3, 0)`), "once" (36 authored frames = 72 game frames, then the
   32-frame fade). Size wobble except in state 7. The target is dropped when it is dead or frozen
   (`0x18EC20`).
3. By state:
   - **7 walking out.** z += `1.25 * dt`; nothing else (no turn, no wall, floor or contact test). Ends
     through the callback at the end of animation 4 (40 authored frames = 80 game frames, 100 units along
     +z): state 0, animation 0, loop mode.
   - **0 chasing.** No target: target = nearest player, and it stands still this frame. With a target: yaw
     turns toward the target's position by `0.1 * dt` of the angle difference; B distance = 3D distance to
     the target (`0x18EE30`); forward = (0, 0, 1) rotated by the yaw; position += forward * 5.0 * dt (it
     never stops or backs away). Shot timer -= dt, then:
     - timer > 0, **lunge test**: if the distance <= `2 * player radius` = 270 and the dot product of the
       horizontal unit vector to the target with forward is > 0.95: state 1, animation 2 from its start
       (`0x14C990(0, 1.0, model, 2, 0)`), "once", event done flag cleared.
     - timer <= 0, **shot test**: timer = 180..300 frames; target = nearest player; if there is one, no wall
       lies between the two positions (`0x18CCE0`) and a ball model is free: state 8, animation 1 from its
       start with a blend, one ball instance taken and removed from the scene, `hdAsTwistBallBornProc`
       started with a delay of 30 frames. No range limit and no facing test: the ball leaves along the yaw
       the Twist C has 30 frames later, and it does not turn in state 8.
   - **1 lunge.** `f` = animation frame (`0x14C360`). While `20 <= f <= 25` (game frames 40..50 of the
     attack, 11 frames): forward from the yaw; position += forward * 5.0 * 3 * dt (15 per frame, about 165
     units in all); description damage = `*0x2D6FC4` = 30.0; `hdAsPlayersHitByCone(node, B + 0x58)` every
     frame of the window: every living player whose position is within 180 units (3D) of the node and whose
     horizontal direction has a dot product over 0.25 with forward (within about 75.5 degrees of straight
     ahead) gets a 30-damage hit record; no invulnerability test on this side. Once, when `f >= 20`
     (`0x18EB60`): sound `*0x3CE6B8` (gp - 0x7E38) = 0x2F. Ends through the callback at the end of animation
     2 (40 authored frames = 80 game frames): state 0.
   - **8 shooting.** Stands still. Ends through the callback at the end of animation 1 (80 game frames).
   - 3, 0x11: dying (section 2). No off-screen shortcut.
4. `0x18D080`: pushed out of other enemies (every state).
5. Except in state 7: floor test `hdAsStageLineHitFloor` from the position straight down to y = -10000; with
   no floor under it the position saved in step 2 is restored (it cannot walk or be pushed over a pit or off
   the map). Then `0x18D020`: pushed out of walls and doors as a sphere of `1.2 * radius` = 120.
6. Except in state 7: description damage = `*0x2D6FC0` = 10.0, `hdAsEnemyBodyHitPlayers` (test distance
   103.5). The routine has no hit point test here, but `hdAsEnemyBodyHitPlayers` (0x18F170) itself does nothing
   when the enemy's hit points are <= 0, so a dying Twist C does no contact damage.
7. Hit timers, flash, hit list freed.

### Drawing and end [H]

Every frame, also while paused: model position = node position with y = 0; node y = 100; model rotation =
node rotation; color from B; a round shadow of radius 100 (`hdAsShadowRequest`) while hit points > 0. The
task ends on state 0x12 or 0x13 through `0x18D8E0`.

### The spawn effects [H] (0x1883A0)

- Effect kind 3 (`VFXND_ScatterSprite`): texture `*0x3DFE6C`, second texture 0, 8 sprites, at the node
  position with y = 50, direction (0, 1, 1), parameters `+0x50..+0x88`: 320, 480, 1, 2, 4, 8, 1.0, 0.5, 2.0,
  1.0, -0.025, 0, 128, 50, 60; color from `0x191290` (192, 160, 64, 255).
- Effect kind 0xC: texture `*0x3DFE84`, count 0x10, at the node position with y = 10, direction =
  normalize(random -0.25..0.25, random 0.5..0.75, 1.0), parameters `+0x50..+0x6C`: 256, 1, 1, random 24..32,
  random 0.1..0.2, 4, 0.05, 30; the same color.
- No sound.

| Item | Value |
|---|---|
| Hit points | 3.0 |
| Radius | 100 (wall sphere 120; contact test 103.5) |
| Speed | 5.0; 15.0 during the lunge window; 1.25 along +z while walking out |
| Turn rate | 0.1 of the angle difference per frame |
| Lunge | trigger 270 units and dot > 0.95; window frames 20..25; cone 180 units, cosine > 0.25; 30 damage |
| Shot | every 180..300 frames of chasing, needs a clear line and a free ball |
| Contact damage | 10.0 |
| Animation | 0 = walk loop, 1 = shoot, 2 = lunge, 3 = death, 4 = walking out; step 0.5 |
| Removal | 2000 units (x, z) from the players' average position |

## 6. Crow (id 0x32, `Enemy47_hdAsCrowProc` 0x187B90)

One task per enemy, created only by the wave spawner `0x18ABE0` in state 0 [H].

### Start [H]

- Block B cleared and filled (section 2).
- Model scale = `1.5 + random 0..0.1`, the same on all three axes (pool entry `+0x34..+0x3C`), set once.
- `0x18CEB0`; model added to the scene; animation 0 from its start with a blend, loop mode, callback
  `0x18AA30`. Node flags are not touched.

### Each frame, when not paused [H]

1. Removal beyond 2000 units as Twist C.
2. The position is saved; animation step `0.5 * dt`; `hdAsEnemyApplyHits`; on a kill state 3, animation 2
   from its start, "once" (36 authored frames = 72 game frames, then the fade). Target dropped when dead or
   frozen.
3. By state:
   - **0 chasing.** No target: target = nearest player, forward = (0, 0, 0), no movement this frame. With a
     target: yaw turns toward it by `0.1 * dt` of the angle difference; distance refreshed; forward from the
     yaw; position += forward * 5.0 * dt. Then, if the distance <= `1.5 * player radius` = 202.5 and the dot
     product of the horizontal unit vector to the target with forward is > 0.99: state 1, animation 1 from
     its start, "once", event done flag cleared.
   - **1 bite.** Stands still, does not turn. Once, when the animation frame is >= 14.0 (game frame 28;
     `0x18EB60`): description damage = `*0x2D6FD0` = **40.0**, `hdAsPlayersHitByCone(node, B + 0x58)`: every
     living player within 200 units (3D) whose horizontal direction has a dot product over 0.25 with the
     forward vector of the last chase frame; and sound `*0x3CE6C0` (gp - 0x7E30) = 0x3C. Ends through the
     callback at the end of animation 1 (23 authored frames = 46 game frames): state 0.
   - 3, 0x11: dying.
4. `0x18D080` (pushed out of other enemies); the floor test of Twist C (position restored when there is no
   floor below); `0x18D020` (walls and doors, sphere `1.2 * radius` = 153.6). All in every state.
5. Contact: description damage = `*0x2D6FCC` = 10.0, `hdAsEnemyBodyHitPlayers` while hit points > 0 (test
   distance `0.1 * 135 + 0.9 * 128` = 128.7).
6. Hit timers, flash, hit list freed.

There is no shot, no timer, no retreat and no height change: the y of the node is 100 every frame and the
forward vector has no y part [H]. The Crow is the stage's tough enemy: 17 hit points against 1 or 3 for the
Twists, and its bite does 40.

### Drawing [H]

Model position = node position with y = 0; node y = 100; model rotation = node rotation; color from B; the
stretched blob shadow (`0x1B6E30`, sizes 128 and 256, turned by the yaw) while hit points > 0.

| Item | Value |
|---|---|
| Hit points | 17.0 |
| Radius | 128 (wall sphere 153.6; contact test 128.7) |
| Speed | 5.0 |
| Turn rate | 0.1 of the angle difference per frame |
| Bite | trigger 202.5 units and dot > 0.99; hit at animation frame 14; cone 200 units, cosine > 0.25; 40 damage |
| Contact damage | 10.0 |
| Animation | 0 = move loop, 1 = bite, 2 = death; step 0.5 |
| Scale | 1.5..1.6 uniform, random per Crow |
| Removal | 2000 units (x, z) from the players' average position |

## 7. Twist Ball (id 0x33) and its delayed creation

### `hdAsTwistBallBornProc` (0x187620) [H]

Started by a Twist A, B or C with an argument block: parent node, reserved ball pool entry, delay 30.0,
template, stats. Each frame:

- Parent state 0x13: the pool entry is returned and the task ends.
- Delay -= dt while game flags `0x9` (pause) are clear.
- Delay <= 0: an enemy task with id 0x33 is created (`0x191960`), the reserved pool entry becomes its model,
  template `0x2D6D14` and stats `0x2D6AF8` are copied, node flags `0x1 | 0x2 | 0x4` are set; forward =
  (0, 0, 1) rotated by the parent's yaw **at this moment**; position = parent position + forward *
  `2 * parent radius` (200 units ahead), y = 100. The task ends.
- Otherwise, if the parent's hit points are <= 0: the entry is returned and the task ends (a shooter killed
  within the 30 frames does not fire).

There is no muzzle bone: the origin is computed from the parent's sphere center and yaw.

### `Enemy48_hdAsTwistBulletProc` (0x186F30) [H]

- Start: `0x18CEB0`; model added to the scene, animation 0, loop mode; model position and rotation copied
  from the node; three random spin rates of -8..8 degrees per frame; waits while game flag `0x1` is set; node
  flag `0x4` cleared (it can be shot); trail effect kind 0xC (texture `*0x3DFE80`, count 4, at the position,
  direction = forward, parameters `+0x50..+0x6C`: 256, 1, 1, 8, 0.1, 4, 0.05, 30, color (192, 160, 64, 255));
  sound `*0x3CE6BC` (gp - 0x7E34) = 0x31.
- Each frame, when not paused: scale wobble around 1 with range 0.5 (`0x18E2D0(1.0, 0.5, 0.5 * dt)`);
  rotation += spin * dt; in state 0: position += forward * 8.0 * dt, y = 100. It never turns (no homing), has
  no life timer and is not removed by distance.
- Hits: it reads its own hit list. Every record from player 0 or 1 subtracts its damage with no lockout or
  resistance; at <= 0 the player gets 200 points and the ball ends. No combo, no kill count, no sound.
- Player damage: `hdAsPlayersHitBySphere(0.0, position, description)` with description word 1 = **25.0**:
  every active player with invulnerability timer <= 0 nearer than `0.5 * 135` = 67.5 units (3D) gets the
  record; a hit ends the ball.
- Walls: `hdAsStageSphereHitWalls(radius 32, ...)`; any contact with a wall or door ends the ball.
- States 0x12 and 0x13 end it (0x13 without the burst).
- End: effect kind 3 burst (texture `*0x3DFE84`, 4 sprites, direction (0, 1, 0), parameters `+0x50..+0x88`:
  256, 320, 2, 4, 16, 32, 0, 1.0, 4.0, 1.0, 0.075, -10000, 0, 10, 10; color (255, 0, 0, 192) from
  `0x191670`), then `0x18D8E0`: model returned, node removed.
- Drawing: model position and rotation = the node's (the model is at y = 100, unlike the walking enemies); a
  round shadow of radius 32 at y = 1.

It is the Yellow Ball of stage 0 with speed 8 instead of 10 [M].

| Item | Value |
|---|---|
| Hit points | 0.01 (any shot destroys it, 200 points) |
| Radius | 32 (walls); player test 67.5 |
| Speed | 8.0, straight along the shooter's yaw |
| Damage | 25.0 |
| Delay | 30 frames after the shooter enters state 8 |
| Origin | shooter position + forward * 200, y = 100 |
| Range at 8 per frame | no limit; it flies until it meets a wall, door, player or shot |

## 8. Twist C Gen, the generator (id 0x34, `Enemy49_hdAsTwistCGenProc` 0x1878B0)

Not an enemy in the usual sense [H]: one task, no model, no template, no stats, node id 0x34, state 0x12,
flags `0x3F`, at the origin. It is invisible and cannot be destroyed. It runs until its node gets state 0x13
(boss phase), then unlinks its node and ends.

- Start: 17 timers, one per point of the table `0x2D6E30` (section 1), each
  `(10 + random 0..5) * 60` = 600..900 frames.
- Each frame: dt is 0 while game flags `0x9` (pause) are set; there is no test of the stage-start flag
  `0x100000` (stage 4's generator has one). For each of the 17 points: timer -= dt. When it is <= 0:
  - timer = `(3 + random 0..2) * 60` = 180..300 frames (in every case);
  - point = (x, 0, z); `0x152DA0(0.0, 0.0, point)` must be true: the point projects **inside the screen with
    no margin** (both float arguments are 0, read from the machine code at `0x187A90..0x187AD4`); and a
    Twist C model must be free (`0x191A50(0x31)`);
  - then `0x1917C0(0x31, template 0x2D6C88, stats 0x2D6AC0, animation 0, loop)` at (x, 0, z), model position
    and rotation copied from the node (rotation 0, facing +z), state 7.
- No distance test, no line-of-sight test, no count of spawns, no sound; the effects are made by the Twist C
  itself.

What it is [M]: 17 places where Twist C come out while the player can see the place; they walk 100 units
toward +z (down the screen with the stage camera, [L]) and then chase. Limits [H]: per point one Twist C per
180..300 frames while the point is on screen, none in the first 600..900 frames of the stage; over the whole
stage at most 5 Twist C alive (the pool).

## 9. Files in ZAKOST05.FBC

Container order [H] (fbc_list.py on the original file):

| Slot | Entry | Contents |
|---|---|---|
| 0 | `zako05Tex.rp2` | texture dictionary: `Monster6-1_Texture1` (256 x 256, 8-bit), `Monster6-1_Texture3` (64 x 64, 4-bit), `Monster6-1_Texture2` (256 x 256, 8-bit), `Monster6-2_Texture` (256 x 256, 8-bit); as in stages 3 and 4 the file also holds a small clump (24 vertices, 12 triangles, 3 materials) after the dictionary, which the loader does not use [L] |
| 1 | `zako05A.fbc` | group 0 `Model.fbc`: `enm05A.dff`, `enm05A.dff` (a second entry with the same name), `enm05B.dff`; group 1 `Anm.fbc`: `enm05A_00.anm` .. `enm05A_04.anm` |
| 2 | `zako05C.fbc` | group 0 `Model.fbc`: `enm05C.dff`; group 1 `Anm.fbc`: `enm05C_00.anm` .. `enm05C_02.anm` |
| 3 | `zako05D.fbc` | group 0 `Model.fbc`: `enm05D.dff`; group 1 `Anm.fbc`: `enm05D.anm` |

Model handles in order (`0x193210`): 0 = `enm05A` (first), 1 = `enm05A` (second), 2 = `enm05B`, 3 = `enm05C`,
4 = `enm05D`; the pool table binds them to ids 0x2F, 0x30, 0x31, 0x32 and 0x33. The three Twist models share
the animation set of `zako05A.fbc`. The unpacked folder names the second entry `enm05A.slot001.dff`.

Models [H] (rwchar.py info, rwps2.py info, rw_dump.py):

| Model | Id | Geometry | Texture |
|---|---|---|---|
| `enm05A.dff` (first) | 0x2F Twist A | skinned, 27 bones (vertices use bones 0-19), up to 4 weights per vertex; 46 vertices, 68 triangles, 1 material; vertex colors 40..255; bounds x -157.1..-58.6, y -14.8..52.0, z -86.3..-21.1 | `Monster6-1_Texture1` |
| `enm05A.dff` (second) | 0x30 Twist B | the same file byte for byte (SHA-256 equal) | `Monster6-1_Texture1` |
| `enm05B.dff` | 0x31 Twist C | skinned, 27 bones (the same skeleton ids, vertices use bones 0-19), up to 4 weights; 46 vertices, 68 triangles, 1 material; bounds x -141.8..-54.3, y -2.9..56.4, z -76.5..-18.5; the same file size as `enm05A.dff` | `Monster6-1_Texture2` |
| `enm05C.dff` | 0x32 Crow | skinned, 56 bones (vertices use bones 0-54), up to 4 weights; 1601 vertices, 1220 triangles, 1 material; bounds x -106.6..217.3, y -136.5..109.7, z -140.5..96.0 at scale 1 | `Monster6-2_Texture` |
| `enm05D.dff` | 0x33 Ball | not skinned (one frame with an animation hierarchy); 47 vertices, 80 triangles, 1 material | `Monster6-1_Texture1` |

The bounds are those of the stored vertices (bind pose); the Twist meshes are stored well away from the
origin, so the skeleton moves them into place. `Monster6-1_Texture3` is named by none of the five models.

Animations (index in `Anm.fbc`; lengths from rwchar.py anim, converted to the 24-per-second timeline; game
frames at step 0.5) [H for lengths and indexes, M for the roles' names]:

| Index | File | Seconds | Frames (24/s) | Game frames | Used for |
|---|---|---|---|---|---|
| 0 | `enm05A_00.anm` | 1.667 | 40 | 80 | Twist A, B, C walk loop (state 0; also states 0xC and 7's end) |
| 1 | `enm05A_01.anm` | 1.667 | 40 | 80 | Twist A, B, C shoot (state 8); the ball appears at game frame 30 (authored frame 15) by a timer, not by a frame test |
| 2 | `enm05A_02.anm` | 1.667 | 40 | 80 | Twist C lunge (state 1): frames 20..25 are the moving and damaging window, sound at 20 |
| 3 | `enm05A_03.anm` | 1.500 | 36 | 72 | Twist A, B, C death (state 3), played once |
| 4 | `enm05A_04.anm` | 1.667 | 40 | 80 | Twist C walking out (state 7); the file is byte-identical to `enm05A_00.anm` |
| 0 (Crow) | `enm05C_00.anm` | 0.958 | 23 | 46 | move loop (state 0) |
| 1 (Crow) | `enm05C_01.anm` | 0.958 | 23 | 46 | bite (state 1); hit and sound at frame 14 (game frame 28) |
| 2 (Crow) | `enm05C_02.anm` | 1.500 | 36 | 72 | death (state 3), played once |
| 0 (Ball) | `enm05D.anm` | 0.333 | 8 | 16 | ball, looping (1 node, 2 keys) |

Key counts: `enm05A_00` and `_04` 27 nodes / 567 keys, `_01` 27 / 756, `_02` 27 / 729, `_03` 27 / 810;
`enm05C_00` 56 / 195, `_01` 56 / 308, `_02` 56 / 330. Animation frame numbers tested by the stage 5 code:
20.0, 25.0 and the event frame 20.0 (Twist C), event frame 14.0 (Crow) [H].

## 10. Sounds [H]

| Id | Slot file (bank 2) | Used by |
|---|---|---|
| 0x2F (47) | `SE018.vag` | Twist C lunge at animation frame 20 (`*0x3CE6B8`, gp - 0x7E38; 0x1883A0). The Purple Slime's bite sample |
| 0x31 (49) | `SE020.vag` | Twist Ball fired (`*0x3CE6BC`, gp - 0x7E34; 0x186F30). The same sample as the Yellow Ball of stage 0 |
| 0x38 (56) | `SE027.vag` | Twist A, B, C or Crow killed (`0x1911D0`, ids 0x2F-0x33) |
| 0x3C (60) | none: slot 60 is empty in `SE_BANK2.FBC` (it is `SE031.vag` in bank 3, the boss room bank) | Crow bite at animation frame 14 (`*0x3CE6C0`, gp - 0x7E30; 0x187B90). In the stage itself this id has no sample, so the bite is probably silent [M] |
| 0x49 (73) | `SE044.vag` | any of them hit by a shot (`0x18DEC0`) |

All through `hdAsSePlay` (0x1B5C70). There is no sound for a Twist C appearing, for the generator, for a ball
ending, or for a ball being shot down.

## 11. Other things a port needs

- Stage start (-1990, 2730): 34 walkers at their spline starts (the 10 nearest active), 32 Twist B on their
  home points (the 8 nearest active), the generator task. The nearest Twist B home is 934 units away (#1),
  the nearest generator point 1174 (#14), the nearest walker start 2262 (#0) [M, arithmetic].
- Timeline at dt = 1 [M, arithmetic]: wave Crows from frame 300 after the start phase; the first Twist C at
  an on-screen generator point 600..900 frames after the stage's enemy tasks start; the first balls from
  Twist A and B after 900..1200 frames of being active (their timers only run with a model, and Twist B's
  only while walking a leg).
- The ball pool of 5 is shared by 10 active Twist A, 8 active Twist B and up to 5 Twist C. A shooter that
  finds no free ball skips the shot (Twist A and B after aiming, Twist C without aiming) and waits another
  180..300 frames. An instance comes back when its ball ends.
- Twist A and B aim at where the player **was** when the timer ended and fire only when within 1 degree; with
  the turn rate of 0.2 per frame an aim from 90 degrees takes about 21 frames [M, arithmetic], then 30
  frames to the ball. Twist C fires along whatever its yaw is.
- Only the nearest player is ever targeted; with two players the target is chosen again at each shot decision
  (all Twists) and kept between decisions by Twist C and the Crow until it dies or is frozen.
- Cone attacks (`hdAsPlayersHitByCone`) ignore the player's invulnerability timer when adding the record; the
  player side still accepts one hit per 120 frames (logic_stage_player.md).
- Damage per hit: contact 10, ball 25, Twist C lunge 30, Crow bite 40.
- Enemies that push each other: Twist C and Crow push away from every enemy with hit points > 0 and without
  flag `0x1`; that is other Twist C and Crows only, since the walkers, Twist B and balls have flag `0x1`.
- Pits: Twist C and Crow cannot be moved to a place without floor below (the frame's whole movement is
  undone). Walkers and Twist B never test the floor; the ball flies over anything at y = 100.
- Doors: stage 5 has only the exit door (logic_stage_player.md); the wall functions include doors, so it
  stops Twist C, Crow and balls where its leaves are.
- On screen and shots: only on-screen nodes can be shot (stage 0 document). A Twist C can be shot while it
  walks out (state 7) but does no contact damage then.
- A walker or Twist B without a model keeps its node where it stopped and still does contact damage there,
  invisibly; since the nearest 10 / 8 always have models this can only matter far from the players [M].
- The enemy time scale multiplies path advance, all movement, the shot, born and generator timers and all
  animation steps; hit lockout and flash timers ignore it.
- Boss phase: every node gets state 0x13; the two owner tasks, the generator, every Twist C, Crow and ball
  end, and a pending `hdAsTwistBallBornProc` returns its reserved instance.
- Per-difficulty data: only the 0.001 hit point rule and the wave timing and chance tables.
- Yaw convention as in stage 0 (yaw 0 faces +z).

## Not determined

- What the creatures look like and the poses of the animations; the role names (walk, shoot, lunge, walking
  out, bite) come from the states that select them. Whether the Crow's model hovers above the floor (its mesh
  spans y -136.5..109.7 around the model origin, which is drawn at y = 0, times the 1.5..1.6 scale) was not
  looked at: it depends on the skeleton's root translation in `enm05C_00.anm`.
- What animation mode `0x10` ("once") does to a walker that keeps walking after its animation ended (holds
  the last pose, or stops calling the callback); the model code (`0x14CC00` and below) was not traced. The
  same for the claim that the callback fires on every wrap of a looping animation (taken from stage 4).
- What `hdAsSePlay` does with an empty slot (id 0x3C in bank 2); taken to be silence.
- The looks of the effects (kinds 3 and 0xC) and the textures `*0x3DFE6C`, `*0x3DFE80`, `*0x3DFE84`; only
  the parameters were read.
- Stats word 0 = 0x32 for the Crow (node `+0x74`) and the constant 30.0 at `0x2D6FC8`: no reader found.
- Whether the 32 Twist B circles (radius 128 plus the body radius 100) and the 17 generator points with their
  100-unit walk along +z are clear of walls and pits; the stage collision files were not checked against
  them. Twist B has no wall or floor test, so nothing in the code keeps it out of a wall.
- Which screen direction +z is with the stage camera (the Twist C's walk-out direction).
- The player's center height (`P + 0x400`), which enters all 3D distances (cone ranges 180 / 200, trigger
  ranges 270 / 202.5, ball 67.5); 100 is assumed from the enemy heights, which makes them horizontal ranges.
- Whether a ball can still be created for a walker whose node was freed during the 30-frame delay (killed and
  finished off screen in under 30 frames): `hdAsTwistBallBornProc` reads the parent node without a validity
  test; the order of the tasks in that frame was not followed.
- The record blocks of the two owner tasks (0x2310 and 0x2100 bytes from the task heap `0x147D60`) are not
  freed in the routines; whether the task's end frees them was not followed.
- Placement record words 8-11.
- The share of wave points that pass the floor and wall tests in this stage's map.

## Proposed names

```
00189e80	Enemy44_hdAsTwistAProc	Twist A (id 0x2F): one task, 34 path walkers on STAGE05 Path.fbc, speed 5, shoot
001890c0	Enemy45_hdAsTwistBProc	Twist B (id 0x30): one task, 32 wanderers around home points at 0x2D6EC0, shoot
001883a0	Enemy46_hdAsTwistCProc	Twist C (id 0x31): chaser, lunge 30 (cone 180), shoots, made by the generator
00187b90	Enemy47_hdAsCrowProc	Crow (id 0x32): chaser, 17 hit points, bite 40 (cone 200), wave enemy
00186f30	Enemy48_hdAsTwistBulletProc	Twist Ball (id 0x33): straight shot, speed 8, damage 25
00187620	hdAsTwistBallBornProc	(parent, pool entry, delay 30, template, stats) creates the ball 200 units ahead
001878b0	Enemy49_hdAsTwistCGenProc	generator (id 0x34): 17 points at 0x2D6E30, Twist C when the point is on screen
0018ab10	hdAsTwistAnimEnd	animation-end callback of Twist A / B / C: 3 -> 0x11; 1, 2, 6, 7, 8 -> 0
0018aa30	hdAsCrowAnimEnd	animation-end callback of the Crow: 3 -> 0x11; 1, 2, 8 -> 0
0018abe0	hdAsCrowWaveSpawn	(pos) stage 5: one Crow, state 0
00191670	hdAsEnemyBulletEndColor	(id, out rgba) always (255, 0, 0, 192)
00146680	AngleToPointDeg	(0, from, to) yaw in degrees from one point to another
001467b0	AngleWrap180	(deg) wrap an angle difference
0014c8f0	ModelSetAnimModeCb	(speed, model, mode, func, arg) mode plus callback slots
002d6ec0	TwistBHomePositions	32 pairs x, z
002d6e30	TwistCGenPositions	17 pairs x, z
002d6fc0	TwistDamageTable	10 Twist C contact, 30 Twist C lunge, 30 unused, 10 Crow contact, 40 Crow bite
```

---

Part of the [MiSTer Boomer Shooter Collection](../../../README.md).
This project was developed with the assistance of AI.
