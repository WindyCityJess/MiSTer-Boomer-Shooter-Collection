# Alien Syndrome (PS2): the stage 0 boss room (boss00)

How the first boss fight works, read from the decompiled listing (`data/ghidra/annotated`), the tables in
`AS.ELF` and the unpacked files. Same conventions as the other logic documents: **[H]** the code or data
shows it directly, **[M]** mechanics shown and meaning inferred, **[L]** a guess that fits; `(0x......)` is
the function a claim comes from. "dt" is `timeScale * (60.0 / *0x3DA098) * *0x3DA0A0`, about 1.0 per frame
at 60 frames per second (`timeScale` = enemy work `+0x6C90`). All speeds and timers are per 1/60 s frame.
Offsets: enemy work `EW = *0x3E0170`, node / E / stats / block B as in
[logic_enemies_stage0.md](logic_enemies_stage0.md). Nothing here was verified by running the game.

Everything in the fight is run by **one task**, `Enemy04_boss00_proc` (0x161F20), plus one short helper task
(`hdAsBoss00SuicideProc` 0x161DC0) and three tiny animation callbacks. Type-table entries 5-8 (ids 8-11)
have **no routine** (the table words are 0) [H]: ids 8, 9, 10 are task-less nodes owned by the boss task and
id 11 is only a model pool.

## What a port needs

### Numbers

| Item | Value |
|---|---|
| Boss | id 7, "Boss00", one hit sphere, radius 300, center = model position + (0, 100, 0); model drawn at y = 10; starts at (0, 0), yaw 0 (facing +z) |
| Boss hit points | 100 (max 100) at every difficulty; resistance 50 %; score 100000 |
| Damage taken, phase 1 | weapon damage * 0.5 (resistance) * 0.1; cannot die in phase 1 |
| Damage taken, phase 2 | weapon damage * 0.5; dies at 0 |
| Phase change | when all 24 ring slimes are dead **or** boss hit points <= 50 |
| Speed-up | phase 2 only matters: when hit points <= 50 the boss's own dt is multiplied by `2 - hp / 50` (1.0 at 50, 2.0 at 0): animation, turning, walking and attack timers |
| Boss walk | speed 3.0 * dt', turn 1 % of the angle difference per frame; position clamped to x -800..800, z -800..1500 |
| Contact damage | 20, from the boss and from every living helper (test distance `13.5 + 0.9 * radius`: boss 283.5, SlimeA 85.5, SlimeB 157.5, SlimeG 103.5) |
| Ring slimes (id 10, "Boss00 SlimeG", Gslime) | 24; hit points 10; radius 100; inner ring 10 at radius 450 turning +0.8 degrees per frame, outer ring 14 at radius 620 turning -0.8; centered on the world origin; 200 points |
| Walkers (id 8, "Boss00 SlimeA", Aslime) | pool of 8; hit points 3 (0.001 in difficulty 3); radius 80; speed 4, turn 1 % per frame; 200 points; phase 1 only |
| Walker spawn | first after 120 frames from the end of the boss intro, then every 120 frames + the 100-frame cast animation; every free slot is launched at once (all 8 the first time) |
| Bombs (id 9, "Boss00 SlimeB", Bslime) | 3 per throw; hit points 5; radius 160; explode 60 frames after coming to rest: radius 512, damage 50, active 60 frames; can be shot (200 points, no explosion) |
| Slam | radius 450 around bone 8, damage 50, from animation frame 31 (game frame 62) to the end of the animation (game frame 140) |
| Phase 2 attack cycle | walk, slam, walk 90, throw, walk 180, slam, walk 90, throw, ... (walk times in dt' frames) |
| Boss animation rate | 0.5 authored frames (24 per second) per game frame, times the speed-up |
| Death | on the killing hit: `EW + 0x6C98 = 1` in the same frame, every node and model released at once; no death animation or effect in the enemy code (demo 3 shows it) |
| Sounds (bank 3 slots) | 0x33 loop, 0x2F walker launch and slam wind-up, 0x2C slam impact, 0x31 bomb throw, 0x4A bomb explosion, 0x49 hit, 0x37 helper killed |
| Music | track 7 = `BGM09.wav` during the fight; `JGL07.wav` (21) for the move into the room; `JGL03.wav` (20) once the boss is defeated |

### Sequence

1. Boss phase: the stage enemies end, `BOSSST00.FBC` is loaded, the pools are built, and the one placement
   record (id 7) starts the boss task. The task creates 35 more nodes: 8 walkers (inactive, hidden), 3 bombs
   (inactive, hidden), 24 ring slimes (active and visible at once).
2. Until the boss intro demo ends (`EW + 0x6C94 == 1`) the boss model is hidden and its 120-frame timer does
   not run. The rings already turn.
3. **Phase 1** (boss state 0, standing still at the origin, idle pose): every 120 frames the cast animation
   (state 1) launches all free walkers from bone 26; they fly out in 8 fixed directions, land, hatch and walk
   at the nearest player. Boss damage is 5 % of weapon damage. The rings shield it (shots hit the nearest
   sphere).
4. When all 24 ring slimes are dead or the boss is at 50 hit points or less: state 7 (animation 2, 80 game
   frames), and the helper task kills every living walker and ring slime, one per 2 frames, without score.
5. **Phase 2** (state 4 walk with animation 6; state 0xC turn; state 8 slam with animation 4; state 9 throw
   with animation 5): the cycle in the table above. The boss gets redder and faster as it loses hit points.
6. Killing hit: 100000 points to that player, `+0x6C98 = 1`, everything removed, task ends.
   `hdAsGameUpdate` (0x144A90) reacts on its next pass: players frozen, demo 3, music track 20.

## 1. Room set-up

### Tables [H]

- Placement table `0x2D3E50[0]` = `0x3A1470`: one record, id 7, position (0, 0, 0), rotation 0, words 8-10 =
  1.0; then the end marker 0x3C. The boss routine never reads the record: the boss stands where its model
  object starts, at the origin [M] (0x161F20).
- Model pool table `0x2D3E10[0]` = `0x3A1260` (16-byte records `{id, count, 0, 0}`, in model order; the next
  stage's table starts right after the fifth record):

| Model index | Id | Instances | Model (container order of `BOSSST00.FBC`) | Used as |
|---|---|---|---|---|
| 0 | 7 | 1 | `boss00.fbc`: `boss00.dff`, `boss00_00..07.anm`, `boss00.dma` | the boss |
| 1 | 8 | 8 | `Aslime.fbc`: `Aslime.dff`, 3 animations | walker |
| 2 | 9 | 3 | `Bslime.fbc`: `Bslime.dff`, 1 animation | bomb |
| 3 | 10 (0xA) | 24 | `Gslime.fbc`: `Gslime.dff`, 3 animations, `Gslime.dma` | ring slime |
| 4 | 11 (0xB) | 8 | `Tslime.fbc`: `Tslime.dff`, `Tslime.anm`, `Tslime.dma` | the flying blob that turns into a walker |

Container order (fbc_list.py on `data/AS/DATA/AS/ENM/BOSSST00.FBC`): slot 0 `boss00Tex.rp2`, 1 `boss00.fbc`,
2 `Aslime.fbc`, 3 `Bslime.fbc`, 4 `Gslime.fbc`, 5 `Tslime.fbc`; inside each: slot 0 `Model.fbc`, 1 `Anm.fbc`,
3 `Dma.fbc` (slot 2 is empty) [H]. Model handles follow container order as for the stage set (0x193210).

- Type table `0x3A26E0`: index 4 = `boss00 proc` 0x161F20; indexes 5-8 are all zero [H]. Nothing may create
  ids 8-11 through `0x191960`.
- While game flag `0x1000` (boss fight) is set, `hdAsEnemyCtlProc` skips the wave spawner's stage call and
  the Pink Slime pool logic [H] (0x191BA0, see logic_enemies_stage0.md). The on-screen flag and the
  nearest-first sort still run, so helpers can only be shot while on screen.

### Templates and stats [H]

Template = 0x8C bytes copied to node `+0x14` (only id and radius nonzero); stats = 0x38 bytes copied to node
`+0x64`.

| Kind | Template / stats | Name | Radius | Hit points | Max (`+0x80`) | Speed | Resistance % (`+0x90`) | Score | Stats word `+0x10` |
|---|---|---|---|---|---|---|---|---|---|
| Boss, id 7 | `0x2D3FA0` / `0x2D3EC0` | "Boss00" | 300 | 100 | 100 | 3.0 | 50 | 100000 | 0x14 |
| Walker, id 8 | `0x2D402C` / `0x2D3EF8` | "Boss00 SlimeA" | 80 | 3 | 100 | 4.0 | 10 | 200 | 3 |
| Bomb, id 9 | `0x2D40B8` / `0x2D3F30` | "Boss00 SlimeB" | 160 | 5 | 100 | 1.0 (unused) | 10 | 200 | 3 |
| Ring, id 10 | `0x2D4144` / `0x2D3F68` | "Boss00 SlimeG" | 100 | 10 | 100 | 1.0 (unused) | 10 | 200 | 5 |

Resistance: the damage applied is `damage - damage / 100 * resistance` (0x18DA30, 0x18DCC0, 0x18DEC0), so
helpers take 90 % and the boss 50 % [H]. Stats word `+0x10` (node `+0x74`) is not read by this code.
All node flags (`+0x10`) are 0 and never changed: every node is an obstacle, a missile target and hittable
[H] (0x191720 clears the node; the boss routine never writes the flags). There are no flag-4 / flag-8
windows; what protects the boss is the 0.1 factor of phase 1 and the ring.

Difficulty [H]: nothing in these tables varies. `0x18CEB0` (hit points 0.001 in difficulty 3) is called only
when a walker is launched. The boss (100), the ring slimes (10) and the bombs (5) keep their hit points in
every difficulty.

### What the task builds at start (0x161F20) [H]

The task keeps an array of 36 "parts" of 0xBC bytes on its stack: part 0 the boss, 1-8 walkers, 9-11 bombs,
12-35 ring slimes. Each part holds pointers to node, E, stats, pool entry and model, and a block B at
`+0x20` (color 255, 255, 255, 255; size factor 1.0, the boss 1.5).

- Boss: template and stats copied, pool id 7, model shown then hidden again (`0x14D250`) until the intro is
  over, animation 0, callback `0x1653F0`, delta-morph layer switched on and looping (`0x18D570`).
- 8 walkers: node (`0x191720`), state 0x12, pool id 8, model hidden, callback `0x165390`. Each also takes one
  id 11 model (Tslime), delta-morph layer on, mode "once" (`0x14C7C0(model, 0x10, 0, 0)`), hidden, morph
  speed 0.
- 3 bombs: node, hit points 0, state 3, pool id 9, model hidden.
- 24 ring slimes: node, pool id 10, visible, state 0; animation 1 for ring index 0-9 and animation 0 for
  10-23 (the two files are the same length); callback `0x1653C0`.
- Two hit descriptions: contact = damage 20.0; attacks (slam and bomb) = damage 50.0. An animation event
  record for the boss (`type 0`, done flag, frame). Timer = 120. Attack toggle = 0.
- `SePlayEx` of sound record `0x2D3E70` (id 0x33) at once; the handle is kept for the whole fight.

## 2. The boss

### Each frame (0x161F20) [H unless noted]

1. Node state 0x13 (told to end): stop the loop sound, unlink all 36 nodes, return all models, end.
2. Loop sound volume: `0xAFF` when the game is not paused and dt > 0, else 0.
3. If paused (`0x18CE40`): only steps 9-11.
4. dt' = dt when hit points > max / 2, else `dt * (2 - hp / (max / 2))`. The body and morph animation steps
   are both `0.5 * dt'` (`0x14C0D0`, layers 0 and 2).
5. If `EW + 0x6C94 == 1`: the boss model is made visible (`0x14D2E0`).
6. Hits, by state:
   - states 0xC, 9, 8, 4 (phase 2): `hdAsEnemyTakeHitsPart(node, node, B)` (0x18DA30): per-player lockout,
     `hp -= damage * 0.5`, hit effect (`0x18FB80`, size 1.5), combo + 1, combo time + 30, sound 0x49. Return 1
     = hit: flash 3 times (`0x18E730(1.0, model, flash, 3)`: 5 toggles, interval 2 frames). Return 2 = dead:
     score 100000 to the player of that hit, kill count + 1, then `EW + 0x6C98 = 1`, `EW + 0x6C9C = 0`, and
     the clean-up of step 1 in the same frame.
   - states 7, 1, 0 (phase 1 and the change): `hp -= hdAsEnemySumHits(node, B) * 0.1` (0x18DCC0: the same
     lockout, hit effect, resistance and combo, combo time + 5, no sound, no flash). There is no death test
     here.
7. The target is dropped when dead or frozen (`0x18EC20`).
8. State machine (below), then: model rotation = E rotation; E position = model position + (0, 100, 0).
9. All helpers are updated (section 3), then `hdAsEnemyBodyHitPlayers(node, contact description)` for all 36
   nodes (it does nothing for a node with hit points <= 0).
10. `EW + 0x6CA0` = max hit points, `EW + 0x6C9C` = hit points (read by the UI gauge, 0x1A8CC0);
    `EW + 0x6CA4` = model position + (0, 256, 0), the camera's boss point.
11. Lockout timers and flash with the unscaled dt; color: white (255) during the "off" half of a hit flash,
    otherwise (255, g, g, 255) with `g = (0.4 * hp / max + 0.6) * 255` (0x18CE60) - the boss turns red as it
    weakens; model y forced to 10; draw; blob shadow of radius 450 (`1.5 * radius`). Helpers: draw, shadow
    `1.5 * radius` when visible and alive. All 36 hit lists are freed.

### States [H]

| State | Animation | What happens | Ends |
|---|---|---|---|
| 0 idle (phase 1) | 0 (one-frame pose) | stands; timer -= dt' only after the intro; at 0, if any walker slot is in state 0x12: timer = 120, state 1 | all 24 ring slimes at hit points <= 0, or boss hit points <= max / 2: state 7 |
| 1 cast | 1, blended, 50 frames = 100 game frames | at animation frame 25 (game frame 50): launch walkers | animation end: state 0, animation 0 |
| 7 change | 2 with blend time 3.0, 40 frames = 80 game frames | `hdAsBoss00SuicideProc` is started; nothing else | animation end: state 4, animation 6 |
| 4 walk | 6, 22 frames = 44 game frames, looping | loop sound restarted if stopped; no target: take the nearest player; else turn `0.01 * dt'` of the angle difference, move forward `3.0 * dt'`, clamp x to -800..800 and z to -800..1500; timer -= dt' | timer <= 0: pick an attack (below) |
| 0xC turn | 6 keeps playing | yaw += `0.1 * dt'` of the difference to the remembered player position | when the difference is under 1 degree [M: the comparison helper was not opened]: the chosen attack starts |
| 8 slam | 4, 70 frames = 140 game frames | sound 0x2F at the start; at frame 31 the impact; then damage every frame | animation end: state 4, animation 6 |
| 9 throw | 5, 55 frames = 110 game frames | at frame 20 (game frame 40) three bombs | animation end: state 4, animation 6 |
| 3, 0x12 | - | handled (callback 3 -> 0x12; 0x12 sets `+0x6C98`) but nothing sets state 3 for the boss | - |

Game-frame counts are at dt' = dt; below half hit points they shrink by the speed-up factor.

Attack choice in state 4 when the timer reaches 0 [H]:

- toggle 0: timer = 90, target = nearest player (`hdAsEnemyNearestPlayer`); if there is one, remember its
  position, next attack = slam, state 0xC, toggle = 1, loop sound stopped.
- toggle 1: timer = 180, target = a random living active player (`0x18D620`); if there is one, next attack =
  throw, state 0xC, toggle = 0, loop sound stopped.
- With no player found the timer is still reloaded and the boss keeps walking.

The timer does not run during the turn or the attack, and its value on entering phase 2 is whatever phase 1
left (0-120). So: first slam up to 120 frames after the change, then throw after 90 walking frames, then
slam after 180, and so on. Far or near makes no difference: there is no distance test anywhere; the boss
just walks at its target.

Callback `0x1653F0` (called each time the body animation reaches its end, also for looping ones [M]; 0x14F380):
state 3 -> 0x12; 9 or 8 -> 4 with animation 6; 1 -> 0 with animation 0; 7 -> 4 with animation 6 [H].

### Slam (state 8) [H]

At animation frame 31 (`0x18EB60`, once):

- `CameraShake(1.5, 0, 30.0, 1.0, camera, 0)`, pad vibration `0x18CD60(10.0, 1.0, 0x7F, 0, 0)`, sound 0x2C.
- Center = position of skeleton node 8 (`0x14D200(model, 8)`, matrix row at `+0x30`); radius = 450.
- Effects at the center: burst kind 3 through `0x142990`, effect kind 0xC, and a ring burst (kind 6,
  `VfxRingBurst`, 320 to 450) in the colors (96, 80, 80, 160) and (255, 255, 255, 64).

After that, **every frame until the animation ends**: `hdAsPlayersHitBySphereNoTimer(450, center, attack
description)`: each active living player without P flag `0x200` whose center is nearer than 450 gets a
50-damage record; the invulnerability timer is not tested on this side (the player routine still takes one
record per frame and then is invulnerable, see logic_stage_player.md).

### Bomb throw (state 9) [H]

At animation frame 20: sound 0x31; origin = skeleton node 26 (0x1A). For bomb k = 0, 1, 2:

- timer = 60; three spin rates = random -16..16 degrees per frame; state 0; hit points = 5.0;
- model position = origin; velocity = (0, 0, 1) turned by `boss yaw + (k - 1) * 65` degrees, each component
  multiplied by its own random 14..18 (so 14 to 18 units per frame, level);
- alpha 255, model shown, trail effect kind 0xC in the color of id 9 with half alpha.

A throw re-uses the three bombs whatever they are doing.

## 3. Helpers

### Walker: SlimeA (id 8) with its Tslime blob (id 11)

Launch (boss state 1, frame 25) [H]: for each slot i = 0..7 that is in state 0x12 **and** whose four effect
handles (B `+0x48..+0x54`) are free: state 0xC, hit points 3.0 then `0x18CEB0`, walker model position =
skeleton node 26 of the boss, velocity = normalize(0, 1, 1) turned by yaw `22.5 + 45 * i` with each component
times its own random 14..18, yaw stored, alpha 255; the slot's Tslime model is shown with its morph reset to
time 0 and speed 0. If at least one was launched: sound 0x2F and effect kind 3 at the origin (boss color,
half alpha). The walker's own model stays hidden; the Tslime model is copied to the walker's position and
rotation every frame.

Per frame, with the plain dt (not the boss's dt') [H]:

| State | Behavior |
|---|---|
| 0x12 | inactive |
| 0xC flying | Tslime size wobble; position += velocity * dt; velocity y -= 0.5 * dt; at y <= 0: y = 0, splat effect (`0x1417A0`, size 256..384), velocity * (0.25, -0.25, 0.25); when |velocity y| < 0.5 after a bounce [M]: state 0xD, Tslime morph speed 0.5, Tslime scale 1. No wall test in flight. |
| 0xD hatching | when the Tslime morph time reaches 90 % of its length (about 29 game frames): state 0, walker animation 0 looping at 0.5, walker model shown, Tslime hidden |
| 0 walking | no target: take the nearest player; else turn `0.01 * dt` of the difference, position += forward * 4.0 * dt; center y = 100; wall push as a sphere of `1.2 * radius` (`0x18D020`); `hdAsEnemyApplyHits`: on a kill state 0x11 and animation 2 |
| 0x11 | alpha -= 8 * dt; at 0: state 0x12, model hidden, effects stopped |
| 3 | burn fade only; the callback `0x165390` turns 3 into 0x11 (not reached for walkers) |

Size wobble `0x18E2D0(1.0, 0.1, 0.25 * dt)` every frame; animation step 0.5 * dt. Not pushed apart from
other enemies (`0x18D080` is not called). A walker in flight or hatching already has hit points 3, so shots
stop on it, but the records are thrown away. Walkers are only launched in phase 1 (state 0 leads to state
1); none appear in phase 2.

Before its first launch a walker node sits at (0, 100, 0) with hit points 3 and radius 80, inside the boss
sphere; it can take shots (ignored) and it does the contact test there [M: follows from the code, effect in
play not checked].

### Ring slime: SlimeG (id 10)

Two angles: `a1 += 0.8 * dt`, `a2 -= 0.8 * dt` (degrees, wrapped) [H]. For ring index j:

- j < 10: angle = `36 * j + a1`, radius 450, model yaw = angle + 90;
- j >= 10: angle = `25.714285 * j + a2`, radius 620, model yaw = angle - 90;
- position = (0, 0, radius) turned by the angle about y, **around the world origin** (not the boss, which
  stands at the origin for all of phase 1); sphere center y = 164, model y = 0.

`hdAsEnemyApplyHits` in state 0: on a kill state 3 with animation 2 (32 frames = 64 game frames); callback
`0x1653C0` at its end: state 0x11; fade 8 per frame; state 0x12 hidden. They never attack; contact damage
20 while alive. They are never respawned.

### Bomb: SlimeB (id 9)

| State | Behavior [H] |
|---|---|
| 3 | idle (hit points 0, hidden) |
| 0 flying | position += velocity * dt; rotation += spin * dt; velocity y -= 0.5 * dt; wall test (`hdAsStageLineHitWalls`) from the old position to the new one plus `radius` along the velocity: on a hit, position = hit point + normal * radius and the velocity is reflected (`Vec3Reflect`, speed kept [M: the three components are rescaled one after another with the changing length]); at y <= 100: y = 100, velocity * (0.5, -0.3, 0.5), spin * 0.5; when |velocity y| < 0.5 [M]: timer = 60, spin 0, state 1 |
| 1 armed | timer -= dt; at 0: `CameraShake(1.0, 0, 40.0, 1.0)`, vibration `(40.0, 1.0, 0x7F)`, sound 0x4A, state 8, hit points 0, model hidden, model y = 256, effects kinds 5, 3 and 7 (purple, (255, 64, 255)), timer = 60 |
| 8 exploding | every frame `hdAsPlayersHitBySphereNoTimer(512, model position, attack description)` (50 damage); timer -= dt; at 0: state 3 |
| 0x11 | shot down: alpha -= 8 * dt, then state 0x12, hidden |

In states 0 and 1 `hdAsEnemyApplyHits` runs: 5 hit points, 200 points, and a bomb that is shot down does
not explode. Size wobble `0x18E2D0(1.0, 0.25, 0.25 * dt)`. The sphere center is the model position (no
+100). Contact damage 20 while it has hit points.

### Kills, score, colors

- `hdAsEnemyApplyHits` (0x18DEC0) as for the stage slimes: 200 points, death effect `0x18F630`, kill sound
  0x37 for ids 8, 9, 10 (`0x1911D0`), kill count, combo [H].
- Colors (`0x191290`) [H]: id 7 and id 10 (255, 16, 0, 255); id 8 (255, 32, 128, 255); id 9 (255, 0, 0, 255).

### hdAsBoss00SuicideProc (0x161DC0) [H]

Started once at the phase change with the boss node as its argument. Every 2 frames (first pass at once) it
walks the enemy list from the head (nearest to the players first) and gives the **first** node with id 8 or
10 and hit points > 0 a hit record of kind 8. Kind 8 in `hdAsEnemyApplyHits` kills at once with the death
effect and sound and without score, kill count or combo. It ends when no such node is left (or the boss node
reaches state 0x12). So the remaining ring and walkers pop one by one, about 30 per second. A walker still
in flight does not process hits and holds the queue until it has hatched [M].

## 4. Start and end of the fight

- `EW + 0x6C94` is set by the end of the boss intro demo (`hdAsEnemySetBossDemoDone` 0x18D140, see
  logic_stage_player_2.md). Before that: the boss model is hidden, the cast timer is frozen; the ring slimes
  are already there and turning [H]. There is no invulnerability flag; players cannot act during the demo.
- `hdAsGameUpdate` (0x144A90) [H]: after the demo's fade it sets the camera's boss limits (1800 / 5000,
  `0x18BE90`), game flag `0x1000`, unfreezes and shows the players, and switches the music (`0x15CF50`).
- Camera: with `+0x6C94` set the boss point `EW + 0x6CA4` = boss position with y = 266 is one of the
  camera's subjects [H].
- End [H]: the killing hit sets `EW + 0x6C98 = 1` in the same frame; the delay is zero. The same frame the
  task unlinks all nodes and exits, so the boss and every helper vanish. On its next pass `hdAsGameUpdate`
  (flag `0x1000` set, `0x10` clear, `+0x6C98` nonzero) clears shots, hides and freezes the players, starts
  demo 3, switches the music and sets flag `0x10`.

## 5. Delta-morph (.dma) files

What the code does [H]:

- `0x18D570(model)` = `0x14DE60` (flag `0x10` at model `+0x88`, speed 0.5) + `0x14C9A0(0, model, 0)` (bind
  morph animation 0 of the model's set to every atomic, time 0, and sum its length) + `0x14CBC0` +
  `0x14C7C0(model, 0, 0, 0)` (loop). In this fight it is called for the **boss** and for the 8 **Tslime**
  models only. The ring slime model is never given this call, so `Gslime.dma` (and the morph target in
  `Gslime.dff`) is not played [H for the missing call; M that nothing else enables it].
- Boss: morph speed `0.5 * dt'` every frame, looping forever: a steady pulse of one morph target, 0 -> 1 -> 0
  over 1.333 s of animation time = 64 game frames (32 at 1 hit point).
- Tslime: mode once; speed 0 while flying, 0.5 after landing; one target 0 -> 1 over 0.667 s = 32 game
  frames, cut at 90 %. The morph is the blob rising into the walker shape [M].

File layout (from the bytes; all three files) [H for the values, M for the field names, which follow
RenderWare's RpDMorph animation stream]:

```
chunk 0x1E DeltaMorphAnim { chunk 0x01 Struct {
  u32 0x100          version
  u32 0              interpolator / flags
  u32 numTargets     1
  u32 numFrames      total over all targets (2, 2, 1)
  per target: u32 frameCount, then frameCount * { f32 startValue, f32 endValue, f32 duration,
                                                  f32 1 / duration, u32 nextFrame }
} }
```

| File | Frames |
|---|---|
| `boss00.dma` | {0 -> 1, 0.6667 s, next 1}, {1 -> 0, 0.6667 s, next 0} |
| `Gslime.dma` | {0 -> 1, 0.3333 s, next 1}, {1 -> 0, 0.3333 s, next 0} |
| `Tslime.dma` | {0 -> 1, 0.6667 s, next 0} |

The morph targets themselves are in the `DMorphPLG` chunk of each geometry (`boss00.dff` 18069 bytes,
`Tslime.dff` 5041, `Gslime.dff` 1758; not decoded here). `boss00.dff` is skinned and morphed at once;
`Tslime.dff` and `Bslime.dff` are rigid (no skin).

For a port: the boss pulse is cosmetic and can be skipped or replaced by a slow scale pulse. The Tslime
morph is the only visible "hatch" animation; without RpDMorph, show the Tslime base shape for 29 frames after
landing (optionally scaling it) and then swap to the walker. Gameplay does not depend on either, except the
29-frame hatch time.

## 6. Sounds and music

Sound records are `{id, volume 0xAFF, pitch 0x1000}` played with `SePlayEx` through `0x18CF90` [H]. Ids are
slot numbers of `SE_BANK3.FBC`, loaded for boss rooms by `hdAsSeBankLoad(2, 1)` (0x15CE00, called at the
room transition; logic_stage_player.md calls this "music 2").

| Record | Id | Bank 3 file | Use |
|---|---|---|---|
| `0x2D3E70` | 0x33 (51) | `SE022.vag` | started when the task starts and again whenever the boss walks (state 4); stopped when an attack is chosen and at death; muted while paused |
| `0x2D3E7C` | 0x2F (47) | `SE018.vag` | walkers launched |
| `0x2D3E88` | 0x2F (47) | `SE018.vag` | slam animation starts |
| `0x2D3E94` | 0x2C (44) | `SE015.vag` | slam impact |
| `0x2D3EA0` | 0x31 (49) | `SE020.vag` | bombs thrown |
| `0x2D3EAC` | 0x4A (74) | `SE045.vag` | bomb explodes |
| `hdAsSePlay(0x49)` | 0x49 (73) | `SE044.vag` | a shot hits (boss in phase 2, any helper) |
| `0x1911D0` | 0x37 (55) | `SE026.vag` | walker, bomb or ring slime killed |

Slot -> file of `SE_BANK3.FBC` [H] (fbc_list.py): 0-3 `VO01`-`VO04`; 6-19 `VO07`-`VO20`; 29 `VO30`; 31-43
`SE001`-`SE013`; 44-66 `SE015`-`SE037`; 68-75 `SE039`-`SE046`; slots 4, 5, 20-28, 30 and 67 are empty.

Music (`0x15CF50`, called by `hdAsGameUpdate` and `hdAsCtlProc`; track table of 0x4C-byte records at
`0x3A0820`) [H]:

| Situation | Track index | File |
|---|---|---|
| stage (no flag) | stage + 1 = 1 | `BGM02.wav` |
| boss phase before the fight (`0x8000`, not `0x1000`) | 0x15 | `JGL07.wav` |
| boss fight (`0x1000`, `+0x6C98` clear) | stage + 7 = 7 | `BGM09.wav` |
| boss defeated (`+0x6C98` set) | 0x14 | `JGL03.wav` |

Tracks 7-13 are `BGM09, 08, 09, 08, 09, 08, 10` for stages 0-6.

## 7. Other things a port needs

- Effects, by `VfxCreate` kind: 3 (burst: walker launch, slam, bomb explosion), 0xC (streak: bomb trail,
  slam), 6 (ring burst: slam), 5 and 7 (bomb explosion), `0x1417A0` (floor splat: walker landing), plus the
  shared hit and death effects (`0x18FB80`, `0x18F630`).
- Camera shake: slam `(1.5, 0, 30, 1.0)`, bomb explosion `(1.0, 0, 40, 1.0)` (`CameraShake` 0x148C00:
  strength, word, duration [M], word). Pad vibration with the same events.
- Hit flash of the boss: 5 toggles at 2-frame intervals; helpers flash as the stage slimes do.
- Animations (24-per-second frames; rwchar.py):

| File | Frames | Used for |
|---|---|---|
| `boss00_00.anm` | 1 | idle pose, phase 1 |
| `boss00_01.anm` | 50 | cast (event at 25) |
| `boss00_02.anm` | 40 | phase change |
| `boss00_03.anm` | 40 | not used by the boss task |
| `boss00_04.anm` | 70 | slam (event at 31) |
| `boss00_05.anm` | 55 | throw (event at 20) |
| `boss00_06.anm` | 22 | walk loop |
| `boss00_07.anm` | 70 | not used by the boss task (the demos have their own files [L]) |
| `Aslime_00.anm` (slots 0 and 2, same file twice) | 40 | walk (0), death fade (2) |
| `Aslime_01.anm` | 95 | not used |
| `Gslime_00.anm`, `Gslime_01.anm` | 16 | ring idle (0 for the outer ring, 1 for the inner) |
| `Gslime_02.anm` | 32 | ring slime death |
| `Bslime_00.anm`, `Tslime.anm` | 1, 16 | set as animation 0 by `0x18D5C0` |

- Models (rwchar.py): `boss00.dff` 1710 vertices, 2512 triangles, 36 bones, bounds x, z +-323, y 2..871;
  attack origins are skeleton nodes 8 (slam) and 26 (launch, throw), indexes into the node matrix array.
  `Aslime.dff` and `Gslime.dff` are the stage slime mesh (208 vertices, 304 triangles) with 24 and 9 bones.
- Time: nothing in the boss code touches the stage timer. The boss room time bonus (60, 45, 30, 45 s by
  difficulty, table `0x3A6380`) and the result screen's 300 points per second left are described in
  logic_stage_player_2.md.
- The players start at (-150, 1000) (player 1 at +135 x), 1000 units in front of the boss and outside the
  outer ring (620 + 100).
- Room: `BSTAGE00.FBC` has only `MapModel.fbc`: `as_map00B.rp2` (5 sections, 3 textures), `as_map00Bcoli.rp2`
  (48 triangles) and `as_map00Bcoli2.rp2` (6 triangles).

## Not determined

- Whether the comparison helper `0x1002B0` is "less than" in the three places it is used (turn finished at
  under 1 degree, bounce finished at |vy| under 0.5); assumed from context.
- World positions of skeleton nodes 8 and 26 (they come from the animation; `0x14D200` returns the node's
  matrix).
- Whether sound 0x33 loops by itself (its VAG loop flag) and how it sounds during phase 1, when it is started
  but the boss stands still.
- The `DMorphPLG` geometry chunk layout and the look of the effects (only parameters were read).
- Why animations 3 and 7 of the boss and `Aslime_01.anm` exist; no code in the boss task uses them. The demo
  code was not searched.
- Whether a never-launched walker node at the boss center changes anything visible in play.
- Stats word `+0x10` (0x14, 3, 3, 5).

## Proposed names

```
00161f20	Enemy04_boss00_proc	whole fight: boss + 8 SlimeA + 3 SlimeB + 24 SlimeG + 8 Tslime models
00161dc0	hdAsBoss00SuicideProc	kills ids 8 and 10 one per 2 frames with hit kind 8
001653f0	hdAsBoss00AnimEnd	boss: 9/8/7 -> 4 (anim 6), 1 -> 0 (anim 0), 3 -> 0x12
00165390	hdAsBoss00SlimeAAnimEnd	state 3 -> 0x11
001653c0	hdAsBoss00SlimeGAnimEnd	state 3 -> 0x11
0018d570	hdAsEnemyMorphOn	(model) delta-morph layer on, animation 0, loop
0018d5c0	hdAsEnemyModelShow	(model) add to the world, animation 0, loop
0018d620	hdAsEnemyRandomPlayer	random active living player or 0
0018cf90	SePlayRecord	({id, volume, pitch}) -> voice or -1
0018cf40	SeLoopRestart	(handle*, record) start if the handle is -1
0018cd60	hdAsPadVibrate	(time, strength, ...) both pads
0018ce60	hdAsBossTint	(hp, max, out rgba) red tint by hit points
0018e730	hdAsEnemyFlashStart	(interval, model, flash, count)
0018e5d0	hdAsEnemyFlashIdle	flash not in its "off" half
0014d200	ModelNodeMatrix	(model, index) 0x40-byte matrix of skeleton node
0014d250	ModelHide	remove the atomics from the world
0014d2e0	ModelShow	(model, camera object) add the atomics to the world
0014de60	ModelMorphEnable	flag 0x10, speed 0.5
0014c9a0	ModelMorphSetAnim	(time, model, index)
0014c7c0	ModelMorphSetMode	(model, 0 loop / 0x10 once, callback, arg)
0014c220	ModelGetAnimLength	(model, layer, index) in 24-per-second frames
0015cf50	hdAsMusicSelect	stage + 1 / 0x15 / stage + 7 / 0x14
0015d110	hdAsMusicPlay	(track, slot, wait)
```

---

Part of the [MiSTer Boomer Shooter Collection](../../../README.md).
This project was developed with the assistance of AI.
