# Alien Syndrome (PS2): stage 3 regular enemies (the caterpillars and their nests)

How the regular enemies of stage 3 are spawned and how they behave, read from the decompiled listing
(`data/ghidra/annotated`), the tables in `AS.ELF` and the unpacked files. This document only says what
differs from [logic_enemies_stage0.md](logic_enemies_stage0.md),
[logic_enemies_stage1.md](logic_enemies_stage1.md) and [logic_enemies_stage2.md](logic_enemies_stage2.md);
the enemy ids, the placement record, the enemy control task, the wave function, the model pools, the node
and per-enemy block "B" layouts, the states, `hdAsEnemyApplyHits`, the push helpers and the sound table are
described there and are the same here. Same conventions: **[H]** the code or data shows it directly, **[M]**
mechanics shown and meaning inferred, **[L]** a guess that fits; `(0x......)` is the function a claim comes
from. "dt" is the frame scale (about 1.0 per 1/60 s frame, times the enemy time scale). All speeds and
timers are per 1/60 s frame. Everything marked [H] was read in the listing or in the data; nothing here was
verified by running the game. The stage 3 boss (Boss03) is not covered.

## What a port needs

| Item | Value |
|---|---|
| Enemy kinds in stage 3 | Ctpl (id 0x25, a caterpillar: one task that owns 4 body segments, each segment a full enemy node), Ctpl Gen (id 0x26, a placed, visible, destructible nest that creates caterpillars) |
| Shots, projectiles | none. Stage 3 enemies only hurt by contact |
| Path walkers | none (stage 3 has no `Path.fbc`) |
| Wave spawner | **none**. The wave function runs its timer and tests as in every stage, but it has no spawner call for stage 3, so nothing ever appears from the screen edge |
| Enemies at stage start | exactly 19 nests, one per placement record (table below). No caterpillar until a nest's first timer ends, 300 frames after the stage's start phase |
| Nest spawn rule | timer 300 frames at first, then a random 180..300; when it ends: if the nearest player is within 1600 units (3D) and at least 4 Ctpl models are free, one caterpillar of 4 segments is created at the nest. The timer restarts either way |
| Live caps (model pools) | Ctpl 16 instances = at most 4 caterpillars (a caterpillar keeps all 4 instances until its last segment has faded out); Ctpl Gen 19 (all used by the placements) |
| Hit points | segment 3.0 each (difficulty 3: 0.001 for segments 2-4; the first segment keeps 3.0, see section 3); nest 50.0 (not changed by difficulty 3) |
| Collision radius | 128 for a segment and for a nest; center height y = 100, model drawn at y = 0 |
| Speed | caterpillar 6 per frame; segments follow the leader's track 16 frames (96 units) apart. Nest does not move |
| Contact damage | **25** per touch for a segment and for a nest, test distance < `0.1 * 135 + 0.9 * 128` = 128.7 |
| Steering | leader snaps its heading to the nearest player every 90 frames, twice; then curves for 120 frames at a random 2..4 degrees per frame left or right; then 90 frames straight; repeat (390-frame cycle). Bounces off walls and doors like a ball |
| Killing a segment | 200 points each; the chain does not split: the segments behind close the gap, and when the first living segment dies the next one becomes the leader |
| Score | 200 per segment, 200 per nest |
| Despawn | the whole caterpillar is removed without effect when its **first** segment's position is over 2000 units (x, z) from the players' average position; nests never |
| Animation speed | Ctpl 1.0 authored frame (24 per second in the file) per game frame; nest 0.5 |
| Model scale | Ctpl 15.0 uniform, nest 30.0 uniform |
| Sounds (bank 2 slots) | 0x49 hit (SE044.vag), 0x3A segment or nest killed (SE029.vag) |
| Drops | none |

## 1. Spawning

### Type table and ids [H] (table `0x3A26E0`, 48-byte records, `0x191960`)

| Id | Table index | Routine | Display name (stats block) | Word 9 (extra work) |
|---|---|---|---|---|
| 0x22-0x24 | 31-33 | empty | - | - |
| 0x25 | 34 | `Enemy34_Ctpl_proc` 0x17CF20 | "Ctpl" | 0x400 |
| 0x26 | 35 | `Enemy35_Ctpl_Gen_proc` 0x17C770 | "Ctpl Gen" | 0 |
| 0x27 | 36 | `Enemy36_hdAsBoss03Proc` 0x1717A0 | boss, not covered | 0 |
| 0x28 | 37 | empty | (a model-only id of the boss room) | - |

Nothing else belongs to the stage [H]: the only code that creates or reserves id 0x25 is the nest and the
caterpillar routine itself (grep of the listing for `0x191960(0x25)`, `0x191720(0x25)`, `0x191B20(0x25)`),
and id 0x26 appears only in the placement table. The boss room tables hold only the boss: pools
`0x2D3E10[3]` = `0x3A13C0`: ids 0x27 x 1, 0x28 x 1; placements `0x2D3E50[3]` = `0x3A16D0`: one record, id
0x27 at the origin [H].

### Placement records (table `0x2D3E30[3]` = `0x3A19A0`) [H]

| # | Id | Position x, y, z | Rotation | Words 8-10 | Word 11 |
|---|---|---|---|---|---|
| 0 | 0x26 | -3230, 0, -2250 | 0, 0, 0 | 1, 1, 1 | -1 |
| 1 | 0x26 | -2700, 0, -3050 | 0, 0, 0 | 1, 1, 1 | -1 |
| 2 | 0x26 | -2660, 0, -2230 | 0, 0, 0 | 1, 1, 1 | -1 |
| 3 | 0x26 | -2660, 0, -1950 | 0, 0, 0 | 1, 1, 1 | -1 |
| 4 | 0x26 | -1800, 0, -1320 | 0, 0, 0 | 1, 1, 1 | -1 |
| 5 | 0x26 | -250, 0, -2350 | 0, 0, 0 | 1, 1, 1 | -1 |
| 6 | 0x26 | 1600, 0, -1320 | 0, 0, 0 | 1, 1, 1 | -1 |
| 7 | 0x26 | 2780, 0, -1480 | 0, 0, 0 | 1, 1, 1 | -1 |
| 8 | 0x26 | 2700, 0, -2700 | 0, 0, 0 | 1, 1, 1 | -1 |
| 9 | 0x26 | -2150, 0, 1100 | 0, 0, 0 | 1, 1, 1 | -1 |
| 10 | 0x26 | -2750, 0, 2120 | 0, 0, 0 | 1, 1, 1 | -1 |
| 11 | 0x26 | -2700, 0, 3120 | 0, 0, 0 | 1, 1, 1 | -1 |
| 12 | 0x26 | -1850, 0, 2300 | 0, 0, 0 | 1, 1, 1 | -1 |
| 13 | 0x26 | 0, 0, 2550 | 0, 0, 0 | 1, 1, 1 | -1 |
| 14 | 0x26 | 2150, 0, 1300 | 0, 0, 0 | 1, 1, 1 | -1 |
| 15 | 0x26 | 2500, 0, 1500 | 0, 0, 0 | 1, 1, 1 | -1 |
| 16 | 0x26 | 2800, 0, 1900 | 0, 0, 0 | 1, 1, 1 | -1 |
| 17 | 0x26 | 2500, 0, 2700 | 0, 0, 0 | 1, 1, 1 | -1 |
| 18 | 0x26 | 2700, 0, 3100 | 0, 0, 0 | 1, 1, 1 | -1 |

The list ends with id 0x3C; words 1 and 12-14 are 0. Each record starts one `Enemy35_Ctpl_Gen_proc` task,
which reads the position and the rotation (all zero) and then replaces the yaw by a random 0..360 degrees;
words 8-11 are not read [H] (0x17C770). Word 11 = -1 as in the generator records of stage 1.

The player start is (5, 2210). Only nest #13 (0, 2550), 340 units away, is within the 1600-unit spawn range
at the start; the next nearest are #12 at 1857 and #14 at 2330 [M, arithmetic].

### Model pools (table `0x2D3DF0[3]` = `0x3A11C0`) [H]

| Model index | Id | Instances | Model file |
|---|---|---|---|
| 0 | 0x25 Ctpl | 16 | `enm03.dff` |
| 1 | 0x26 Ctpl Gen | 19 | `enm03Gen.dff` |

The table has two records (the next address, `0x3A11E0`, is stage 4's table). `hdAsEnemyCtlProc` makes no
`0x192A70` call for stage 3 (only for stages 0, 1, 4 and 5), so there is no "nearest N keep a model" logic
[H] (0x191BA0).

### The wave function does nothing in stage 3 [H] (0x192570)

`0x192570` is unchanged and still runs: timer 300, then 60 / 30 / 15 / 0 frames, chance 60 / 80 / 90 / 99 %,
a point 128 pixels outside a random screen edge (stage 3 uses the normal four-edge rule; only stage 4 draws
its point differently), floor and wall tests. But the spawner call at its end exists only for stages 0, 1,
2, 4 and 5. For stage 3 it returns 1 without creating anything. A port can leave the wave function out for
this stage.

### The nest is the only source [H]

Every caterpillar comes from a nest (section 4). A killed nest never comes back, so the stage can be emptied
for good: with all 19 nests destroyed no new enemy can appear.

## 2. Shared data for stage 3

### Templates and stats [H]

| Stats / template | Name | Hit points | Second | Speed | Radius | Score |
|---|---|---|---|---|---|---|
| `0x2D5BF0` / `0x2D5C60` | Ctpl | 3.0 | 100.0 | 6.0 | 128 | 200 |
| `0x2D5C28` / `0x2D5CEC` | Ctpl Gen | 50.0 | 100.0 | 3.0 (never used) | 128 | 200 |

The other stats words are as in stage 0 (1, state 0, 1.0, 10.0, resistance 0). Nothing varies by difficulty
except the 0.001 hit point rule (`0x18CEB0`), which the stage 3 code applies only to segments 2-4 of a
caterpillar (below).

### Block B values set by the stage 3 routines [H]

| Offset | Value |
|---|---|
| `0x1C` | color (255, 255, 255, 255) |
| `0x2C` | 1.0 (effect size) |
| `0x58` | 160.0, -1.0 (Ctpl only; filled in but `hdAsPlayersHitByCone` is never called, so no melee) |
| `0x60` | hit description; word 1 (damage) = **25.0** for both kinds |

B `+0x04` (target) and `+0x30` (distance) are not used by the caterpillar; the nest stores the nearest player
and its distance there only as temporaries.

### States used in stage 3

| State | Meaning |
|---|---|
| 0 | Ctpl: moving straight (leader) / following; nest: alive |
| 0xC | Ctpl leader: curving |
| 3 | Ctpl segment dying (death animation 1) |
| 0x11, 0x12, 0x13 | fading out, finished, told to end (as in stage 0) |

The nest also tests for states 3 and 6, but nothing enters them [H] (0x17C770).

Animation-end callback of a segment, `0x17DEF0` [H]: state 3 -> stop the attached effects, state 0x11.
Nothing else. The nest has no callback. (`0x17C680`, the function before the nest in the listing, is the
callback of the stage 4 Spitters, not of stage 3.)

### Common pieces [H]

- Kill sound 0x3A for ids 0x25 and 0x26 (`0x1911D0`). Effect color (`0x191290`): ids 0x25 and 0x26
  (100, 192, 160, 255).
- Hit and death handling by `hdAsEnemyApplyHits` as in stage 0: lockout, hit effect, sound 0x49, flash,
  200 points to the killing player, death effect, kill count, combo.
- No size wobble, no pit test, no push against other enemies (`0x18D080` is not called by either routine).

## 3. Ctpl, the caterpillar (id 0x25, `Enemy34_Ctpl_proc` 0x17CF20)

One task per caterpillar. It keeps a table of four 0xC0-byte segment records on its stack (`alive`, node,
pool entry, model, block B, callback argument) and updates all segments itself [H].

### Start [H]

- Segment 1 is the task's own node, created by the nest with a pool instance, the template, the stats,
  state 0, the nest's position and rotation.
- Segments 2-4: while a Ctpl model is free (`0x191A50(0x25)`), up to three more nodes without a task
  (`0x191720(0x25)`), each with template `0x2D5C60`, stats `0x2D5BF0`, a pool instance (`0x191B20(0x25)`)
  and the difficulty 3 rule `0x18CEB0`. Because the nest only spawns with 4 or more free instances, a
  caterpillar always has 4 segments [M]; the code would also run with fewer.
- `0x18CEB0` is called for segments 2-4 only; neither the nest nor this routine calls it for the first
  segment, so in difficulty 3 the first segment keeps 3.0 hit points while the others die to any hit [H for
  the calls; M that no other code changes it].
- Per segment `i` (0..3): animation 0 started at `i / 4` of its length (`0x14C220` gives the length, 16
  frames, so the segments start at frames 0, 4, 8, 12 and wriggle out of phase), loop mode, callback
  `0x17DEF0`, animation step 1.0, block B as in section 2, model added to the scene, model scale
  (15, 15, 15).
- No node flags are set: every segment is an obstacle for other enemies, a missile target and can be hit.
- Track history: an array of `4 * 16` = 64 positions, all filled with the spawn position (the model
  position the nest wrote).
- Task variables: move timer 0, turn rate 0, aim counter 0, history timer 1.0.

So all four segments start on top of each other at the nest and come out one after another, 16 frames
apart.

### Each frame, when not paused [H]

The loop runs while the **first** segment's node state is not 0x13.

1. Removal: if the first segment's position is over 2000 units (x, z) from the players' average position
   (`0x18EE80`): the task ends, all four nodes and models are released, no score, no effect. The test always
   uses the first segment's node, also after that segment has been killed (its position then stays where it
   died), so a headless caterpillar is removed by the distance of its dead head [H].
2. History timer -= dt.
3. **Leader** = the first segment whose `alive` flag is set. Its state, with the task's move timer:
   - **State 0 (straight).** timer -= dt. When it reaches 0, aim counter + 1:
     - counter 1 or 2: `hdAsEnemyNearestPlayer(leader position)`; timer = 90; if a player was found the yaw
       is **set** (no easing) to the direction of that player (`0x146680`, atan2(dx, dz) in degrees), wrapped
       to 0..360.
     - counter 3: timer = 120, state 0xC, counter = 0, and a new turn rate: 50 % `+(2 + r)`, 50 %
       `-(2 + r)` degrees per frame with `r` = random 0..2.
   - **State 0xC (curving).** timer -= dt; when it reaches 0: timer = 90, state 0. yaw += turn rate * dt,
     wrapped. In 120 frames the leader turns 240..480 degrees on a circle of radius about 86..172 units
     [M, arithmetic].
   - Timeline of a new caterpillar at dt = 1 [M]: frame 0 aim at the nearest player; frame 90 aim again;
     frame 180 start curving; frame 300 straight on whatever heading the curve ended with; frame 390 aim;
     frame 480 aim; frame 570 curve; and so on, a 390-frame cycle. It never eases toward the player and does
     not react to distance or line of sight.
   - Move: forward = (0, 0, 1) rotated about y by the yaw; position += forward * 6.0 * dt (speed from the
     stats block).
   - Walls: `hdAsStageSphereHitWalls(0.5 * radius = 64, 0, position, 0, 1)` pushes the leader out of walls
     and doors (y kept). If it touched: a line test (`hdAsStageLineHitWalls`) from the position before the
     push to the pushed position + forward * 1000; if that hits a wall, the forward vector is reflected on
     the wall's normal (`Vec3Reflect`, out = v - 2 (v . n) n, normalized) and the yaw is set to the
     direction of the reflected vector. So the caterpillar bounces off walls and doors at the mirror angle
     and then keeps its state and timers. The next aim or curve overrides the bounce heading as usual.
   - No pit test, no enemy-to-enemy push.
4. History: entry 0 = the leader's position (every frame). When the history timer is <= 0: timer += 1.0 and
   all entries move one place down (entry k = old entry k - 1). So entry k is where the leader was k frames
   ago (k frames of dt = 1).
5. **Followers**: the living segments are counted from the leader (j = 0, 1, 2, ...). Living segment j > 0
   gets position = history entry `16 * j` and yaw = the direction from itself to the living segment in
   front of it (set, no easing). At 6 units per frame the segments are 96 units apart along the leader's
   exact track, corners and bounces included; with a radius of 128 their spheres overlap. Followers do no
   wall test of their own.
6. Every segment, living or not: animation advances by `1.0 * dt`. By state:
   - 0 or 0xC: `hdAsEnemyApplyHits`. On a kill:
     - if no living segment is ahead of it (it was the leader): the history is moved up by 16 entries
       (entry k = entry k + 16), so the next living segment becomes the leader exactly where it is and the
       ones behind keep their places;
     - otherwise nothing is moved, and from this frame on every segment behind it is one slot nearer the
       leader: they jump 16 entries (96 units) forward along the track at once and close the gap;
     - `alive` = 0, state 3, animation 1 from its start with a blend (blend time 1.0), "once".
   - 3: burn fade (`0x18E830`, 8 * dt) while a flame effect is attached; the callback sets 0x11 at the end
     of animation 1 (22 game frames).
   - 0x11: alpha -= 8 * dt; at 0 -> state 0x12 (about 32 frames).
   - A dead segment stays where it died; it is not moved again.
7. Every segment: contact `hdAsEnemyBodyHitPlayers` with 25.0 damage (the function itself skips nodes with
   hit points <= 0), hit timers, flash, hit list freed.

The new leader keeps its own node state (0) and the task's running timer, counter and turn rate; its
heading is the follower yaw it had, that is toward the segment that just died [H for the mechanics].

The chain never splits into two caterpillars: there is one leader and one history per task [H].

### Drawing and end [H]

- Every frame, also while paused: model position = node position with y = 0; node y = 100; model rotation =
  node rotation; color from B; a blob shadow sized by the radius (128) while hit points > 0. There is no
  off-screen test in the routine (shots still only reach on-screen nodes, stage 0 document).
- The task ends when all four segments are in state 0x12, when the first node gets state 0x13 (boss phase),
  or by the distance rule. Only then are the four nodes unlinked, the three extra nodes freed and all four
  model instances returned. So a caterpillar with one living segment still holds 4 of the 16 instances.

### Summary of the numbers [H]

| Item | Value |
|---|---|
| Segments | 4 (first = task node, 3 child nodes) |
| Hit points per segment | 3.0 |
| Radius per segment | 128 (wall sphere of the leader 64; contact test 128.7) |
| Speed | 6.0 |
| Segment spacing | 16 history entries = 16 frames = 96 units |
| Aim interval | 90 frames, twice, then curve |
| Curve | 120 frames at +-(2..4) degrees per frame |
| Contact damage | 25.0 |
| Score | 200 per segment (800 for a whole caterpillar) |
| Animation | 0 = crawl loop (16 frames), 1 = death (22 frames), step 1.0 |
| Scale | 15.0 |

## 4. Ctpl Gen, the nest (id 0x26, `Enemy35_Ctpl_Gen_proc` 0x17C770)

A visible, stationary, destructible enemy [H].

Start [H]:

- Takes a pool instance of id 0x26 (19 instances for 19 records); model added to the scene; animation 0 in
  loop mode (`0x14C8F0(1.0, model, 0, 0, 0)`); no callback; model scale (30, 30, 30).
- Template `0x2D5CEC` (radius 128), stats `0x2D5C28` (50 hit points, score 200). `0x18CEB0` is not called:
  50 hit points in every difficulty.
- Position and rotation from the placement record; then yaw = `(rand % 1000) * 0.001 * 360`. The yaw never
  changes afterwards.
- Node flag `0x1` (not an obstacle for other enemies). It stays a missile target and can be hit.
- Spawn timer = 300.

Each frame, when not paused **and while game flag `0x100000` (stage starting) is clear** [H]:

1. Spawn timer -= dt; animation advances by `0.5 * dt` (60 authored frames = 120 game frames per loop).
2. State 0:
   - When the timer is <= 0: timer = `(3 + random 0..2) * 60` = 180..300 frames. Then, if
     `hdAsEnemyNearestPlayer(position)` finds a player, the 3D distance to that player's center
     (`0x18EE30`) is <= 1600 and `0x191A50(0x25)` > 3 (four or more free Ctpl instances):
     - a Ctpl task is created (`0x191960(0x25)`) with a pool instance, template `0x2D5C60`, stats
       `0x2D5BF0`, state 0, position = the nest's position (center, y = 100), rotation = the nest's
       rotation; model position and rotation the same; animation 0, loop;
     - effect 3 (`VFXND_ScatterSprite`) at the nest's position with 32 sprites, texture `*0x3DFE84`,
       direction (0, 1, 0), parameters 256, 320, 2, 4, 16, 32, 0, 1, 4, 0.5, 0.075, -10000, 0, 30, 40, color
       (100, 192, 160) from `0x191290` with alpha `255 * 0.5`.
     - No sound, no animation change, no line-of-sight or on-screen test.
     - If a condition fails nothing is created and the next try is 180..300 frames later.
   - `hdAsEnemyApplyHits`; on a kill the state goes straight to 0x11 (there is no death animation).
3. State 0x11: alpha -= 8 * dt; at 0 -> state 0x12 and the task ends through `0x18D8E0` (model returned,
   node removed). State 3 (burn fade) is tested but never entered.
4. In every state: contact `hdAsEnemyBodyHitPlayers` with 25.0 damage (only while hit points > 0), hit
   timers, flash.

Drawing, every frame [H]: the model is taken out of the scene while the position is off screen
(`ScreenInsideMargin` 0x152DA0 with margins 128, 128) and put back when on screen; model position = node
position with y = 0, node y = 100; model rotation = node rotation; color from B; shadow of radius 128 while
hit points > 0.

Notes:

- Limits: per nest one caterpillar per 180..300 frames; over all nests at most 4 caterpillars alive (the
  16-instance pool); no count of spawns, no life time. A nest is never removed by distance and never
  respawns.
- Destroying a nest gives 200 points, the kill sound 0x3A and the usual death effect of
  `hdAsEnemyApplyHits`; caterpillars it made live on.
- The first caterpillar of a nest aims at the nearest player on its first frame, so the nest's random yaw
  does not show in its path [M].
- With the time scale at 0 (option attack) the timer stands still.

## 5. Files in ZAKOST03.FBC

Container order [H] (fbc_list.py on the original file):

| Slot | Entry | Contents |
|---|---|---|
| 0 | `zako03Tex.rp2` | texture dictionary: `Monster4_Nest_Texture` (256 x 256, 8-bit), `Monster4_Texture` (256 x 256, 8-bit); the file also holds a small clump (24 vertices, 12 triangles, 2 materials naming the two textures) after the dictionary, which the loader does not use [L] |
| 1 | `zako03.fbc` | group 0 `Model.fbc`: `enm03.dff`; group 1 `Anm.fbc`: `enm03_00.anm`, `enm03_01.anm` |
| 2 | `zako03gen.fbc` | group 0 `Model.fbc`: `enm03Gen.dff`; group 1 `Anm.fbc`: `enm03Gen_00.anm` |

Model handles in order (`0x193210`): 0 = `enm03`, 1 = `enm03Gen`; the pool table binds them to ids 0x25 and
0x26.

Models [H] (rwchar.py info, rwps2.py info):

| Model | Id | Geometry | Texture |
|---|---|---|---|
| `enm03.dff` | 0x25 | skinned, 13 bones, up to 3 weights per vertex; seven atomics: 84 vertices / 116 triangles, then 36 / 22, 68 / 44, 70 / 40, 36 / 22, 68 / 44, 70 / 40 (432 vertices, 328 triangles in all) | `Monster4_Texture` |
| `enm03Gen.dff` | 0x26 | skinned, 26 bones, up to 2 weights per vertex; eleven atomics: one of 194 vertices / 144 triangles and ten of 48 / 46 (674 vertices, 604 triangles in all) | `Monster4_Nest_Texture` |

One `enm03` instance is one body segment; a caterpillar is four instances [H]. The first geometry of
`enm03` has bounds x -3.5..4.0, y -3.0..2.3, z -3.2..3.2 in model units, about 110 units across at scale
15 [M]. The first small geometry of `enm03Gen` spans x -0.1..2.5 (about 78 units at scale 30); the bounds of
the whole nest were not computed.

Animations (index in `Anm.fbc`; lengths from rwchar.py anim, converted to the 24-per-second timeline) [H for
lengths and indexes]:

| Index | File | Seconds | Frames (24/s) | Game frames | Used for |
|---|---|---|---|---|---|
| 0 | `enm03_00.anm` | 0.667 | 16 | 16 (step 1.0) | segment crawl, looping; the four segments start at frames 0, 4, 8, 12 |
| 1 | `enm03_01.anm` | 0.917 | 22 | 22 (step 1.0) | segment death (state 3), played once |
| 0 (nest) | `enm03Gen_00.anm` | 2.500 | 60 | 120 (step 0.5) | nest idle, looping |

`enm03_00` has 13 nodes and 41 keys, `enm03_01` 13 nodes and 76 keys, `enm03Gen_00` 26 nodes and 121 keys.
No animation frame number is tested by the stage 3 code (no animation events).

## 6. Sounds [H]

| Id | Slot file (bank 2) | Used by |
|---|---|---|
| 0x3A (58) | `SE029.vag` | segment or nest killed (`0x1911D0`, ids 0x25 and 0x26) |
| 0x49 (73) | `SE044.vag` | segment or nest hit by a shot (`0x18DEC0`) |

Both through `hdAsSePlay` (0x1B5C70). Neither stage 3 routine calls a sound function itself: there is no
sound for a spawn, for a wall bounce or for movement.

## 7. Other things a port needs

- Stage start: 19 nests and nothing else. The nest timers do not run during the stage's start phase (game
  flag `0x100000`); 300 frames after it the nest near the start (#13) releases the first caterpillar, which
  heads straight for the nearest player.
- All 19 nests share the same timer start, so nests in range fire together at first and drift apart with
  the random reloads. With several nests in range the pool of 16 decides: only 4 caterpillars can exist,
  and a nest whose timer ends while fewer than 4 instances are free waits a full new interval.
- Caterpillars more than 2000 units (x, z) from the players' average position disappear, which frees their
  instances for nests nearer to the players (spawn range 1600).
- A segment is a normal enemy node: it blocks the push-apart of other enemies (none exist in this stage),
  can be targeted by missiles, and gives score, kill count and combo per segment.
- Contact damage is 25 here, against 10 in stages 0-2; one hit per 120 frames on the player side as usual.
- Doors: the leader is pushed by doors and bounces off them like walls (the wall functions include doors).
  Followers can cut through a wall corner or a closing door, because they only replay the leader's track.
- The camera zone of stage 3 (x -270..270, z -1440..1617, logic_stage_player_2.md) has no effect on the
  enemies.
- The enemy time scale multiplies the caterpillar's timers, movement, history shifting and animation and
  the nest's timer and animation; hit lockout and flash timers ignore it.
- Boss phase: every node gets state 0x13; the caterpillar task ends because its first node is among them.
- Per-difficulty data: only the 0.001 hit point rule for segments 2-4. The wave tables are read but have no
  effect in this stage.

## Not determined

- Whether the nest positions lie on the floor and how close to walls; the stage collision files were not
  checked against the 19 records.
- Why the first segment is left out of the difficulty 3 rule (it looks like an oversight); only the calls
  were read, the game was not run.
- The exact result of the follower yaw while segments still sit on the same point at the start (direction
  of a zero vector in `0x146680`).
- What `hdAsStageSphereHitWalls` returns for a door versus a wall, and the wall-normal field of the line
  test result (taken to be at result `+0x14`, the address passed to `Vec3Reflect`) [M].
- The history buffer is taken from a task heap (`0x147D60`) and is not freed in the routine; whether the
  task's end frees it was not followed.
- The look of effect 3 and its texture `*0x3DFE84`; only the parameters were read.
- The poses of the animations (only lengths and key counts were read), and the whole-model bounds.
- The small clump inside `zako03Tex.rp2`.
- Whether the option attack's enemy sweep handles the segments differently from other enemies (they lack
  node flag `0x20`, so they are not skipped).
- Placement record word 11 (-1) and words 8-10.

## Proposed names

```
0017cf20	Enemy34_Ctpl_proc	caterpillar (id 0x25): one task, 4 segment nodes, leader + 64-entry track history
0017c770	Enemy35_Ctpl_Gen_proc	nest (id 0x26): 50 hit points, makes a caterpillar every 180..300 frames within 1600
0017def0	hdAsCtplAnimEnd	animation-end callback of a segment: state 3 -> 0x11
0017c680	hdAsSpitterAnimEnd	(stage 4, not stage 3) animation-end callback next to the nest in the listing
0014c220	ModelGetAnimLength	(model, layer, index) length in 24-per-second frames
0014c8f0	ModelSetAnimModeEx	(speed, model, mode, a, b)
00146680	AngleToPointDeg	(add, from, to) atan2(dx, dz) in degrees
```

---

Part of the [MiSTer Boomer Shooter Collection](../../../README.md).
This project was developed with the assistance of AI.
