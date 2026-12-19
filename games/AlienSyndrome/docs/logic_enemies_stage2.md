# Alien Syndrome (PS2): stage 2 regular enemies (the frogs and their eyes)

How the regular enemies of stage 2 are spawned and how they behave, read from the decompiled listing
(`data/ghidra/annotated`), the tables in `AS.ELF` and the unpacked files. This document only says what
differs from [logic_enemies_stage0.md](logic_enemies_stage0.md) and
[logic_enemies_stage1.md](logic_enemies_stage1.md); the enemy ids, the placement record, the enemy control
task, the wave function, the model pools, the node and per-enemy block "B" layouts, the states,
`hdAsEnemyApplyHits`, the push helpers and the sound table are described there and are the same here. Same
conventions: **[H]** the code or data shows it directly, **[M]** mechanics shown and meaning inferred,
**[L]** a guess that fits; `(0x......)` is the function a claim comes from. "dt" is the frame scale (about
1.0 per 1/60 s frame, times the enemy time scale). All speeds and timers are per 1/60 s frame. Everything
marked [H] was read in the listing or in the data; nothing here was verified by running the game. The stage
2 boss (boss02, with its Maggots and Egg) is not covered.

## What a port needs

| Item | Value |
|---|---|
| Enemy kinds in stage 2 | Frog0 (id 0x18, wave spawn, hops at the player, contact only), Frog1 (id 0x19, wave spawn, hops with a random side angle and spits eyes), Frog2 (id 0x1A, placed, lives under the pits, cannot be hit, leaps up and spits an eye), Frog Eye (id 0x1B, the shot; an enemy node that can be shot down) |
| Path walkers | none. There is no "Pink" kind in stage 2; nothing reads the stage's `Path.fbc` |
| Enemies at stage start | exactly 10 Frog2, one per placement record, all at y = -2000 under floorless areas (table below). Nothing else until the first wave attempt at frame 300 |
| Wave spawner | timing and chance as in stage 0 (300 frames, then 60 / 30 / 15 / 0; 60 / 80 / 90 / 99 %); each success picks 50 % Frog0, 50 % Frog1 and creates it off screen if a model of that kind is free |
| Live caps (model pools) | Frog0 5, Frog1 5, Frog2 10 (all used by the placements), Frog Eye 10 (shared by Frog1 and Frog2) |
| Hit points | 3.0 for Frog0 and Frog1 (difficulty 3: 0.001); Frog2 cannot be hit at all; eye 0.01 (difficulty 3: 0.001) |
| Collision radius | frogs 100, eye 64; center height y = 100, Frog0 / Frog1 model drawn at y = 0 |
| Speed | 14 per frame, but only while the hop animation frame is between 10 and 18 (about 16 of every 50 game frames, about 224 units per hop); eye 10 |
| Contact damage | Frog0 and Frog1: 10 per touch, test distance < `0.1 * 135 + 0.9 * 100` = 103.5. Frog2: none |
| Frog1 spit | first possible 180 frames after its spawn, then at most once per 180 frames; needs 3D distance <= 800, animation frame < 4, a free eye model and a 9.9 % roll per frame; the eye appears at animation frame 10 (game frame 20) |
| Frog2 leap | first possible after a random 900..1200 frames, then at most once per 180 frames; needs 3D distance <= 2400 (measured from y = -2000), animation frame < 4, a free eye model and a 9.9 % roll per frame; rises from y = -2000 to y = 0 and falls back in 63 frames on a half sine; the eye appears at animation frame 10 (about game frame 25, frog at y = -98) |
| Eye | straight, 10 per frame, horizontal, aimed at the target (Frog1: where it stood when the spit started; Frog2: tracked until the eye appears); 25 damage within 67.5 units of a player; ends on a wall or door, a player, or when shot (any player shot kills it, 200 points); no life timer, no distance removal |
| Score | 200 per kill for Frog0, Frog1 and the eye |
| Despawn | Frog0 and Frog1 are removed without effect beyond 2000 units (x, z) from the players' average position; Frog2 and eyes never |
| Pits | Frog0 and Frog1 never leave the floor (a move off the floor model is undone); Frog2 never leaves the pits (a move under the floor model is undone) |
| Animation speed | 0.5 authored frames (24 per second in the file) per game frame; 0.4 during the Frog2 leap |
| Model scale | frogs 1.0 (not set by the code) [M]; eye 10.0 uniform |
| Sounds (bank 2 slots) | 0x49 hit (SE044.vag), 0x38 killed (SE027.vag), 0x31 eye launched (SE020.vag) |
| Drops | none |

## 1. Spawning

### Type table and ids [H] (table `0x3A26E0`, 48-byte records, `0x191960`)

| Id | Table index | Routine | Display name (stats block) | Word 9 (extra work) |
|---|---|---|---|---|
| 0x18 | 21 | `Enemy21_Frog0_proc` 0x181500 | "Frog0" | 0 |
| 0x19 | 22 | `Enemy21_Frog0_proc` 0x181500 (same routine) | "Frog1" | 0 |
| 0x1A | 23 | `Enemy23_Frog2_proc` 0x180AF0 | "Frog2" | 0 |
| 0x1B | 24 | `Enemy24_Frog_Eye_proc` 0x1802D0 | "FrogEye" | 0 |
| 0x1C | 25 | `Enemy25_boss02_proc` 0x16B500 | boss, not covered | 0 |
| 0x20 | 29 | "boss02 Maggot proc" 0x16AEE0 | boss room only | 0 |
| 0x21 | 30 | "boss02 Egg proc" 0x16A8B0 | boss room only | 0xC800 |

Indexes 26-28 (ids 0x1D-0x1F) are empty in the type table. Maggot and Egg belong to the boss room, not to
the stage [H]: their ids appear only in the boss room pool table (`0x2D3E10[2]` = `0x3A1330`: ids 0x1C x 1,
0x1D x 8, 0x1E x 8, 0x1F x 2, 0x20 x 20, 0x21 x 1, 0x22 x 1, 0x23 x 1, 0x24 x 2) and in the boss room
placement table (`0x2D3E50[2]` = `0x3A15E0`: id 0x1C boss02 and id 0x21 Egg, both at the origin), and no
stage 2 routine creates them.

Unlike the two "human1" entries of stage 1, the shared Frog0 routine **does** test the id: id 0x19 hops at a
random side angle and spits eyes, id 0x18 does neither [H] (0x181500).

### Placement records (table `0x2D3E30[2]` = `0x3A1F40`) [H]

| # | Id | Position x, y, z | Rotation | Words 8-10 | Word 11 |
|---|---|---|---|---|---|
| 0 | 0x1A | 2100, -2000, 250 | 0, 0, 0 | 1, 1, 1 | 0 |
| 1 | 0x1A | 3100, -2000, 700 | 0, 0, 0 | 1, 1, 1 | 0 |
| 2 | 0x1A | 700, -2000, 3100 | 0, 0, 0 | 1, 1, 1 | 0 |
| 3 | 0x1A | -1800, -2000, 2900 | 0, 0, 0 | 1, 1, 1 | 0 |
| 4 | 0x1A | -1700, -2000, 2000 | 0, 0, 0 | 1, 1, 1 | 0 |
| 5 | 0x1A | -3000, -2000, 100 | 0, 0, 0 | 1, 1, 1 | 0 |
| 6 | 0x1A | -2700, -2000, -1800 | 0, 0, 0 | 1, 1, 1 | 0 |
| 7 | 0x1A | 2800, -2000, -2800 | 0, 0, 0 | 1, 1, 1 | 0 |
| 8 | 0x1A | 600, -2000, -2300 | 0, 0, 0 | 1, 1, 1 | 0 |
| 9 | 0x1A | -1400, -2000, -2000 | 0, 0, 0 | 1, 1, 1 | 0 |

The list ends with id 0x3C. Each record starts one `Enemy23_Frog2_proc` task, which reads only the position
(the rotation and words 8-11 are not read; the node's rotation stays 0 until it turns toward a player) [H]
(0x180AF0).

All ten positions lie where the floor collision model (`as_map02coli2.rp2`) has **no** triangle, that is,
over pits [H, checked against the unpacked file]. The floorless area around each point reaches 275 to 3250
units along the axes, so the pits are connected channels rather than round holes. The nearest placement to
the player start (-300, 427) is #4 at 2106 units; none is on screen at the start [M, arithmetic].

### Model pools (table `0x2D3DF0[2]` = `0x3A1180`) [H]

| Model index | Id | Instances | Model file |
|---|---|---|---|
| 0 | 0x18 Frog0 | 5 | `enm02.dff` (slot 0 of `Model.fbc`) |
| 1 | 0x19 Frog1 | 5 | `enm02.dff` (slot 1, the same bytes) |
| 2 | 0x1A Frog2 | 10 | `enm02.dff` (slot 2, the same bytes) |
| 3 | 0x1B Frog Eye | 10 | `enm02_eye.dff` |

`hdAsEnemyCtlProc` makes no `0x192A70` call for stage 2 (only for stages 0, 1, 4 and 5), so there is no
"nearest N walkers keep a model" logic here [H] (0x191BA0).

### No path walkers [H]

The only callers of `hdAsPathAdvance` / `hdAsPathInit` are the stage setup (`0x15E640`, which fills the path
records for every stage that has the group) and the group tasks of slime0, human0, SpitterA and TwistA
(grep of the listing). None of the four stage 2 routines, their callbacks or the stage 2 wave spawner calls
them. Stage 2's `Path.fbc` (a byte copy of stage 1's 64 splines) is loaded and never used. A port can ignore
it.

### The wave spawner for stage 2 (`0x181F70`) [H]

`0x192570` is unchanged (first attempt after 300 frames, reload 60 / 30 / 15 / 0 frames, chance table
`0x2D7160` = 60, 80, 90, 99 %, a point 128 pixels outside a random screen edge, on the floor, with no wall
between it and the players' average position). At its end it calls `0x181F70(point)` for stage 2:

- a random 0 or 1 (`(rand % 1000) * 0.001 * 2`, truncated);
- 1: if a Frog1 model is free (`0x191A50(0x19)`): `0x1917C0(0x19, template 0x2D626C, stats 0x2D6138,
  animation 0, loop)`;
- 0: if a Frog0 model is free (`0x191A50(0x18)`): `0x1917C0(0x18, template 0x2D61E0, stats 0x2D6100,
  animation 0, loop)`;
- the new node gets the point, rotation (0, 0, 0) and state 0. If the pool of the chosen kind is empty
  nothing is created, and the timer still restarts.

Because the spawn point must be on the floor model, wave frogs never appear over a pit.

### No generator

There is no nest-type enemy. Frog2 is the nearest thing to one: a permanent, unkillable source of eyes at a
(slowly wandering) position in the pits. Nothing in stage 2 creates Frog0 or Frog1 except the wave [H].

## 2. Shared data for stage 2

### Templates and stats [H]

| Stats / template | Name | Hit points | Second | Speed | Radius | Score |
|---|---|---|---|---|---|---|
| `0x2D6100` / `0x2D61E0` | Frog0 | 3.0 | 3.0 | 14.0 | 100 | 200 |
| `0x2D6138` / `0x2D626C` | Frog1 | 3.0 | 3.0 | 14.0 | 100 | 200 |
| `0x2D6170` / `0x2D62F8` | Frog2 | 3.0 (never used) | 3.0 | 14.0 | 100 | 200 (never given) |
| `0x2D61A8` / `0x2D6384` | FrogEye | 0.01 | 0.01 | 10.0 | 64 | 200 |

The other stats words are as in stage 0 (1, state 0, 1.0, 10.0, resistance 0). The "second" value is 3.0
here (100.0 for the slimes and humans); it is not read by the frog code. Nothing varies by difficulty except
the wave tables and the 0.001 hit point rule (`0x18CEB0`, called by Frog0 / Frog1 and by the eye).

The one sound id used by the routines is the word at `0x3CE6B0` (gp - 0x7E40) = `0x31` [H].

### Block B values set by the frog routines [H]

| Offset | Value |
|---|---|
| `0x1C` | color (255, 255, 255, 255); Frog2 rewrites r, g, b every frame (below) |
| `0x2C` | 1.0 (effect size) |
| `0x30` | 3D distance to the target |
| `0x58` | 160.0, -1.0: the melee cone values are filled in as for the humans, but no frog routine calls `hdAsPlayersHitByCone`, so there is no melee |
| `0x60` | hit description; word 1 (damage) = 10.0 (contact) |

### States used in stage 2

| State | Meaning |
|---|---|
| 0 | hop / chase (Frog0, Frog1); wander under the floor (Frog2); flying (eye) |
| 1 | Frog1 spitting |
| 3 | dying (death animation 2) |
| 0xC | Frog2 leaping |
| 0x11, 0x12, 0x13 | fading out, finished, told to end (as in stage 0) |

States 2, 6, 7, 8 and 9 are named in the callback or in the hit test, but nothing in the stage 2 code enters
them [H].

The animation-end callback `0x181E50`, shared by the three frogs [H]: state 3 -> stop the attached effects,
state 0x11; states 0xC, 9, 8, 1, 6, 2 -> state 0, animation 0 started with a blend (blend time 1.0), loop
mode (states 9, 8, 1 also clear the event's done flag at B `+0x94`). In state 0 it does nothing.

### Common frame pieces [H]

- Animation step: `0x14C0D0(0.5 * dt, model, 0, 0)`; all animation frame numbers below are on the
  24-per-second timeline, so game frames = 2 x (2.5 x during the Frog2 leap).
- All three frog animations are 25 frames long (50 game frames at 0.5).
- No scale is written to a frog model and there is no size wobble.
- Kill sound 0x38 for ids 0x18-0x1B (`0x1911D0`). Effect color (`0x191290`): ids 0x18, 0x19, 0x1A
  (128, 160, 160, 255); id 0x1B (255, 255, 255, 255).
- Dying (Frog0, Frog1): state 3 plays animation 2 once with a blend (25 frames = 50 game frames); burn fade
  and fade-out (alpha -= 8 * dt, about 32 frames) as in stage 0.

## 3. Frog0 and Frog1 (ids 0x18, 0x19, `Enemy21_Frog0_proc` 0x181500)

Start [H]: clears node flag `0x1`; uses the model instance its creator put in node `+0xA0`; applies the
difficulty 3 rule; adds the model to the scene; sets the callback `0x181E50`. Spit timer = 180 (for both
ids; only Frog1 uses it). State 0, animation 0 looping (from `0x1917C0`).

Each frame, when not paused [H]:

1. Removal: if the x, z distance from the players' average position is over 2000 (`0x18EE80`): pending hits
   freed, state 0x13, the task ends (no score, no effect). In every state.
2. Spit timer -= dt (in every state). `f` = current animation frame (read before the step). The position is
   remembered for the pit test. Animation advances by `0.5 * dt`.
3. The target is dropped when it is dead or frozen (`0x18EC20`).
4. State 0:
   - No target: take `hdAsEnemyNearestPlayer(position)`, set the forward vector to (0, 0, 0); no move this
     frame.
   - With a target, **on the ground** (`f <= 10` or `f >= 18`): yaw eases toward the target by `0.15 * dt`
     of the angle difference (`0x18EDC0`). The position does not change. Frog1 also draws a new hop
     direction every such frame: `hop yaw = yaw + (rand % 2000 - 1000) * 0.001 * 45`, that is the current
     yaw plus a uniform -45..+45 degrees; the value from the last ground frame is the one used.
   - With a target, **in the air** (`10 < f < 18`): forward = (0, 0, 1) rotated about y by the yaw (Frog0)
     or by the hop yaw (Frog1); position += forward * 14 * dt. The yaw does not change, so a Frog1 keeps
     facing where it looked at take-off while moving up to 45 degrees to the side.
   - There is no vertical motion in the code: the node stays at y = 100 and the model at y = 0; the jump arc
     is entirely in animation 0 [H for the code, M for the look]. No gravity.
   - One hop cycle is 50 game frames: about 20 on the ground, 16 in the air (224 units), 14 on the ground.
     Average speed about 4.5 per frame [M, arithmetic].
   - `d` = 3D distance to the target (`0x18EE30`), after the move.
   - Frog1 only: if `d <= 800`, the spit timer is <= 0, `f < 4`, an eye model is free (`0x191A50(0x1B)`)
     and a random `(rand % 1000) * 0.1` is above 90 (99 in 1000): timer = 180, state 1, animation 1 from
     its start without a blend, "once" mode. One eye model is taken from the pool and removed from the
     scene, and the task `hdAsEntryFrogEyeProc` starts with: start position = (frog x, **target's y**,
     frog z), direction = normalize(target x - frog x, 0, target z - frog z). There is no facing test and
     no line-of-sight test.
5. State 1 (animation 1, 25 frames = 50 game frames): nothing; the frog stands. At the end of the animation
   the callback returns it to state 0.
6. In states 0, 1 (and 6, 8, 9): `hdAsEnemyApplyHits`; on a kill state 3, animation 2 with a blend (blend
   time 1.0), "once".
7. In every state: `0x18D080` (pushed out of other enemies with hit points and without flag `0x1`; so by
   other Frog0 / Frog1, not by Frog2 or eyes) and `0x18D020` (pushed out of walls and doors as a sphere of
   `1.2 * radius` = 120).
8. Pit test: `hdAsStageLineHitFloor` from the position straight down to y = -10000. No floor: the position
   is put back to where it was at the start of the frame. So a frog cannot hop across or into a pit; a hop
   toward a pit is cancelled frame by frame.
9. Contact: damage 10.0, `hdAsEnemyBodyHitPlayers` in every state while hit points > 0 (test distance
   103.5).
10. Hit timers and flash, then drawing as for every enemy: model at y = 0, node at y = 100, model rotation =
    node rotation, color from B, blob shadow sized by the radius while hit points > 0.

Frog0 (id 0x18) has no attack other than contact: no spit, no melee [H]. With the average hop speed of 4.5
it is about as fast as a Blue Human but moves in bursts of 14 per frame.

## 4. Frog2 (id 0x1A, `Enemy23_Frog2_proc` 0x180AF0)

Start [H]:

- Node flags `|= 0x1 | 0x2 | 0x4`: not an obstacle, not a missile target, cannot be hit. They are never
  cleared.
- Takes a pool instance of id 0x1A; animation 0; added to the scene; callback `0x181E50`.
- Template `0x2D62F8`, stats `0x2D6170`. Position (node and model) = the placement record's position, so
  y = -2000.
- Leap timer = `(15 + random 0..5) * 60` = 900..1200 frames.
- `0x18CEB0` is not called (irrelevant, it cannot be hit).

Each frame, when not paused [H]:

1. Leap timer -= dt. `f` = animation frame. The position is remembered. Animation advances by `step * dt`,
   step = 0.5 normally and 0.4 from the start of a leap until the leap's sine ends.
2. Target dropped when dead or frozen.
3. State 0 (under the floor):
   - No target: take the nearest player (by 3D distance from its own position), forward = (0, 0, 0).
   - With a target, `f <= 10` or `f >= 18`: yaw eases toward the target by `0.15 * dt`; and a new hop
     direction is drawn every such frame: `hop yaw = (rand % 1000) * 0.001 * 360`, uniform 0..360 degrees,
     unrelated to the target.
   - With a target, `10 < f < 18`: forward = (0, 0, 1) rotated by the hop yaw; position += forward * 14 *
     dt. So it wanders at random, one 224-unit hop per 50 frames, facing the player.
   - Leap: if the target exists, `d <= 2400` (3D, from the frog's position 2000 below the floor, so about
     1160..1330 units horizontally depending on the player's center height [M]), the leap timer is <= 0,
     `f < 4`, an eye model is free and the 99-in-1000 roll passes: angle = 0, timer = 180, state 0xC,
     animation 1 from its start, "once", step = 0.4; an eye model is reserved and removed from the scene;
     `hdAsEntryFrogEyeProc` starts with start position = (frog x, target's y, frog z) and direction toward
     the target (both are overwritten on the next frame, below).
4. State 0xC (the leap):
   - eye start position = (frog x, **100.0**, frog z); if there is a target, eye direction =
     normalize(target x - frog x, 0, target z - frog z). These are refreshed every frame until the entry
     task reads them, so the eye is aimed at the target's position at the moment it appears.
   - angle += `0.050265484 * dt` (pi / 62.5); `s = sin(angle)`; node y = `2000 * s - 2000`.
   - when angle >= pi (after 63 frames): step = 0.5, state 0, animation 1 restarted without a blend in loop
     mode. (The "once" animation 1, 25 frames at 0.4, ends in the same frame or one frame earlier; if its
     callback runs first it sets state 0 with animation 0 instead. Either way the frog is back near
     y = -2000, between about -1950 and -2050, and keeps that y until the next leap sets it from the sine
     again [M for the exact frame].)
   - x and z do not change during the leap.
5. No hit test, no push against enemies or walls, no contact damage, no distance removal, no death: none of
   those functions is called [H]. Its hit list is freed every frame.
6. Floor test, reversed: `hdAsStageLineHitFloor` from (x, y + 10000, z) down to the node position. If the
   line **hits** the floor model, the position is put back to the frame's start. So Frog2 can only move
   where there is no floor above it: it stays inside the pits [H for the code, H for the data check of the
   ten start points].
7. Drawing: model position = node position **including y** (no y = 0 rule), model rotation = node rotation.
   Model color r = g = b = `16 + 239 * s`, alpha 255, with `s` the last sine value (0 before the first
   leap): nearly black (16) while under the floor, full white at the top of the leap. No shadow. No
   off-screen test.

Leap timeline at dt = 1 [M, arithmetic]: frame `n` after the start has y = `2000 * sin(n * 0.0502655) -
2000`: about -1040 at frame 10, -98 at frame 25 (the eye appears: animation frame 10 at 0.4 per frame), 0 at frame
31 (the top; the model origin is at floor height and the roughly 200-unit frog fully above it), about -990 at
frame 52, back at -2000 at frame 62.5. The vertical speed at the start is about 100 units per frame.

After a leap the next one can start 180 frames later, again only on a frame with `f < 4` (8 of every 50
frames) and the 9.9 % roll, so on average about 60 more frames [M].

## 5. The eye

### Launch task (`hdAsEntryFrogEyeProc` 0x180900) [H]

Created by a Frog1 or a Frog2 with a pointer to `{ parent node, reserved pool entry, -, direction x y z,
start position x y z }` in the parent's work. Each frame (it does not test the pause flag itself, but the
parent's animation stands still while paused):

- parent state 0x13: the pool entry is given back, the task ends;
- parent animation frame >= 10: the eye is created (below), the task ends;
- parent hit points <= 0: the pool entry is given back, the task ends. (Order as listed, so a Frog1 killed
  before frame 10 of its spit makes no eye.)

Creation: `0x191960(0x1B)`; node `+0xA0` = the reserved pool entry; template `0x2D6384` (radius 64), stats
`0x2D61A8`; node flags `|= 0x1 | 0x2` (not an obstacle, not a missile target; it **can** be hit); state 0;
position = the start position; rotation = the parent's rotation; forward = the direction; animation 0, loop
mode.

So the eye starts at the frog's own x, z (not at a bone), at the height of the target's center for a Frog1
and at y = 100 for a Frog2, and flies horizontally.

### Flight (`Enemy24_Frog_Eye_proc` 0x1802D0) [H]

- Start: difficulty 3 rule; model added to the scene; model scale (10, 10, 10); a spin rate about y of
  +(8..16) or -(8..16) degrees per frame (50 % each sign, `8 + (rand % 1000) * 0.008`), no spin about x or
  z; waits while game flag `0x1` (pause) is set; then sound `0x31`.
- Each frame, when not paused:
  - rotation yaw += spin * dt (in every state);
  - state 0: old position saved; position += forward * 10 * dt (speed from the stats block). It never
    turns, has no life timer and is not removed by distance.
  - hits: it reads its own hit list. Every record from player 0 or 1 subtracts its damage, with no lockout
    and no resistance; when hit points reach 0 that player gets 200 points and the eye ends. No combo, no
    kill count, no hit or kill sound. With 0.01 hit points any shot kills it.
  - player damage: `hdAsPlayersHitBySphere(0.0, position, description)` with damage 25.0: every player
    whose invulnerability timer is <= 0 and whose center is nearer than `0.5 * 135` = 67.5 (3D) gets a
    25-damage hit; a hit ends the eye.
  - walls: `hdAsStageLineHitWalls` from the old to the new position; a wall or door ends the eye at the hit
    point.
  - state 0x12, or state 0x13 from outside (boss phase): ends.
- End: effect 3 (`VFXND_ScatterSprite`) at its position with 4 sprites, texture `*0x3DFE84`, direction
  (0, 1, 0), parameters 256, 320, 2, 4, 16, 32, 0, 1, 4, 1, 0.075, -10000, 0, 10, 10, color (255, 0, 0, 192)
  from `0x191670`; then `0x18D8E0` returns the model and removes the node.
- Drawing: model position and rotation = node position and rotation; a round blob shadow of radius 64 under
  it at y = 1 (`hdAsShadowRequest`).
- As for every enemy node, player shots only reach it while it is on screen (stage 0 document).

Unlike the humans' bullet of stage 1 this is an enemy node, so the option attack does not clear it through
`0x18CDE0`; whether the option attack's own enemy sweep destroys it was not followed (it lacks node flag
`0x20`, so it is not skipped) [M].

An eye that misses flies on until it meets a wall or a door. The line test is against the wall model only,
so it crosses pits freely [H].

## 6. Files in ZAKOST02.FBC

Container order [H] (fbc_list.py on the original file):

| Slot | Entry | Contents |
|---|---|---|
| 0 | `zako02Tex.rp2` | texture dictionary: `Monster3_Texture` (256 x 256, 8-bit), `Monster3_R` (64 x 64, 4-bit) |
| 1 | `zako02.fbc` | group 0 `Model.fbc`: `enm02.dff` three times (slots 0, 1, 2; byte-identical; the unpacked folder names them `enm02.dff`, `enm02.slot001.dff`, `enm02.slot002.dff`); group 1 `Anm.fbc`: `enm02_00.anm`, `enm02_01.anm`, `enm02_02.anm` |
| 2 | `zako02eye.fbc` | group 0 `Model.fbc`: `enm02_eye.dff`; group 1 `Anm.fbc`: `enm01Gen_00.anm` |

Model handles in order (`0x193210`): 0, 1, 2 = the three copies of `enm02`, 3 = `enm02_eye`; the pool table
binds them to ids 0x18, 0x19, 0x1A, 0x1B. The three frogs are therefore the same model with the same
texture; Frog0 and Frog1 cannot be told apart by look, and Frog2 only by its darkened color [H].

Models [H] (rwchar.py info, rw_dump.py, rwps2.py info):

| Model | Id | Geometry | Texture |
|---|---|---|---|
| `enm02.dff` | 0x18, 0x19, 0x1A | skinned, 38 bones, one weight per vertex; six atomics: two of 38 vertices / 60 triangles and four of 106 vertices / 136 triangles (500 vertices, 664 triangles in all); every material has a MatEffects extension | `Monster3_Texture` (`Monster3_R` is not named by a material; it is the MatEffects map [L]) |
| `enm02_eye.dff` | 0x1B | not skinned: one atomic, 76 vertices, 120 triangles, one frame | `Monster3_Texture` |

The first small frog geometry has bounds x -31.3..8.7, y 164.1..204.1, z -2.5..32.1, so the frog is about
200 units tall at scale 1 [M]. The eye mesh is drawn at scale 10.

Animations (index in `Anm.fbc`; lengths from rwchar.py anim, converted to the 24-per-second timeline) [H for
lengths and indexes]:

| Index | File | Seconds | Frames (24/s) | Game frames at 0.5 | Used for |
|---|---|---|---|---|---|
| 0 | `enm02_00.anm` | 1.042 | 25 | 50 | hop cycle, looping (all three frogs); the frog moves while the frame is between 10 and 18 |
| 1 | `enm02_01.anm` | 1.042 | 25 | 50 (62.5 at 0.4) | spit: Frog1 state 1; Frog2 leap (state 0xC, at 0.4 per frame); the eye appears at frame 10 |
| 2 | `enm02_02.anm` | 1.042 | 25 | 50 | death (state 3), played once |
| 0 (eye) | `enm01Gen_00.anm` | 1.208 | 29 | - | eye; one node, two keys; the eye routine never sets an animation step |

All three frog animations have 38 nodes (141, 149 and 170 keys).

## 7. Sounds [H]

| Id | Slot file (bank 2) | Used by |
|---|---|---|
| 0x31 (49) | `SE020.vag` | eye launched (`*0x3CE6B0`, 0x1802D0) |
| 0x38 (56) | `SE027.vag` | Frog0 / Frog1 killed (`0x1911D0`, ids 0x18-0x1B) |
| 0x49 (73) | `SE044.vag` | Frog0 / Frog1 hit by a shot (`0x18DEC0`) |

All through `hdAsSePlay` (0x1B5C70); no other variant is used. There is no sound for a hop, for the start of
a spit or leap, or for an eye being shot down or bursting (the eye does its own hit handling and never
reaches `0x1911D0`).

## 8. Other things a port needs

- Stage start: 10 Frog2 under the pits and nothing else. The first wave attempt is at frame 300; the first
  Frog2 leap at frame 900 at the earliest, and only for a frog within about 1200 units of a player.
- Pits are the theme of the stage: Frog0 and Frog1 treat the pit edge as a wall for themselves (their move
  is undone), Frog2 treats the floor edge the same way from the other side, and eyes fly across.
- Frog2 never ends by itself. Like every stage enemy it gets state 0x13 when the boss phase starts.
- A Frog2 cannot be damaged by anything (flag `0x4`, no hit code), is not targeted by missiles (flag `0x2`)
  and gives no score. The only defense is to shoot its eyes or avoid them.
- Per-difficulty data: only the shared wave reload and chance tables and the 0.001 hit point rule (which
  changes nothing visible for the eye, since any shot already kills it).
- Doors: stage 2 has only the exit door (logic_stage_player.md). Frog0 / Frog1 are pushed by it as by a
  wall and eyes end on it.
- The enemy time scale multiplies all frog movement, timers and animation and the eye's motion and spin;
  the hit lockout and flash timers ignore it.
- Eye pool: 10 instances for up to 5 Frog1 and 10 Frog2. A reserved instance is held from the start of the
  spit (not drawn) until the eye ends.
- Player side: 25 damage from an eye, 10 from contact; one hit per 120 frames as usual.

## Not determined

- The frog model scale: no routine writes it; 1.0 is assumed from the mesh size and the pool code was not
  read for a default.
- Which of the two ways a Frog2 leap ends in the game (sine check or animation callback), and so whether a
  Frog2 loops animation 1 or animation 0 after its first leap; the two events fall within one frame of each
  other and the frog is invisible either way. The order of the animation update inside the frame
  (`0x18EB10`) was not traced.
- Whether the option attack destroys eyes, and how hit kind 8 would act on an eye (the eye's own loop treats
  every record alike).
- The exact look of effect 3 and its texture `*0x3DFE84`; only the parameters were read.
- What the jump looks like (height of the hop in animation 0, the pose of animation 1): only lengths and key
  counts were read, not the key data. Whether animation 1 shows an eye leaving a socket and which bone that
  would be; the code launches the eye from the frog's node position, not from a bone.
- What `Monster3_R` is used for (MatEffects environment map is a guess).
- The player's center height that becomes the Frog1 eye's y (P `+0x400`); 100 is assumed from the enemy
  code's own convention.
- States 2, 6, 7, 8, 9 of the callback: no stage 2 code enters them.
- The listing was read as decompiled C only; the two float registers the decompiler could not name (the hop
  yaw of Frog1 and of Frog2) are taken to be the values assigned in the ground branch, which is the only
  assignment in each routine [M].

## Proposed names

```
00181500	Enemy21_Frog0_proc	Frog0 (id 0x18) and Frog1 (id 0x19, random hop angle, spits eyes)
00180af0	Enemy23_Frog2_proc	Frog2 (id 0x1A): under the pits, leaps and spits an eye, cannot be hit
001802d0	Enemy24_Frog_Eye_proc	the eye (id 0x1B): straight shot that can be shot down
00180900	hdAsEntryFrogEyeProc	waits for the parent's animation frame 10, then creates the eye
00181e50	hdAsFrogAnimEnd	animation-end callback of the frogs
00181f70	hdAsFrogWaveSpawn	(pos) stage 2: Frog0 or Frog1
0016aee0	Enemy29_boss02_Maggot_proc	boss room only
0016a8b0	Enemy30_boss02_Egg_proc	boss room only
00117460	sin	(double)
0014de40	ModelMarkDirty	(model) sets flag 2 at +0x118 when flag 1 is set
```

---

Part of the [MiSTer Boomer Shooter Collection](../../../README.md).
This project was developed with the assistance of AI.
