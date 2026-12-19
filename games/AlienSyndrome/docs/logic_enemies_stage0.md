# Alien Syndrome (PS2): stage 0 regular enemies (the slimes)

How the regular enemies of stage 0 are spawned and how they behave, read from the decompiled listing
(`data/ghidra/annotated`), the tables in `AS.ELF` and the unpacked files. Same conventions as the other
logic documents: **[H]** the code or data shows it directly, **[M]** mechanics shown and meaning inferred,
**[L]** a guess that fits; `(0x......)` is the function a claim comes from. "dt" is
`timeScale * (60.0 / *0x3DA098) * *0x3DA0A0`, about 1.0 per frame at 60 frames per second, where `timeScale`
is the float at enemy work `+0x6C90`. All speeds and timers are per 1/60 s frame and are multiplied by dt
unless noted. Nothing here was verified by running the game.

Offsets used: enemy work `EW = *0x3E0170`; an enemy list node is "node" (0xA8 bytes; the entity header E of
the other documents starts at node `+0x14`); player-control work `W = *0x3E016C`.

## What a port needs

| Item | Value |
|---|---|
| Enemy kinds in stage 0 | Pink Slime (path walker), Purple Slime (chaser that bites and splits), Yellow Slime (keeps its distance and spits), Yellow Ball (the spit) |
| Pink Slimes | exactly 57, one per path spline `STAGE00.FBC/Path.fbc/0000.spl`..`0056.spl`, created once at stage start, never respawned |
| Pink Slimes that are active | only the 10 nearest to the players (the size of the model pool); the others stand still and are not drawn |
| Pink speed | 5.0 units per frame along its spline, forward from control point 0, looping forever |
| Wave spawner | first attempt after 300 frames; then every 60 / 30 / 15 / 0 frames (difficulty 0-3); each attempt passes with chance 60 / 80 / 90 / 99 % |
| Wave spawn | one enemy per success: 50 % Purple, 50 % Yellow, on the floor under a random point 128 pixels outside one screen edge, only if no wall lies between it and the players' average position |
| Live caps (model pools) | Pink 10 visible, Purple 5, Yellow 5, Yellow Ball 3 |
| Hit points | 3.0 for all three slimes; 0.01 for the ball; difficulty 3: 0.001 for everything |
| Collision radius | Pink 128, Purple 100, Yellow 100, Ball 32; center height y = 100, model drawn at y = 0 |
| Speed | Pink 5, Purple 4 (8 while lunging), Yellow 4, Ball 10 |
| Contact damage | 10 per touch for every slime, test distance < `0.1 * 135 + 0.9 * radius` (128.7 Pink, 103.5 Purple and Yellow) |
| Purple bite | starts within 405 units when facing the target; 10 damage to every player within 160 units, at animation frame 50 (about game frame 33) |
| Yellow spit | when 320 < distance < 512 with a clear line; ball appears 35 frames later; next shot 180-300 frames later |
| Ball | flies straight at 10 per frame; 25 damage within 67.5 units of a player; ends on a wall, a player, or any shot |
| Score | 200 per kill for all four (plus the combo bonus of `0x18D730`) |
| Despawn | Purple and Yellow are removed without effect when more than 2000 units (x, z) from the players' average position |
| Sounds (bank 2 slot numbers) | 0x49 hit (SE044.vag), 0x37 killed (SE026.vag), 0x2F Purple bite and Purple born (SE018.vag), 0x31 ball fired (SE020.vag) |
| Animation speed | 1.5 authored frames (24 per second in the file) per game frame |
| Models | `enm00A.dff` Pink, `enm00B.dff` Purple, `enm00C.dff` Yellow, `enm00_tama.dff` ball; five shared animations `enm00_00..04.anm` |
| Drops | none |

## 1. Spawning

### Enemy ids are type-table index + 3

`0x191960(id)` creates an enemy task with `TaskCreate(table[(id - 3)].proc, 0x7FFF, 0x8000,
table[(id - 3)].word9 + 0xA8, name)` from the type table at `0x3A26E0` [H]. So the numbers used everywhere in
the enemy code (node `+0x14`, the placement records, the model pools, the color and sound switches) are the
type-table index plus 3 [H]:

| Id | Table index | Routine | Display name (stats block) |
|---|---|---|---|
| 3 | 0 | `Enemy00_slime0_proc` 0x1863D0 | "Pink Slime" |
| 4 | 1 | `Enemy01_slime1_proc` 0x185240 | "Purple Slime" |
| 5 | 2 | `Enemy02_slime2_proc` 0x1846D0 | "Yellow Slime" |
| 6 | 3 | `Enemy03_slime2_ball_proc` 0x183FD0 | "Yellow Ball" |
| 7 | 4 | `Enemy04_boss00_proc` 0x161F20 | - |

This corrects GAME_LOGIC.md: the single stage-0 placement record "type 3" is **slime0**, not the slime2 ball.
Table word 9 (extra work size) is 0x4000 for slime0 and 0 for the others [H].

### The 60-byte placement record (tables `0x2D3E30[stage]`, `0x2D3E50[stage]`)

| Word | Offset | Meaning |
|---|---|---|
| 0 | `0x00` | enemy id (type index + 3); `0x3C` ends the list [H] (0x191BA0) |
| 1 | `0x04` | 0 in every record looked at; not read by the code seen [L] |
| 2-4 | `0x08` | position x, y, z [H] (read by `Enemy12_human_Gen_proc` 0x1820D0 into node `+0x1C`) |
| 5-7 | `0x14` | rotation in degrees [H] (same reader, into node `+0x28`) |
| 8-10 | `0x20` | 1.0, 1.0, 1.0; scale [L] (no reader found in the stage 0 code) |
| 11 | `0x2C` | 0 for stage 0; -1 in the generator records of stage 1; meaning unknown [L] |
| 12-14 | `0x30` | 0 |

`hdAsEnemyCtlProc` creates one task per record (at most 0x52) and stores the record pointer at node `+0xA4`
[H]. That the id passed to `0x191960` is word 0 is [M] (the decompiler dropped the argument).

Stage 0 has one record: id 3 at the origin with zero rotation (table at `0x3A2490`) [H]. It starts one
`Enemy00_slime0_proc` task, which ignores the record and owns all 57 Pink Slimes (below). The stage 0 boss
room table (`0x3A1470`) has one record with id 7 (boss00) [H].

### hdAsEnemyCtlProc (0x191BA0)

Setup [H]:

- Loads the stage's enemy file (`ZAKOSTnn.FBC`) with `0x193210` and builds the model pools with
  `0x192F70(pools, 0)` from the table `0x2D3DF0[stage]` (boss room: `0x2D3E10[stage]`): one 16-byte record
  `{ id, count, 0, 0 }` per loaded model, in model order. Stage 0 (`0x3A1100`):

  | Model index | Id | Instances |
  |---|---|---|
  | 0 | 3 Pink | 10 |
  | 1 | 4 Purple | 5 |
  | 2 | 5 Yellow | 5 |
  | 3 | 6 Ball | 3 |

  A pool entry is 0x150 bytes at `EW + 0xF0`: `{ in use, id, model index, pad, model object 0x140 bytes }`;
  `EW + 0x24` is the entry count, `EW + 0x70 + 4 * model` the pool size, `EW + 0xB0 + 4 * model` the free
  count. `0x191B20(id)` takes a free entry, `0x191AC0(entry)` returns it, `0x191A50(id)` returns the free
  count.
- Enemy work fields: `+0x00` flags (`0x1` models loaded, `0x10 | 0x20` stage enemies told to end, `0x100` boss
  room set loaded, `0x80000000` end), `+0x04` / `+0x08` first / last list node, `+0x0C` node count, `+0x10`
  running serial number (starts at 2), `+0x6C90` time scale (1.0), `+0x6C94` boss demo done, `+0x6C9C` and
  `+0x6CA0` = 100.0 (not followed), `+0x6CA4` boss position.
- Creates the placement tasks.

Each frame [H]:

1. Time scale: set to 0 when the number of active players (`0x3DFE38`) changes to less than 1, back to 1.0
   when it changes from 0 to more than 0; forced to 0 while game flag `0x400` or `0x2` is set. Other writers:
   `hdAsPlayerInput` 0x196D40 sets 0 and later 1.0 around the option attack [M], and `0x1455A0` sets 0 when
   the game is torn down.
2. Boss phase (game flag `0x8000`, once): every node gets state 0x13 (`0x186DC0`), and when no node is left
   the models are freed and the boss room set is loaded.
3. Wave timer, only while enemy flag `0x10`, game flag `0x100000` (stage starting) and game flags `0x9`
   (pause) are clear: `timer -= dt`; when `timer <= 0` it calls `0x192570` **every frame** until that
   returns nonzero, then `timer = reload[difficulty]`. The timer starts at 300. Reload = `(60 / rate) * 60`,
   `* 30`, `* 15` for difficulties 0-2, and 0 for difficulty 3 (the array has three values and is
   zero-filled), that is 60, 30, 15, 0 frames. (GAME_LOGIC.md says seconds; the unit is frames.)
4. `0x192CB0(point)`: for every node, node `+0x0C` = 1 if its position is on screen with a margin of half
   its radius in pixels (`0x152DA0`, `ScreenInsideMargin`), else 0; then the node list is sorted by 3D
   distance from `point`, nearest first. `point` is the players' average position `W + 4`, or a
   camera-attached object's position when the camera object has one (`camera object + 0xA4`) [M].
   Player shots only hit nodes whose `+0x0C` is nonzero (0x190CF0), so **an enemy can only be shot while it
   is on screen** [H].
5. Unless game flag `0x1000` (boss fight) is set: `0x192A70(3, 0)` for stage 0. It walks the sorted list over
   the nodes with id 3 and without node flag `0x10`: the first 10 (pool size of model 0) get a model
   instance if they have none, all later ones give theirs back [H]. So the 10 Pink Slimes nearest to the
   players have models.

There is no numeric cap on live enemies other than the model pools [H].

### The wave function (0x192570)

Returns 1 when the timer should restart. Steps [H]:

1. `hdAsEnemyNearestPlayer(W + 4)` must find a player (active, not frozen, alive); otherwise return 0.
2. Chance: table `0x2D7160` = 60, 80, 90, 99 by difficulty. A random integer 0..99 must be `>= 100 - chance`;
   otherwise return 0 (and the caller tries again on the next frame).
3. Screen point (640 x 480 screen). Stage 0 (every stage except 4): a random edge 0..3:

   | Edge | x | y |
   |---|---|---|
   | 0 top | random 0..640 | -128 |
   | 1 bottom | random 0..640 | 608 |
   | 2 left | -128 | random 0..480 |
   | 3 right | 768 | random 0..480 |

4. The point is unprojected at depth 0 and at depth 10000 (`ScreenToWorld` with the camera matrix), and the
   segment is tested against the floor model (`hdAsStageLineHitFloor`). No floor hit: return 0. So nothing
   spawns over a pit or outside the map.
5. The hit point's y is replaced by the y of the players' average position, and
   `hdAsStageLineHitWalls` is tested from the point to the average position and back. Any wall or door in
   between: return 0.
6. Return 1; and unless game flag `0x1000` is set, call the stage's spawner. Stage 0: `0x186DD0(point)`.

`0x186DD0` [H]: a random 0 or 1. 0: if a Purple model is free (`0x191A50(4)`), create a Purple Slime
(`0x1917C0(4, template 0x2D68AC, stats 0x2D6778, animation 0, loop)`); 1: the same for a Yellow Slime
(id 5, template `0x2D6938`, stats `0x2D67B0`). The new node gets the position, rotation (0, 0, 0) and state
0. If the pool of the chosen kind is empty nothing is created, but the timer still restarts.

So per success exactly one enemy appears, just outside the screen, with a clear line to the players. Enemies
created this way have no path; only the Pink Slimes use the splines.

### Pink Slimes and the path splines

`Enemy00_slime0_proc` at start [H]: its own node gets id 3, state 0x12 and flags `0x3F` (so it is never hit,
never drawn and skipped by the pool logic). Then for `i` = 0..56 it creates a child node without a task
(`0x191720`), copies the template `0x2D6820` and the stats `0x2D6740`, sets node flag `0x1`, and binds it to
path record `i` (stage work word 6, 0x18 bytes each, see logic_stage_player_2.md):

- path record `+4` (speed) = the node's speed, 5.0;
- node position = the spline's first control point;
- a model instance if the pool has one (animation 0, looping).

Path `i` is file `Path.fbc/00ii.spl` in container order [H] (fbc_list.py). Direction: `hdAsPathAdvance`
only increases `t`, from control point 0 toward the last point and around again; all stage 0 splines are
closed [H]. There are no groups: every Pink Slime has its own spline, and the "group" is only the one task
that updates all 57 [H].

## 2. Shared enemy data

### Node (0xA8 bytes) [H unless noted]

| Offset | Meaning |
|---|---|
| `0x00`, `0x04` | previous, next node |
| `0x08` | task (0 for the Pink Slime children) |
| `0x0C` | on screen this frame (set by `0x192CB0`) |
| `0x10` | flags: `0x1` not an obstacle for other enemies (0x18F480); `0x2` not a missile target; `0x4` cannot be hit; `0x8` takes no damage; `0x10` skipped by the pool logic of `0x192A70`; `0x20` skipped by the option attack |
| `0x14` | enemy id |
| `0x18` | serial number |
| `0x1C` | position (sphere center) |
| `0x28` | rotation in degrees, `+0x2C` yaw |
| `0x34` | forward unit vector |
| `0x40` | collision radius |
| `0x64` | name (16 bytes) |
| `0x74` | 1 (not followed) |
| `0x78` | state |
| `0x7C`, `0x80` | hit points, second value (100.0 for the slimes; both are set to 0.001 in difficulty 3) |
| `0x84` | speed |
| `0x88` | 1.0 (damage multiplier slot of E) |
| `0x8C` | 10.0 (not read by the slime code; the damage actually used is in the hit description) [M] |
| `0x90` | damage resistance in percent (0) |
| `0x94` | score (200) |
| `0x9C` | pending hit records |
| `0xA0` | model pool entry (model object at entry `+0x10`) |
| `0xA4` | placement record |

Template (0x8C bytes, copied to node `+0x14`): only the id and the radius are nonzero. Stats block (0x38
bytes, copied to node `+0x64`):

| Block | Name | Hit points | Second | Speed | Radius (template) | Score |
|---|---|---|---|---|---|---|
| `0x2D6740` / `0x2D6820` | Pink Slime | 3.0 | 100.0 | 5.0 | 128 | 200 |
| `0x2D6778` / `0x2D68AC` | Purple Slime | 3.0 | 100.0 | 4.0 | 100 | 200 |
| `0x2D67B0` / `0x2D6938` | Yellow Slime | 3.0 | 100.0 | 4.0 | 100 | 200 |
| `0x2D67E8` / `0x2D69C4` | Yellow Ball | 0.01 | 0.01 | 10.0 | 32 | 200 |

Nothing in these tables varies by difficulty. The only difficulty rule is `0x18CEB0`: in difficulty 3 every
enemy's hit points become 0.001 (one hit kills) [H]. The wave timing and chance are the other two
per-difficulty tables.

### Per-enemy block "B" (0x9C bytes, cleared by `0x18E5C0`) [H]

| Offset | Meaning |
|---|---|
| `0x00` | node |
| `0x04` | target player P, or 0 |
| `0x08` | hit flash: state, interval, timer, toggles left, counter (set to 0, 2.0, 1.0, 5, 0 on every accepted hit; `0x18E600` toggles the flash) |
| `0x1C` | model color r, g, b, a as floats, 255 each; written to every material each frame (`0x18E980`) |
| `0x2C` | 1.0, size factor passed to the hit and death effects |
| `0x30` | distance to the target |
| `0x34` | hit lockout timer per player (3 slots) |
| `0x40`, `0x44` | effect timers; `0x48..0x54` four effect handles |
| `0x58` | bite parameters: range 160.0, minimum cosine -1.0 |
| `0x60` | hit description used against players; word 1 (damage) = 10.0, all other words 0 |
| `0x90` | animation event: type 0, done flag, frame 50.0 (Purple only) |

### States

| State | Meaning |
|---|---|
| 0 | normal (walk / chase) |
| 1 | Purple bite |
| 3 | dying (death animation) |
| 6 | Purple splitting |
| 7 | Purple newborn sliding out |
| 8 | Yellow spitting |
| 0x11 | fading out |
| 0x12 | finished, remove |
| 0x13 | told to end (boss phase, too far away) |

The animation-end callback `0x186CD0`, shared by all three slimes [H]: state 3 -> stop the attached effects,
set the animation speed to 0, state 0x11; states 8, 1, 6, 2 -> state 0 with animation 0 looping (state 1
also clears the bite's done flag).

### Common frame pieces [H]

- Pause: while game flag `0x1` or `0x8` is set (`0x18CE40`) the enemy does nothing but draw.
- Animation: `0x14C0D0(1.5 * dt, model, 0, 0)`; the constant is the float at `0x3CE6B4` (gp `0x3D64F0` -
  0x7E3C) = 1.5. The model code turns it into `1.5 * 0.04167` seconds, so the animation advances 1.5 frames
  of a 24-per-second timeline each game frame [M]. `0x14C360(model, 0, 0)` returns the current frame on that
  timeline.
- Taking hits: `hdAsEnemyApplyHits` 0x18DEC0 (see logic_weapons.md): per-player lockout, resistance, hit
  effect by weapon (`0x18FB80`), sound 0x49 once per frame in which a hit was applied, flash for 5 toggles
  at 2-frame intervals. On a kill: `hdAsPlayerAddScore(player, 200)`, death effect `0x18F630`, kill sound by
  id through `0x1911D0` (ids 3-6: sound 0x37), kill count + 1, combo time + 30. Returns 1 on a kill.
- Death effect `0x18F630` [H for the mechanics]: by weapon kind of the killing hit: kinds 0, 1, 6, 7 pick a
  random 0..2, kinds 2 and 5 always 2, kinds 3 and 4 none. 2 = the model is hidden at once and effect 0x1D
  (a burst in the enemy's color) plays; 0 and 1 = effects 0xE / 0xF attached to the body for 60 frames
  while the death animation plays. Colors from `0x191290` (r, g, b, a): id 3 (255, 16, 0, 255), id 4
  (255, 32, 160, 255), id 5 (32, 255, 32, 255), id 6 (32, 255, 128, 255).
- Dying: state 3 plays animation 3 once; if a flame effect is attached (`B + 0x48`, from weapon 4) the color
  fades to black by 8 per frame (`0x18E830`). At the end of the animation -> state 0x11: alpha -= 8 * dt
  (`0x18E7F0`), at 0 -> state 0x12 (about 32 frames).
- Contact: `hdAsEnemyBodyHitPlayers(node, B + 0x60)` every frame while hit points > 0: each active, living
  player whose invulnerability timer is <= 0 and whose center is nearer than
  `0.1 * player radius + 0.9 * enemy radius` gets a 10-damage hit record.
- `hdAsEnemyTimers` and the flash use dt **without** the time scale.
- Drawing: model position = node position with y = 0; model rotation = node rotation; a stretched blob
  shadow of radius x 2 * radius while hit points > 0 (`0x1B6E30`).
- Size wobble (`0x18E2D0(1.0, 0.1, 0.25 * dt, model)`): each frame every scale axis moves a quarter of the
  way toward a new random value in 0.9..1.1.
- No slime code creates an item, so there are no drops [H for the functions listed here].

## 3. Pink Slime (id 3, `Enemy00_slime0_proc` 0x1863D0)

One task updates all 57 children each frame, in path order. Per child [H]:

- If a model instance was newly assigned by the pool logic: animation 0 looping, scale (1, 1, 0.8), callback
  set.
- State 0, **only if the child has a model instance**: `hdAsPathAdvance(dt, &p, path)`; yaw turns toward
  `p` by `0.15 * dt` of the angle difference (`0x18EDC0`; target yaw = atan2(dx, dz) in degrees, 0x146680);
  position = `p` with y = 100; apply hits; size wobble. On a kill: state 3, animation 3 once with a blend.
  A child without a model does not move and does not take hits. (It still does the contact test, but since
  the 10 nearest always have models this cannot normally be seen.)
- States 3 and 0x11 as above, and in either state the child is finished at once (state 0x12) when it is off
  screen or has lost its model.
- State 0x12: effects stopped, model returned to the pool, node removed and freed. Killed slimes never come
  back; when all 57 are gone the task ends. The task also ends when its own node gets state 0x13.
- No wall, door, pit or enemy-to-enemy collision: the position comes only from the spline.
- No attack other than contact (test distance 128.7).

Spline speed: `t += dt * step / (segment length / 5.0)` (logic_stage_player_2.md), so 5 units per frame if
the control points are evenly spaced.

## 4. Purple Slime (id 4, `Enemy01_slime1_proc` 0x185240)

Start [H]: clears node flag `0x1`. If the node has no model yet (wave spawn) it takes one from the pool
(none free: the task ends), animation 0, radius 100, stats copied. If it already has one (it was born from a
split) it plays sound `*0x2D6738` = 0x2F. A newborn (state 7) also starts effect 3 (a burst) at its
position.

Each frame, when not paused [H]:

1. If the x, z distance from the players' average position `W + 4` is over 2000 (`0x18EE80`): state 0x13,
   the task ends, the model goes back to the pool. No score, no effect.
2. Target check (`0x18EC20`): the target is dropped when its hit points are <= 0 or it is frozen (P flag
   `0x4000`).
3. By state:
   - **0 chase.** No target: take `hdAsEnemyNearestPlayer(position)` and stand still this frame. With a
     target: yaw turns toward it by `0.1 * dt` of the angle difference; forward = (0, 0, 1) rotated by the
     yaw; position += forward * 4.0 * dt; size wobble. Then:
     - Split: with probability 9 in 1000 per frame (random 0..999 above 990), if the target is nearer than
       640, a Purple model is free and no wall lies within `1.5 * radius` ahead: state 6, animation 4 once,
       one model is reserved, and `hdAsSlime01GenProc` (0x1860C0) starts.
     - Bite: if the distance to the target (measured before this frame's move) is <= `3 * player radius` =
       405 and the horizontal direction to the target has a dot product over 0.99 with the forward vector:
       state 1, animation 1 once.
   - **1 bite.** `f` = animation frame. Once, when `f >= 50`: `hdAsPlayersHitByCone(node, B + 0x58)`
     (every living player within 160 units, any direction, no invulnerability test on this side, 10 damage)
     and sound `*0x2D6730` = 0x2F. While `f > 40`: position += forward * 4.0 * 2 * dt (a lunge at 8 per
     frame). The animation is 96 frames long (64 game frames); at its end -> state 0.
   - **6 splitting.** Stands still; ends with animation 4 (64 frames, about 43 game frames).
   - **7 newborn.** Scale moves toward 1 by `0.04 * dt` of the difference per frame; position += forward *
     speed * dt; with 10 % chance per frame a small splat effect (`0x1417A0`); speed -= `0.15 * dt`. When
     the speed reaches 0 (after about 53 frames and 213 units): scale 1, speed 4.0, state 0, animation 0,
     flag `0x4` cleared. Radius = 100 * scale x during this state.
   - 3, 0x11: dying, as above.
4. In states 6, 1 and 0: apply hits; on a kill state 3, animation 3 once.
5. `0x18D080`: pushed out of every other enemy that has hit points > 0 and no flag `0x1`, to a distance of
   `0.8 * (r1 + r2)` (so not by Pink Slimes or balls). `0x18D020`: pushed out of walls and doors as a
   sphere of `1.2 * radius` (`hdAsStageSphereHitWalls`). Both keep y. No pit test.
6. Contact damage in every state except 7.

`hdAsSlime01GenProc` [H]: waits 40 frames (dt; paused with the game). If the parent dies or is told to end
first, the reserved model is returned. Otherwise it creates a new Purple Slime: flags `0x1 | 0x4`, state 7,
the parent's rotation, speed 8.0, radius 0, position = parent position + forward * `0.5 * parent radius`,
model scale (0.75, 0.75, 0.25), animation 3 [M: started at its first frame as the "emerging" pose].

## 5. Yellow Slime (id 5, `Enemy02_slime2_proc` 0x1846D0)

Start as the Purple Slime (pool id 5, radius 100, stats `0x2D67B0`); a shot timer starts at 0. Each frame
[H]: the same 2000-unit removal, target check, hits (in states 8, 1, 0), pushes, contact damage and death.

State 0:

- No target: take the nearest player. With a target: yaw turns by `0.15 * dt` of the angle difference;
  forward from the yaw; size wobble; shot timer -= dt.
- With `d` = 3D distance to the target:
  - `d < 320`: position -= forward * 4.0 * dt (backs away, still facing the target);
  - `d > 512`: position += forward * 4.0 * dt;
  - `320 < d < 512`: stands still, and if the shot timer is <= 0 and no wall lies between the two positions
    (`0x18CCE0`, tested both ways): shot timer = random 180..300 frames; then, if a ball model is free:
    state 8, animation 2 once, one ball model reserved, and `hdAsSlime02BallBornProc` (0x184FC0) starts with
    a delay of 35 frames. (With no free ball the timer is still reset.)
  - `d` exactly 320, or exactly 512: nothing.

State 8 ends with animation 2 (96 frames, 64 game frames) -> state 0.

`hdAsSlime02BallBornProc` [H]: after 35 frames (cancelled like the Purple generator if the parent dies)
it creates a node with id 6, template `0x2D69C4`, stats `0x2D67E8`, flags `0x1 | 0x2 | 0x4`, forward = the
parent's facing at that moment, position = parent position + forward * parent radius (100), y = 100.

## 6. Yellow Ball (id 6, `Enemy03_slime2_ball_proc` 0x183FD0)

- Start [H]: three random spin rates in -8..8 degrees per frame; node flag `0x4` cleared; trail effect 0xC;
  sound `*0x2D6734` = 0x31.
- Each frame [H]: scale wobble around 1 with range 0.5 (`0x18E2D0(1.0, 0.5, 0.5 * dt)`); rotation += spin
  * dt; position += forward * 10.0 * dt, y = 100. It never turns, has no life timer and is not removed by
  distance.
- Hits: it reads its own hit list. Every record from player 0 or 1 subtracts its damage with no lockout or
  resistance; at <= 0 the player gets 200 points and the ball ends. No combo, no kill count, no sound.
- Player damage: `hdAsPlayersHitBySphere(0.0, position, description)`: every player (invulnerability timer
  <= 0) nearer than `0.5 * 135` = 67.5 gets 25.0 damage; a hit ends the ball.
- Walls: `hdAsStageSphereHitWalls(32, ...)`; any contact with a wall or door ends the ball.
- End: effect 3 (burst, color (255, 0, 0, 192) from `0x191670`), model returned, node removed.
- Shadow: a round blob of radius 32.

## 7. Files in ZAKOST00.FBC and how the code picks them

Container order [H] (fbc_list.py):

| Slot | Entry | Contents |
|---|---|---|
| 0 | `zako00Tex.rp2` | texture dictionary (`enm01A`, `enm01B`, `enm01C`, `enm01M`, `enm01AniA/B/C`) |
| 1 | `zako00.fbc` | `Model.fbc`: `enm00A.dff`, `enm00B.dff`, `enm00C.dff`; `Anm.fbc`: `enm00_00.anm` .. `enm00_04.anm` |
| 2 | `zako00tama.fbc` | `Model.fbc`: `enm00_tama.dff`; `Anm.fbc`: `enm00_tama.anm` |

`0x193210` [H for the walk, M for the roles]: slot 0 is read as the texture dictionary; every later slot is
a character container whose group 0 holds models (each becomes the next model handle, in order) and group 1
animations; with more than one model in a container the earlier models share the animation set of the last
one (`0x14D7A0`, `0x14D5E0`, `0x14D420`). Model handles therefore are 0 `enm00A`, 1 `enm00B`, 2 `enm00C`,
3 `enm00_tama`, and the pool table binds them to ids 3, 4, 5, 6 in that order.

The three slime models are the same mesh (208 vertices, 304 triangles, 24 bones) with a different body
texture: `enm01A` Pink, `enm01B` Purple, `enm01C` Yellow, plus `enm01M` [H] (rwchar.py). The ball uses
`enm01C`. An animation is chosen by its index in `Anm.fbc` (`0x14CB50(0, model, index)` or
`0x14C990(..., index, blend)`):

| Index | File | Length (24-per-second frames; game frames at 1.5) | Used for |
|---|---|---|---|
| 0 | `enm00_00.anm` | 40; 26.7 | move / idle, looping (all three) |
| 1 | `enm00_01.anm` | 96; 64 | Purple bite (state 1) |
| 2 | `enm00_02.anm` | 96; 64 | Yellow spit (state 8) |
| 3 | `enm00_03.anm` | 40; 26.7 | death (state 3); also the newborn Purple's first pose |
| 4 | `enm00_04.anm` | 64; 42.7 | Purple split (state 6) |
| 0 (ball) | `enm00_tama.anm` | 1 | ball |

Model scale is 1.0 (with the wobble); a Pink Slime gets (1, 1, 0.8) when a model is assigned, and a newborn
Purple starts at (0.75, 0.75, 0.25).

## 8. Score and combo

- A kill through `hdAsEnemyApplyHits` adds node `+0x94` = 200 to the player who made the hit [H]
  (0x18DEC0). The ball adds 200 itself [H] (0x183FD0).
- The enemy code does not scale the score by the combo. Every accepted hit calls `hdAsPlayerComboAdd(P, 1)`
  (0x18D730), which adds the separate combo bonus described in logic_stage_player_2.md (100..900 at 5..45
  hits, and so on); each hit adds 5 frames of combo time, a kill 30, cap 180 [H].
- A hit record of kind 8 kills at once with the death effect and sound but gives no score, kill count or
  combo [H]; nothing that sends kind 8 was found.
- The result screen later adds 100 per kill (logic_stage_player_2.md).

## 9. Sounds

`hdAsSePlay(id)` (0x1B5C70) takes entry `id` of a table of 16-byte records at `*0x3E39B0` and starts that
sample on the next free voice (24 voices) [H]. The table is built by `0x1B6640` when a sound bank is loaded:
one record per **slot** of the bank container, in slot order, including empty slots [H]. So a sound id is the
slot number in the loaded `SE_BANKn.FBC`, as printed by `fbc_list.py` on the original file (the unpacked
folder loses the numbers of the empty slots).

Which bank [H] (0x15CE00, table `0x2D3C40`; callers 0x143C60, 0x144A90, 0x1436C0): `SE_BANK1` for the menus,
`SE_BANK2` for stages 0-5, `SE_BANK3` for stage 6 and after the move into a boss room. Slots 31-73 hold the
same `SE` files in banks 2 and 3 where both have them.

| Id | Slot file (bank 2) | Used by |
|---|---|---|
| 0x2F (47) | `SE018.vag` | Purple bite (`*0x2D6730`), Purple born from a split (`*0x2D6738`) |
| 0x31 (49) | `SE020.vag` | Yellow Ball fired (`*0x2D6734`) |
| 0x37 (55) | `SE026.vag` | slime killed (`0x1911D0`, ids 3-6) |
| 0x49 (73) | `SE044.vag` | any enemy hit by a shot (`0x18DEC0`) |

Slot layout of bank 2 for reference: 0-30 `VO01`..`VO31` (slots 24-26 are `VO27`, `VO26`, `VO25`), 31-43
`SE001`..`SE013`, 44-50 `SE015`..`SE021`, 55-58 `SE026`..`SE029`, 65-73 `SE036`..`SE044`, 82-84
`JGL04`..`JGL06`; the other slots are empty.

## 10. Other things a port needs

- Time scale `EW + 0x6C90`: multiplies the dt of the wave timer, of all slime movement and animation, and of
  the generator delays. It does not slow the hit lockout timers or the hit flash.
- Yaw convention [M]: yaw = atan2(dx, dz) in degrees and forward = (0, 0, 1) rotated about y, so yaw 0 faces
  +z.
- The boss phase ends every stage enemy at once (state 0x13) without score.
- Player side of a hit: only the first record per frame counts, and the player is then invulnerable for
  120 frames (logic_stage_player.md), so contact damage is 10 per 2 seconds at most.
- Purple and Yellow Slimes are pushed by walls and doors (a door blocks where its leaves currently are) and
  by each other; nothing tests enemies against pits.
- Because wave enemies are removed beyond 2000 units and the pools are small, at most 5 Purple and 5 Yellow
  exist at a time; a Purple split uses the same pool of 5.

## Not determined

- Placement record words 1 and 11-14, and whether words 8-10 are really a scale.
- Node `+0x74`, `+0x80` (100.0), `+0x8C` (10.0): copied from the stats block, not read by the slime code.
- The exact look of the effects (kinds 3, 0xC, 0xE, 0xF, 0x1D and `0x1417A0`); only their parameters were
  seen. The hit effect function `0x18FB80` was only skimmed.
- How the model code plays a "once" animation and calls the end callback (`0x14CC00` and below) was not
  traced; the 1.5-frames-per-game-frame rate is from the constants only.
- The camera-attached point used for the nearest-first sort (`camera object + 0xA4`).
- Which code sends hit kind 8.
- Whether enemy work `+0x6C9C` / `+0x6CA0` (100.0) matter for stage 0.

## Proposed names

```
00191960	hdAsEnemyCreateTask	(id) task from type table 0x3A26E0[id - 3], node appended to the list
00191720	hdAsEnemyNodeCreate	node without a task (Pink Slime children)
00191690	hdAsEnemyNodeUnlink	(node)
001917c0	hdAsEnemySpawn	(id, template, stats, anim, anim flags) task + node + model instance
00191a50	hdAsEnemyPoolFree	(id) free model instances
00191b20	hdAsEnemyPoolTake	(id) pool entry or 0
00191ac0	hdAsEnemyPoolGive	(entry)
00192f70	hdAsEnemyPoolBuild	(pools, room) from 0x2D3DF0 / 0x2D3E10
00193210	hdAsEnemyLoadModels	(pools, file) ZAKOSTnn / BOSSSTnn container
00192570	hdAsEnemyWaveSpawn	off-screen spawn attempt; 1 = restart the timer
00186dd0	hdAsSlimeWaveSpawn	(pos) stage 0: Purple or Yellow Slime
00192cb0	hdAsEnemySortByDistance	(point) on-screen flags, list nearest first
00192a70	hdAsEnemyPoolAssignNearest	(id, model index) nearest N walkers keep a model
00186dc0	hdAsEnemyNodeEnd	(node) state 0x13
00186cd0	hdAsSlimeAnimEnd	animation-end callback of the slimes
0018ceb0	hdAsEnemyHardHp	difficulty 3: hit points 0.001
0018ce40	hdAsEnemyPaused	game flags 0x9
0018e5c0	hdAsEnemyBlockClear	clear the 0x9C per-enemy block
0018edc0	hdAsEnemyTurnToward	(rate, target pos, E) ease yaw
0018e2d0	hdAsEnemyScaleWobble	(center, range, rate, model)
0018e7f0	TimerDown	(step, value) true at 0
0018e830	hdAsEnemyBurnFade	(step, block) color to black while a flame effect is attached
0018e410	hdAsEnemyStopEffects	(block)
0018e600	hdAsEnemyFlashUpdate	(dt, flash, model)
0018e980	hdAsEnemySetColor	(model, rgba floats)
0018eb10	hdAsEnemyModelUpdateDraw	(model)
0018eb60	hdAsEnemyAnimEvent	(event, model) once when the animation frame passes the value
0018ec20	hdAsEnemyTargetLost	(P) dead or frozen
0018ee30	hdAsEnemyDistToPlayer	(P, pos)
0018ee80	hdAsEnemyTooFar	(pos) over 2000 from the players' average position
0018cce0	hdAsStageLineClear	(a, b) no wall either way
0018d080	hdAsEnemyPushApart	(node)
0018f480	hdAsEnemyPushApartXYZ	(node) 0.8 * (r1 + r2)
0018d020	hdAsEnemyWallPush	(node) sphere 1.2 * radius
0018d8e0	hdAsEnemyTaskEnd	(node, block, task) free hits, effects, model, node
0018f630	hdAsEnemyDeathEffect	(size, E, hit record, block)
0018fb80	hdAsEnemyHitEffect	(size, E, hit record, block)
001911d0	hdAsEnemyKillSound	(id)
00191290	hdAsEnemyColor	(id, out rgba)
0014cb50	ModelSetAnim	(start, model, index)
0014c990	ModelStartAnim	(start, blend time, model, index, blend)
0014c8c0	ModelSetAnimMode	(speed, model, 0 loop / 0x10 once)
0014c7b0	ModelSetAnimCallback	(model, func, arg)
0014c0d0	ModelSetAnimStep	(frames per update, model, layer, index)
0014c360	ModelGetAnimFrame	(model, layer, index)
001b6640	SeBankBuildTable	one 16-byte record per container slot
0015ce00	hdAsSeBankLoad	(bank 0-2, force)
```

---

Part of the [MiSTer Boomer Shooter Collection](../../../README.md).
This project was developed with the assistance of AI.
