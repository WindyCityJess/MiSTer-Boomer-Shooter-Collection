# Alien Syndrome (PS2): stage 1 regular enemies (the humans and their nests)

How the regular enemies of stage 1 are spawned and how they behave, read from the decompiled listing
(`data/ghidra/annotated`), the tables in `AS.ELF` and the unpacked files. This document only says what
differs from [logic_enemies_stage0.md](logic_enemies_stage0.md); the enemy ids, the placement record, the
enemy control task, the wave function, the model pools, the node and per-enemy block "B" layouts, the
states, `hdAsEnemyApplyHits`, the push helpers and the sound table are described there and are the same
here. Same conventions: **[H]** the code or data shows it directly, **[M]** mechanics shown and meaning
inferred, **[L]** a guess that fits; `(0x......)` is the function a claim comes from. "dt" is the frame
scale (about 1.0 per 1/60 s frame, times the enemy time scale). All speeds and timers are per 1/60 s frame.
Nothing here was verified by running the game. The stage 1 boss is not covered.

## What a port needs

| Item | Value |
|---|---|
| Enemy kinds in stage 1 | Pink Human (id 0xC, path walker), Green Human (id 0xD, born from a nest), Blue Human (id 0xE, wave spawn), Human Gen (id 0xF, the nest), and the humans' shot (an effect task, not an enemy node) |
| Pink Humans | exactly 64, one per path spline `STAGE01.FBC/Path.fbc/0000.spl`..`0063.spl`, created once, never respawned; only the 10 nearest to the players are active and drawn |
| Pink speed | 5.0 per frame along its closed spline; contact damage only |
| Nests | 8 at fixed positions (table below), 60 hit points, radius 128, score 200, contact damage 10; never removed by distance; not affected by the difficulty 3 one-hit rule |
| Nest spawn | first try after a random 300..600 frames, then every 240 frames; a try succeeds only if a player is alive, the nest is on screen, a 49.9 % roll passes and a Green model is free (pool of 5) |
| Nest destroyed | no death animation: fades out in about 32 frames and is gone for good; score 200, kill sound 0x38 |
| Wave spawner | timing and chance as in stage 0 (300 frames, then 60 / 30 / 15 / 0; 60 / 80 / 90 / 99 %); each success creates one Blue Human off screen if a Blue model is free (pool of 5) |
| Live caps (model pools) | Pink 10 visible, Green 5, Blue 5, nests 8 |
| Hit points | 3.0 for all three humans (difficulty 3: 0.001); nest 60.0 in every difficulty |
| Collision radius | 128 for all four; center height y = 100, model drawn at y = 0 |
| Speed | Pink 5, Green 3, Blue 4 |
| Contact damage | 10 per touch, test distance < `0.1 * 135 + 0.9 * 128` = 128.7 |
| Green / Blue melee | starts within 337.5 units when facing the target (dot > 0.99); while the animation frame is between 10 and 30 (game frames 20..60) it lunges at 3 x speed (9 / 12 per frame) and gives 30 damage to every player within 160 units |
| Green / Blue shot | tried once every 120 frames: distance in 337.5..960, 49.9 % roll, facing, clear line; the shot leaves at animation frame 19 (game frame 38) |
| Shot | straight, 14 per frame, horizontal, aimed at where the target stood when the animation started; 32 damage within 83.5 units of a player; ends on a wall or door, a player, after 180 frames, or when an option attack runs; cannot be shot down |
| Score | 200 per kill for all four kinds |
| Despawn | Green and Blue are removed without effect beyond 2000 units (x, z) from the players' average position |
| Pits | Green and Blue never step off the floor: a move that leaves the floor model is undone |
| Animation speed | 0.5 authored frames (24 per second in the file) per game frame, for humans and nest |
| Model scale | humans 8.0 uniform; nest (10, 8, 10) |
| Sounds (bank 2 slots) | 0x49 hit (SE044.vag), 0x38 killed (SE027.vag), 0x32 melee swing and nest spawn (SE021.vag), 0x31 shot fired (SE020.vag) |
| Drops | none |

## 1. Spawning

### Type table and ids [H] (table `0x3A26E0`, `0x191960`)

| Id | Table index | Routine | Display name (stats block) | Word 9 (extra work) |
|---|---|---|---|---|
| 0xC | 9 | `Enemy09_human0_proc` 0x1835C0 | "Pink Human" | 0x4000 |
| 0xD | 10 | `Enemy10_human1_proc` 0x182920 | "Green Human" | 0 |
| 0xE | 11 | `Enemy10_human1_proc` 0x182920 (same routine) | "Blue Human" | 0 |
| 0xF | 12 | `Enemy12_human_Gen_proc` 0x1820D0 | "Human Gen" | 0 |
| 0x10 | 13 | `Enemy13_boss01_proc` 0x167F10 | boss, not covered | 0 |

The two "human1" entries are one routine; the code never tests the id. Green and Blue differ only in the
stats block (speed), the model, how they are created and their first state [H].

### Placement records (table `0x2D3E30[1]` = `0x3A2200`) [H]

| # | Id | Position x, y, z | Rotation | Words 8-10 | Word 11 |
|---|---|---|---|---|---|
| 0 | 0xC | 0, 0, 0 | 0, 0, 0 | 1, 1, 1 | 0 |
| 1 | 0xF | -2100, 0, -2900 | 0, 0, 0 | 1, 1, 1 | -1 |
| 2 | 0xF | 200, 0, -1700 | 0, 0, 0 | 1, 1, 1 | -1 |
| 3 | 0xF | 3400, 0, -1200 | 0, 0, 0 | 1, 1, 1 | -1 |
| 4 | 0xF | -1850, 0, -300 | 0, 0, 0 | 1, 1, 1 | -1 |
| 5 | 0xF | -850, 0, 640 | 0, 0, 0 | 1, 1, 1 | -1 |
| 6 | 0xF | 3200, 0, 100 | 0, 0, 0 | 1, 1, 1 | -1 |
| 7 | 0xF | -1950, 0, 2250 | 0, 0, 0 | 1, 1, 1 | -1 |
| 8 | 0xF | -250, 0, 3100 | 0, 0, 0 | 1, 1, 1 | -1 |

The list ends with id 0x3C. Record 0 starts the one `Enemy09_human0_proc` task that owns all 64 Pink
Humans and ignores its record. Records 1-8 each start one `Enemy12_human_Gen_proc` task, which reads only
the position and the rotation; the rotation's yaw is then replaced by a random one. Word 11 (-1) is not read
by the nest routine [H] (0x1820D0); no reader was found, so its meaning stays unknown [L]. Words 8-10 are
not read either (the nest's scale is a constant in the code).

The boss room table (`0x2D3E50[1]` = `0x3A1510`) has one record with id 0x10 (boss01) [H].

### Model pools (table `0x2D3DF0[1]` = `0x3A1140`) [H]

| Model index | Id | Instances | Model file |
|---|---|---|---|
| 0 | 0xC Pink Human | 10 | `enm01A.dff` |
| 1 | 0xD Green Human | 5 | `enm01B.dff` |
| 2 | 0xE Blue Human | 5 | `enm01C.dff` |
| 3 | 0xF Human Gen | 8 | `enm01Gen.dff` |

Each frame, outside the boss fight, `hdAsEnemyCtlProc` calls `0x192A70(0xC, 0)` for stage 1, so the 10
Pink Humans nearest to the players hold the 10 instances of model 0, exactly as the Pink Slimes do in
stage 0 [H] (0x191BA0). The boss room pools (`0x3A12B0`): ids 0x10, 0x11, 0x13, 0x14, 0x15, 0x17 one
instance each, 0x12 two, 0x16 ten.

### The wave spawner for stage 1 (`0x183F30`) [H]

`0x192570` is unchanged (first attempt after 300 frames, reload 60 / 30 / 15 / 0 frames, chance table
`0x2D7160` = 60, 80, 90, 99 %, a point 128 pixels outside a random screen edge, on the floor, with no wall
between it and the players' average position). At its end it calls `0x183F30(point)` for stage 1:

- if a Blue model is free (`0x191A50(0xE)`): `0x1917C0(0xE, template 0x2D6618, stats 0x2D6490, animation 1,
  loop)`; the node gets the point, rotation (0, 0, 0) and state 0;
- otherwise nothing is created, and the timer still restarts.

There is no random choice of kind: the wave only makes Blue Humans. Green Humans come only from the nests.

### The nest: Human Gen (id 0xF, `Enemy12_human_Gen_proc` 0x1820D0)

What it is [H for the mechanics, M for the look]: a visible, shootable, stationary object. Its model
`enm01Gen.dff` is a single unskinned mesh (139 vertices, 254 triangles, texture `Monster2Nest_Texture`) with
a delta-morph target, so it is a pulsing nest. It has a blob shadow like the other enemies.

Start [H]:

- Takes a pool instance of id 0xF (8 nests, 8 instances). Model scale (10, 8, 10). Animation 0, looping, no
  animation callback. `0x18D570` switches on the delta-morph layer with morph animation 0, looping.
- Template `0x2D66A4` (radius 128), stats `0x2D64C8` (hit points 60, speed 10 which is never used, score
  200), id 0xF.
- Position and rotation from the placement record; then yaw = random 0..360 degrees (in 0.36 degree
  steps).
- Node flag `0x1` (not an obstacle for other enemies).
- Spawn timer = `(5 + random 0..5) * 60` = 300..600 frames.
- `0x18CEB0` is **not** called, so difficulty 3 does not reduce its hit points.

Each frame, while not paused (`0x18CE40`) and game flag `0x100000` (stage starting) is clear [H]:

1. Spawn timer -= dt (in every state). Both animation layers advance by `0.5 * dt`.
2. State 0: if the timer is <= 0 it is set to 240, and a Green Human is created when **all** of these hold:
   `hdAsEnemyNearestPlayer(position)` finds a player; the nest is on screen (node `+0x0C`); a random
   0..99.9 is above 50 (499 in 1000); a Green model is free (`0x191A50(0xD)`). If any fails, the next try is
   240 frames later.
3. State 0: `hdAsEnemyApplyHits`; on a kill the state becomes 0x11 directly.
4. State 0x11: alpha -= `8 * dt`; at 0 the state is 0x12 and the task ends (model back to the pool, node
   removed). (The code also has a branch for state 3, which nothing sets.)
5. `hdAsEnemyBodyHitPlayers` with 10 damage every frame, in every state; it only acts while hit points > 0.
6. Hit timers and hit flash as for every enemy.

Drawing [H]: the model is taken out of the scene when the position is off screen by more than a 128-pixel
margin (`0x152DA0(128, 128, position)`) and put back when it returns. Model position = node position with
y = 0; the node itself is kept at y = 100. Model color (255, 255, 255, 255) with the fading alpha.

The new Green Human [H]:

- task `0x191960(0xD)`, pool instance of id 0xD, template `0x2D658C`, stats `0x2D6458`;
- node flags `0x1 | 0x4` (not an obstacle, cannot be hit), state 7;
- position and rotation copied from the nest (so it faces the nest's random yaw);
- animation 6 from its start, loop mode;
- effect 3 (`VFXND_ScatterSprite`) at the nest's position: 32 sprites, direction (0, 1, 0), parameters
  256, 320, 2, 4, 16, 32, 0, 1, 4, 0.5, 0.075, -10000, 0, 30, 40, color = the nest's color from `0x191290`
  (180, 160, 160) with alpha 127.5;
- sound `*0x2D6418` = 0x32.

Limits [H]: the only cap is the Green pool of 5, shared by all 8 nests. A nest never stops by itself; it
stops when destroyed, or when the boss phase ends every stage enemy (state 0x13). There is no reaction to a
nest's destruction other than the standard kill handling of `hdAsEnemyApplyHits` (200 points to the killer,
death effect `0x18F630`, kill sound 0x38, kill count, combo time): no item, no door, no effect on the Green
Humans already alive [H for the routine itself; nothing else reads id 0xF except the color and sound
switches].

Since a nest only spawns while it is on screen and only every 240 frames at 49.9 %, the average rate of an
on-screen nest is one Green Human per 480 frames (8 seconds) [M, arithmetic].

### Pink Humans and the path splines (`Enemy09_human0_proc` 0x1835C0) [H]

As the Pink Slimes of stage 0: the task's own node gets id 0xC, state 0x12 and flags `0x3F`; then 64
children without tasks (`0x191720(0xC)`), template `0x2D6500`, stats `0x2D6420`, node flag `0x1`, each bound
to path record `i` (0x18 bytes each at stage work word 6): path speed = 5.0, position = the spline's first
control point. Per-child work is 0xAC bytes (0x2B00 in all): `{ node, last model seen, block B (0x9C),
callback argument { node, B } }`. `0x18CEB0` applies the difficulty 3 rule to each child.

The 64 splines are all closed (type 2), with 4 to 18 control points at y = 1.0 and a first segment of 240 to
440 units [H] (files). Stage 2's `Path.fbc` is the same file, but nothing reads it there
(logic_stage_player_2.md).

## 2. Shared data for stage 1

### Templates and stats [H]

| Stats / template | Name | Hit points | Second | Speed | Radius | Score |
|---|---|---|---|---|---|---|
| `0x2D6420` / `0x2D6500` | Pink Human | 3.0 | 100.0 | 5.0 | 128 | 200 |
| `0x2D6458` / `0x2D658C` | Green Human | 3.0 | 100.0 | 3.0 | 128 | 200 |
| `0x2D6490` / `0x2D6618` | Blue Human | 3.0 | 100.0 | 4.0 | 128 | 200 |
| `0x2D64C8` / `0x2D66A4` | Human Gen | 60.0 | 100.0 | 10.0 (unused) | 128 | 200 |

The other stats words are as in stage 0 (1, state 0, 1.0, 10.0, resistance 0). Nothing varies by
difficulty except the wave tables and the 0.001 hit point rule (humans only).

Sound ids used by the routines, three words at `0x2D6410` [H]: `0x32` (melee), `0x31` (shot), `0x32` (nest
spawn).

### Block B values set by the human routines [H]

| Offset | Value |
|---|---|
| `0x1C` | color (255, 255, 255, 255) |
| `0x2C` | 1.0 (effect size) |
| `0x30` | distance to the target |
| `0x58` | melee range 160.0, minimum cosine -1.0 (any direction) |
| `0x60` | hit description; word 1 (damage) = 10.0, set to 30.0 only for the melee call |
| `0x90` | animation event: type 0, done flag, frame (10.0 in state 1, 19.0 in state 9) |

### States used in stage 1

| State | Meaning |
|---|---|
| 0 | walk / chase |
| 1 | melee attack (Green, Blue) |
| 3 | dying (death animation 5) |
| 7 | Green Human coming out of a nest |
| 9 | shooting (Green, Blue) |
| 0x11, 0x12, 0x13 | fading out, finished, told to end (as in stage 0) |

States 2, 6 and 8 are handled by the callback and the hit test but nothing in the stage 1 code enters them
[H].

The animation-end callback `0x183E20`, shared by the three humans [H]: state 3 -> stop the attached effects,
state 0x11 (the animation speed is not set to 0 here, unlike the slimes); state 7 -> clear node flags
`0x1 | 0x4`, state 0; states 1, 8, 9 -> clear the event's done flag, state 0; states 2, 6 -> state 0. Every
return to state 0 starts animation 1 without a blend, in loop mode. In state 0 the callback does nothing.
The callback is called by the model code at the end of every pass of an animation, in loop mode too
(`0x14F380`) [M], which is how the attack animations (never switched to "once") end.

### Common frame pieces that differ from stage 0 [H]

- Animation step: `0x14C0D0(0.5 * dt, model, 0, 0)`, so 0.5 frames of the 24-per-second timeline per game
  frame (the slimes use 1.5). All animation frame numbers below are on that timeline; game frames = 2 x.
- Model scale 8.0 on all axes; there is no size wobble.
- Kill sound 0x38 for ids 0xC-0xF (`0x1911D0`). Effect colors (`0x191290`): 0xC (128, 16, 64), 0xD
  (16, 64, 96), 0xE (32, 128, 160), 0xF (180, 160, 160), alpha 255.
- Dying: state 3 plays animation 5 once (42 frames = 84 game frames); the burn fade and the fade-out
  (alpha -= 8 * dt, about 32 frames) are as in stage 0.

## 3. Pink Human (id 0xC, `Enemy09_human0_proc` 0x1835C0)

One task updates all 64 children each frame. Per child [H]:

- When the pool logic gives it a model instance (or the instance has lost its callback): animation 1
  looping, scale 8, callback `0x183E20`.
- State 0, only with a model instance: `hdAsPathAdvance(dt, &p, path)`; yaw eases toward `p` by `0.15 * dt`
  of the angle difference (`0x18EDC0`); position = `p` with y = 100; `hdAsEnemyApplyHits`. On a kill: state
  3, animation 5 once with a blend (blend time 1.0).
- States 3 and 0x11 as above; in either state the child is finished at once (0x12) when it is off screen or
  has lost its model.
- Contact: `hdAsEnemyBodyHitPlayers` with 10 damage while hit points > 0 (test distance 128.7).
- State 0x12: effects stopped, model returned, node removed and freed. Killed walkers never come back; the
  task ends when all 64 are gone or its own node gets state 0x13.
- No attack other than contact, no target, no wall, door, pit or enemy collision: the position comes only
  from the spline. With flag `0x1` it does not push other enemies either.
- A child without a model does not move, does not animate and takes no hits.

Spline speed: `t += dt * step / (first segment length / 5.0)`, 5 units per frame when the control points
are evenly spaced; it only moves forward, from control point 0 around the loop.

## 4. Green Human and Blue Human (ids 0xD, 0xE, `Enemy10_human1_proc` 0x182920)

Start [H]: uses the model instance its creator put in node `+0xA0` (it does not take one itself), applies
the difficulty 3 rule, sets the callback `0x183E20` and scale 8. Shot timer = 120. Radius 128 from the
template. A Blue Human starts in state 0 with animation 1; a Green Human starts in state 7 with animation 6.

Each frame, when not paused [H]:

1. Removal: if the x, z distance from the players' average position is over 2000 (`0x18EE80`): state 0x13
   and the task ends (no score, no effect). This also applies to a Green Human that is still coming out.
2. Shot timer -= dt (in every state). `f` = current animation frame. The position is remembered for the pit
   test. Animation advances by `0.5 * dt`.
3. The target is dropped when it is dead or frozen (`0x18EC20`).
4. By state:
   - **0 chase.** No target: take `hdAsEnemyNearestPlayer(position)`, set the forward vector to (0, 0, 0)
     and do not move this frame. With a target: yaw eases toward it by `0.15 * dt` of the angle difference;
     forward = (0, 0, 1) rotated by the yaw; position += forward * speed * dt (3 Green, 4 Blue). Then, with
     `d` = 3D distance to the target (after the move) and `c` = dot(horizontal unit vector to the target,
     forward):
     - `d <= 2.5 * player radius` = 337.5: if `c > 0.99`: state 1, animation 3 from its start. (Inside this
       range it never shoots; if it is not facing the target it just keeps walking and turning.)
     - otherwise, if the shot timer is <= 0: the timer is set to 120 first, then the shot starts only if
       `d <= 960`, a random 0..99.9 is above 50, `c > 0.99`, and no wall or door lies between the two
       positions (`0x18CCE0`, both ways): the target's position is saved, state 9, animation 4 from its
       start.
   - **1 melee** (animation 3, 41 frames = 82 game frames). While `10 < f < 30` (game frames 20..60), every
     frame: the hit description's damage is set to 30.0 and `hdAsPlayersHitByCone(node, B + 0x58)` adds a
     hit to every living player within 160 units (3D, any direction, no invulnerability test on this side;
     the player side accepts one hit and is then invulnerable for 120 frames); and position += forward *
     speed * 3 * dt (9 per frame Green, 12 Blue; about 360 / 480 units in all). The yaw does not change.
     Once, when `f >= 10`: sound 0x32. At the end of the animation -> state 0.
   - **9 shoot** (animation 4, 28 frames = 56 game frames). Stands still. Once, when `f >= 19` (game frame
     38): the shot is created (below) and sound 0x31 plays. At the end of the animation -> state 0.
   - **7 coming out** (Green only; animation 6, 28 frames = 56 game frames). While `f < 16` (the first 32
     game frames): position += forward * 6.0 * dt along its yaw (192 units). Then it stands until the
     animation ends: flags `0x1 | 0x4` cleared, state 0. It cannot be hit until then.
   - 3, 0x11: dying, as above. 6, 8: nothing.
5. In states 0, 1, 6, 8, 9: `hdAsEnemyApplyHits`; on a kill state 3, animation 5 once without a blend.
6. In every state: `0x18D080` (pushed out of other enemies with hit points and without flag `0x1`, to
   `0.8 * (r1 + r2)`; so not by Pink Humans, nests or Green Humans still coming out) and `0x18D020` (pushed
   out of walls and doors as a sphere of `1.2 * radius` = 153.6).
7. Pit test: `hdAsStageLineHitFloor` from the position straight down to y = -10000. If there is no floor,
   the position is put back to where it was at the start of the frame. So a human stops at the edge of a
   pit or of the map (the push in step 6 is undone as well).
8. Contact: the damage is set back to 10.0 and `hdAsEnemyBodyHitPlayers` runs in every state while hit
   points > 0 (also while coming out).
9. Drawing as for every enemy: model at y = 0, node at y = 100, shadow of radius x 2 * radius while alive.

There is no retreat, no strafing and no difference between Green and Blue other than the speed (and so the
lunge speed) [H].

### The shot (`VFXND_EnmBullet_Straight`, effect kind 0x11, 0x134080) [H]

The shot is an effect task, not an enemy node: player shots do not hit it, it has no hit points and gives
no score. Creation in state 9:

| Field (effect work) | Value | Meaning |
|---|---|---|
| `+0x10` | `*0x3DFE64` | sprite texture |
| `+0x18` | 1 | number of bullets |
| `+0x1C` | 16 | trail sprites per bullet |
| `+0x20` | 0 | homing target (none) |
| `+0x24` | description: word 1 = 32.0 | damage 32 |
| `+0x90` | world position of bone index 0x31 (49) of the model (`0x14D200`), with y replaced by the saved target y | start |
| `+0x9C` | normalize(saved target position - start) | direction; horizontal because the y values are equal |
| `+0xA8` | (0, 1, 0) (from `0x39FCE0`) | drift direction of the trail sprites |
| `+0x50` | 14.0 | speed per frame |
| `+0x54` | 90.0 | spread angle, unused with one bullet |
| `+0x58` | 16.0 | hit radius term, and half the shadow radius |
| `+0x5C` | 0 | homing strength |
| `+0x60`, `+0x64` | 80, 80 | trail sprite size |
| `+0x68`, `+0x6C` | -0.4, -0.8 | size change per frame (random between) |
| `+0x70`, `+0x74` | 4, 8 | drift speed (random between); `+0x78` = 0 drift slowdown |
| `+0x7C` | 0 | sprite spin |
| `+0x84` | 0.5 | size factor of the end burst |
| `+0x88` | 180.0 | life in frames |
| `+0xC0` | (192, 64, 255, 255) | start color |
| `+0xD0` | (192, 64, 255, 0) | end color (alpha falls by 17 per frame, 15 frames per sprite) |

Each frame [H]: position += direction * 14 * dt; one new trail sprite per frame at the bullet's position;
`hdAsStageLineHitWalls` from the old to the new position (walls and doors; on a hit the bullet moves to the
hit point); `hdAsPlayersHitBySphere(16.0, position, description)`: every player with invulnerability timer
<= 0 nearer than `0.5 * 135 + 16` = 83.5 gets 32 damage. The bullet ends when it hit a player, hit a wall,
its y is <= 0, or its age is over 180 frames (2520 units). At the end: effect 3 with 8 sprites in the same
color at half size; the task itself ends when the trail has faded. A round shadow of radius 32 follows the
bullet.

The whole effect ends at once (and a new one does not start) while any active player's option attack is
running (`0x18CDE0`: option flag `0x8` at P `+0x360`) [H]. So the option attack clears enemy shots.

The target position is saved when state 9 starts, 38 game frames before the shot leaves, and the shot does
not home; a moving player is missed [M, consequence].

## 5. Files in ZAKOST01.FBC

Container order [H] (fbc_list.py on the original file):

| Slot | Entry | Contents |
|---|---|---|
| 0 | `zako01Tex.rp2` | texture dictionary: `zako02A`, `zako02B`, `zako02C` (256 x 256 each), `Monster2Nest_Texture` (256 x 256) |
| 1 | `zako01.fbc` | group 0 `Model.fbc`: `enm01A.dff`, `enm01B.dff`, `enm01C.dff`; group 1 `Anm.fbc`: `enm01_00.anm` .. `enm01_06.anm` |
| 2 | `zako01gen.fbc` | group 0 `Model.fbc`: `enm01Gen.dff`; group 1 `Anm.fbc`: `enm01Gen_00.anm`; group 3 `Dma.fbc`: `enm01Gen_00.dma` (group 2 is empty) |

The loader `0x193210` reads group 0 as models, groups 1-3 as animation data of three kinds (group 3 being
the delta-morph animations) [H for the walk, M for the kinds]. Model handles in order: 0 `enm01A`,
1 `enm01B`, 2 `enm01C`, 3 `enm01Gen`; the pool table binds them to ids 0xC, 0xD, 0xE, 0xF. The three human
models share the animation set.

Models [H] (rwchar.py info, rw_dump.py):

| Model | Id | Geometry | Texture |
|---|---|---|---|
| `enm01A.dff` | 0xC Pink | skinned, 939 vertices, 1370 triangles, 59 bones, up to 4 weights | `zako02A` |
| `enm01B.dff` | 0xD Green | same mesh and skeleton | `zako02B` |
| `enm01C.dff` | 0xE Blue | same mesh and skeleton | `zako02C` |
| `enm01Gen.dff` | 0xF nest | not skinned: 139 vertices, 254 triangles, one frame, one delta-morph target ("pSphere4") | `Monster2Nest_Texture` |

That texture A is the pink one and so on is from the names only [M]. The human model's bounds are x -13..13,
y 0..27, z -28.4..20.5 before the scale of 8 (so about 216 units tall). Bone index 49 is where the shot
starts (a hand or muzzle) [M].

Animations (index in `Anm.fbc`; lengths from rwchar.py anim, converted to the 24-per-second timeline the
game uses) [H for lengths and indexes]:

| Index | File | Seconds | Frames (24/s) | Game frames at 0.5 | Used for |
|---|---|---|---|---|---|
| 0 | `enm01_00.anm` | 0.042 | 1 | 2 | not used (a 2-node stub) |
| 1 | `enm01_01.anm` | 1.000 | 24 | 48 | walk, looping (all three humans) |
| 2 | `enm01_02.anm` | 1.708 | 41 | 82 | not used by the stage 1 code |
| 3 | `enm01_03.anm` | 1.708 | 41 | 82 | melee (state 1); hit window frames 10..30 |
| 4 | `enm01_04.anm` | 1.167 | 28 | 56 | shoot (state 9); shot at frame 19 |
| 5 | `enm01_05.anm` | 1.750 | 42 | 84 | death (state 3), played once |
| 6 | `enm01_06.anm` | 1.167 | 28 | 56 | Green Human coming out of the nest (state 7); moves while frame < 16 |
| 0 (nest) | `enm01Gen_00.anm` | 2.417 | 58 | 116 | nest, looping; one node, two identical keys (no motion) |
| 0 (nest morph) | `enm01Gen_00.dma` | 2.5 | 60 | 120 | morph weight 0 -> 0.75 in 1.25 s, back to 0 in 1.25 s, looping (the pulse) |

## 6. Sounds [H]

| Id | Slot file (bank 2) | Used by |
|---|---|---|
| 0x31 (49) | `SE020.vag` | Green / Blue shot fired (`*0x2D6414`, 0x182920) |
| 0x32 (50) | `SE021.vag` | Green / Blue melee at animation frame 10 (`*0x2D6410`); nest spawns a Green Human (`*0x2D6418`, 0x1820D0) |
| 0x38 (56) | `SE027.vag` | human or nest killed (`0x1911D0`, ids 0xC-0xF) |
| 0x49 (73) | `SE044.vag` | any enemy hit by a shot (`0x18DEC0`) |

All through `hdAsSePlay` (0x1B5C70); no other variant is used by these routines.

## 7. Other things a port needs

- Per-difficulty data: only the shared wave reload and chance tables and the 0.001 hit point rule. The nest
  keeps 60 hit points in difficulty 3 because its routine does not call `0x18CEB0` [H].
- Doors: stage 1 has one normal door at (1200, -10, 2200) and the exit door at (197.5, -10, -3750) (table
  `0x2E4B20[1]` = `0x3A5CE0`) [H]. The enemy code has no door logic of its own: Green and Blue Humans are
  pushed by doors as by walls, shots end on them, the line-of-sight test for shooting and for the wave spawn
  point treats them as walls, and Pink Humans ignore them (spline only).
- Pits and map edge: only Green and Blue Humans test the floor (step 7 above). Pink Humans and nests do not
  move off their data.
- An enemy can only be shot while on screen (stage 0 document); this includes the nests, and a nest also
  only spawns while on screen.
- The enemy time scale multiplies the nest timer, the humans' movement, shot timer and animation, and the
  bullet's motion; the hit lockout and flash timers ignore it.
- The boss phase ends every stage enemy (state 0x13): humans and nests are removed without score.
- Player start for stage 1 is (-600, 222) (stagetab.py); the nearest nest is the one at (-850, 640).

## Not determined

- Placement record word 11 (-1 in the nest records): no reader found.
- Whether any code enters states 2, 6 or 8 for the humans, and what animation 2 (`enm01_02.anm`) and
  animation 0 were meant for.
- The exact look of the effects (kind 3 bursts, the bullet sprites, texture `*0x3DFE64`); only the parameters
  were read. The generic effect pause / stop flags at effect work `+4` were not followed.
- Which bone index 49 is by name, and the player's center height that becomes the bullet's y (100 is
  assumed from the enemy code's own convention).
- That the animation callback fires at the end of each loop pass is read from `0x14F380` only; the caller
  chain inside the RenderWare animation code was not traced.
- Whether the nest's morph animation data is read exactly as decoded here (two keys of 1.25 s); the bytes
  were read by hand.

## Proposed names

```
001835c0	Enemy09_human0_proc	one task for the 64 Pink Humans on the stage 1 splines
00182920	Enemy10_human1_proc	Green Human (id 0xD, from nests) and Blue Human (id 0xE, wave)
001820d0	Enemy12_human_Gen_proc	the nest: spawns Green Humans
00183e20	hdAsHumanAnimEnd	animation-end callback of the humans
00183f30	hdAsHumanWaveSpawn	(pos) stage 1: one Blue Human
00134080	VFXND_EnmBullet_Straight	effect kind 0x11: straight enemy shot (human1, boss01, Boss04)
00134fc0	VFXND_EnmBullet_Parabola	effect kind 0x10 (name from table 0x2D3230)
0018cde0	hdAsOptionAttackRunning	any active player with option flag 0x8
0018d570	ModelMorphEnable	delta-morph layer on, morph animation 0
0014de60	ModelMorphInit	(model)
0014c9a0	ModelSetMorphAnim	(start, model, index)
0014c7c0	ModelSetMorphMode	(model, mode, func, arg)
0014d200	ModelBoneMatrix	(model, bone index) world matrix, position at +0x30
0014d2e0	ModelSceneAdd	(model, scene owner)
0014d250	ModelSceneRemove	(model)
0014f380	ModelAnimLoopCallback	calls the user callback at the end of each animation pass
```

---

Part of the [MiSTer Boomer Shooter Collection](../../../README.md).
This project was developed with the assistance of AI.
