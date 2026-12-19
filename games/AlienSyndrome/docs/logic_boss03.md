# Alien Syndrome (PS2): the stage 3 boss room (boss03)

How the fourth boss fight works, read from the decompiled listing (`data/ghidra/annotated`), the tables in
`AS.ELF` and the unpacked files. Same conventions as [logic_boss00.md](logic_boss00.md),
[logic_boss01.md](logic_boss01.md) and [logic_boss02.md](logic_boss02.md), which describe everything shared
(enemy ids, placement and pool tables, parts / nodes / block B, the three hit functions,
`EW + 0x6C94 / 0x6C98 / 0x6C9C / 0x6CA0 / 0x6CA4`, sound ids = slots of `SE_BANK3.FBC`): **[H]** the code or
data shows it directly, **[M]** mechanics shown and meaning inferred, **[L]** a guess that fits; `(0x......)`
is the function a claim comes from. "dt" is about 1.0 per 1/60 s frame (times the enemy time scale). All
speeds and timers are per 1/60 s frame; animation frames are on the 24-per-second timeline of the files.
Everything marked [H] was read in the listing or dumped from the ELF / files. Where the listing dropped call
arguments (animation indexes, the node of the shell, the phase flag, the attack timers) they were read from
the raw MIPS code of 0x1717A0 with a small disassembler; those are marked "MIPS". Positions of skeleton nodes
were computed from the `.anm` files with `rwchar.py`'s posing code and multiplied by the model scale 35.
Nothing here was verified by running the game.

The boss is a long-bodied machine ("Boss03"; its stats block is still named "Boss02") run by **one task**,
`Enemy36_hdAsBoss03Proc` (0x1717A0). It has one hit sphere, a shell model that is shed at 60 % hit points,
and seven task-less contact spheres along its body. At start it creates four helper tasks that live for the
whole fight: two `HdAsBoss03SMGProc` (0x170E70), one `HdAsBoss03SparkBombProc` (0x16F3C0) and one
`HdAsBoss03WideLaserProc` (0x16DB10). A fourth attack, six homing beams, is run inside the boss task. There
are no helper enemies: nothing in this room can be shot except the boss.

## What a port needs

### Numbers

| Item | Value |
|---|---|
| Boss | id 0x27, one hit sphere of radius 300 at (model x, 100, model z); model drawn at y = 0 with scale 35; faces +z (yaw 0), toward the players |
| Hit points | 100 (max 100), all difficulties; resistance 80 %: takes weapon damage * 0.2 (500 weapon damage in all); score 400000 |
| Phases | phase 1 (shell on) until hit points < 60, tested only while idle; then a 60-frame change (no damage taken, shell hidden, 31 explosions over 124 frames); phase 2 until 0 |
| Movement | figure eight, never stops for walls: x = 1700 * sin(a), z = -250 + 250 * sin(2a); `a += w * dt`; w rises by 0.0001 per frame to 0.0075 (phase 1) or 0.01 (phase 2) and falls by 0.0001 per frame to 0 during the wide laser, the homing beams and the phase change |
| Lap time | 838 frames at w = 0.0075, 628 at 0.01; top sideways speed 12.75 / 17 units per frame at the center |
| Yaw | eased back to 0 by 2.5 % of the difference per frame while idle; only the firing wide laser turns the boss (1.25 % per frame toward its target) |
| Contact damage | 20: body sphere (test distance 283.5) and 7 spheres along head and tail at y = 100 (radius 64: 71.1; radius 128: 128.7) |
| SMG (phase 1) | 2 guns (skeleton nodes 3 and 4), each 8 shots at 8-frame intervals in a 60-frame burst; bolt 256 long, speed 48, life 60 frames, direction = boss forward +-3 degrees, height 135; damage 20; hit distance 40.5 from the segment |
| Wide laser (both phases) | charge 120 frames (phase 1) or 60 (phase 2), fires 120, fades 60; from (0, 64, 380) in front of the boss, 3000 long; damage 100; hit distance from the center line `40.5 + 307.2 * width`, width 1.0 (+-0.1 flicker) while firing, falling to 0 during the fade; walls do not shorten the damage line |
| Homing beams (phase 2) | 3 volleys of 2 at game frames 74, 134, 194 of a 260-frame animation; start speed 20, slowing by 0.25 per frame to 2, then gaining 2 per frame without limit; steering 0.045; life 240 frames; damage 50; hit distance 72.5 from the frame's path segment |
| Spark bomb (phase 2) | charges on node 0x25 for 104 frames, then flies level (about y = 266) at speed 24 falling by 0.4 per frame to 5, steering 0.04 at the nearest player, for 240 frames or until it touches a player (distance 259.5 from the center, damage 50); then a blast for 120 frames: damage 50, distance `67.5 + 0.4 * size`, size 1024 shrinking to 0 (477 to 67.5) |
| Attack order, phase 1 | idle 180, SMG 60, idle 120, wide laser 300, idle 360, SMG, ... (840-frame cycle) |
| Attack order, phase 2 | idle (what phase 1 left on the timer), beams 260, idle 240, spark bomb 140, idle 240, wide laser 240, idle 240, beams, ... (1360-frame cycle) |
| Boss gauge | max `EW + 0x6CA0` = 100; current `EW + 0x6C9C` = hit points |
| Death | hit points <= 0: 400000 points, `EW + 0x6C98 = 1` in the same frame, everything released at once |
| Sounds (bank 3 slots) | 0x4B SMG shot, 0x23 beam volley and laser charge, 0x29 laser fired and bomb blast, 0x3C laser loop, 0x2E bomb charge and blast, 0x2B bomb released, 0x2C shell explosions, 0x49 hit |
| Music | track 10 = `BGM08.wav` during the fight (stage + 7); `JGL07.wav` before, `JGL03.wav` after, as in boss00 |

### Sequence

1. Boss phase as in boss00: `BOSSST03.FBC` is loaded, the pools are built, the one placement record (id 0x27)
   starts the boss task. The task does nothing until the intro demo has set `EW + 0x6C94`; then it creates
   its parts and the four helper tasks.
2. **Phase 1.** The boss sweeps the far side of the room in a figure eight, head toward the players (who
   start at (-150, 1000)). After 180 frames both SMGs rake straight ahead for 60 frames while it keeps
   moving; 120 frames later it slows to a stop, charges for 120 frames and fires the wide laser for 120
   frames, turning slowly after the player who was nearest when it fired; 360 idle frames later the SMGs
   again, and so on. Shots on the body sphere make the shell flash.
3. Hit points under 60 while idle: change animation (60 frames, no damage taken), the shell model disappears,
   explosions for 124 frames.
4. **Phase 2.** Faster sweep (w up to 0.01). The attacks are now, in turn: six homing beams from the nodes on
   top of the head (the boss stops), the spark bomb (the boss keeps moving), the wide laser with a 60-frame
   charge (the boss stops), with 240 idle frames after each.
5. Hit points at 0: score, `+0x6C98 = 1`, the task and its helpers end. `hdAsGameUpdate` then runs demo 3 as
   for boss00.

## 1. Room set-up

### Tables [H]

- Placement table `0x2D3E50[3]` = `0x3A16D0`: one record, then the end marker 0x3C:

| Record | Id | Position | Rotation | Words 8-10 | Starts |
|---|---|---|---|---|---|
| `0x3A16D0` | 0x27 | (0, 0, 0) | 0, 0, 0 | 1.0, 1.0, 1.0 | `Enemy36_hdAsBoss03Proc` |

  The routine never reads the record: it writes the model position itself every frame (x = 0, z = -250 at
  the start) (0x1717A0).
- Model pool table `0x2D3E10[3]` = `0x3A13C0` (16-byte records `{id, count, 0, 0}`, in model order; stage
  4's table follows at `0x3A13E0`):

| Model index | Id | Instances | Model (container order of `BOSSST03.FBC`) | Used as |
|---|---|---|---|---|
| 0 | 0x27 | 1 | `boss03A.fbc`: `boss03A.dff` (skinned, 63 bones), `boss03A_00..06.anm` | the boss |
| 1 | 0x28 | 1 | `boss03B.fbc`: `boss03B.dff` (rigid, 1 node, texture `Boss4(shell)_Texture`), `boss03B_00.anm` | the shell, drawn with the matrix of boss node 1 until phase 2 |

Container order (fbc_list.py on `data/AS/DATA/AS/ENM/BOSSST03.FBC`): slot 0 `boss03Tex.rp2`, slot 1
`boss03A.fbc`, slot 2 `boss03B.fbc`; inside each only slot 0 `Model.fbc` and slot 1 `Anm.fbc` [H].

- Type table `0x3A26E0` (0x30-byte records) [H]: index 36 (id 0x27) = `hdAsBoss03Proc` 0x1717A0, word
  `+0x24` zero; index 37 (id 0x28) is zero: a model pool and the id of task-less nodes. The three attack
  routines are not in the table; they are started with `TaskCreate` (names `"HdAsBoss03SMGProc"`,
  `"HdAsBoss03SparkBombProc"`, `"HdAsBoss03WideLaserProc"` at `0x3A1750..`).

### Template and stats [H]

One template (0x8C bytes, only id and radius nonzero) and one stats block (0x38 bytes) serve every node.

| Template / stats | Name | Template id | Radius | Hit points | Max | Speed | `+0x24` | `+0x28` | Resistance % | Score | Word `+0x10` |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `0x2D5360` / `0x2D5320` | "Boss02" (sic) | 0x27 | 300 | 100 | 100 | 2 | 1.0 | 10.0 | 80 | 400000 | 0x1E |

Used: radius, hit points, max, resistance, score, and stats `+0x24` (node `+0x88`) = 1.0, the damage
multiplier of the SMG. The speed 2 is not read. Difficulty [H]: nothing varies; `0x18CEB0` is not called.

### What the boss task builds (0x1717A0) [H]

After `EW + 0x6C94` becomes nonzero. Two parts of 0xBC bytes (layout as in boss00; `0x18D160` fills
`+0x08` node, `+0x0C` node + 8, `+0x10` E = node + 0x14, `+0x14` stats = node + 0x64, `+0x18` pool entry,
`+0x1C` model).

| Piece | Node flags (`+0x10`) | Set-up |
|---|---|---|
| Body (part 0) | 0 (an obstacle, a missile target, takes damage) | the task's own node, template / stats above, pool id 0x27; yaw 0; B: color 255, size factor 1.5; B `+0x64` = 10.0 (not read here); model shown (`0x18D5C0`), scale (35, 35, 35), animation 6, animation-end callback `0x173870` with the node as argument |
| Shell (part 1) | `0x1 | 0x2 | 0x4 | 0x8` (never touched by anything) | new node (`0x191720`), same template / stats, pool id 0x28; model shown, scale 35, model flag `0x10` at model `+0x08` cleared (its matrix is written directly). The node is never positioned and never tested |
| Contact sphere k = 0..6 | `0x1 | 0x2 | 0x4 | 0x8` | new task-less node, id 0x28, radius from table `0x2D5430`, hit points 100.0; no template copy, no model |
| SMG i = 0, 1 | - | a 0x70-byte parameter block each: pool 16 bolts, speed 48.0, damage 20.0, interval 8.0, life 60.0, E pointer; task `HdAsBoss03SMGProc` (priority 0x7FFF, stack 0x400) |
| Spark bomb | - | parameter block {command, node}; task `HdAsBoss03SparkBombProc` (stack 0x400) |
| Wide laser | - | parameter block {track flag, request, charge time, fire time, node}; task `HdAsBoss03WideLaserProc` (stack 0x2800) |

Other start values: `EW + 0x6CA0` = `EW + 0x6C9C` = 100.0; attack timer 180; attack counter 0; phase flag
0; path angle a = 0 and rate w = 0; six beam slots cleared; contact description = damage 20.0; beam colors
(192, 255, 192, 255) and (64, 255, 160, 255). The 13 node positions of table `0x2D53F0` are read once.

Tables [H]:

- `0x2D53F0`, 13 skeleton node indexes of the boss model: [0] 3, [1] 4 (SMG muzzles); [2..7] 0x35, 0x31,
  0x2D, 0x29, 0x21, 0x1D (beam origins, in firing order); [8] 0x25 (spark bomb); [9..12] 2, 9, 10, 11 (bones
  of the contact spheres).
- `0x2D5430`, 7 records `{index into 0x2D53F0, radius, offset x, y, z}` (offset in the bone's own space, so
  in model units before the scale of 35 [M]):

| k | Bone | Radius | Offset | Position relative to the model origin, idle pose, yaw 0 (x, z) [M, computed] |
|---|---|---|---|---|
| 0 | 2 | 64 | (0, -6, 0) | (-5, 490): the snout |
| 1 | 2 | 128 | (0, -2, 0) | (-2, 350): the head |
| 2 | 9 | 128 | (4, -6, 0) | (12, -357) |
| 3 | 10 | 128 | (0, 0, 0) | (0, -560) |
| 4 | 10 | 128 | (5, 0, 0) | (0, -735) |
| 5 | 11 | 128 | (-1, 0, 0) | (0, -945) |
| 6 | 11 | 128 | (3, 0, 0) | (0, -1085): the tail end |

### Animations [H] (rwchar.py anim; lengths in 24-per-second frames; all played at 0.5 per game frame)

| Model | Index: file | Frames | Game frames | Used for |
|---|---|---|---|---|
| boss | 0: `boss03A_00.anm` | 30 | 60 | phase 1 while attacking (SMG, wide laser): blended in with time 0.1, looping |
| boss | 1: `boss03A_01.anm` | 30 | 60 | phase change (state 7): the arms on the head unfold; ends the state |
| boss | 2: `boss03A_02.anm` | 30 | 60 | phase 2 idle (state 4), looping |
| boss | 3: `boss03A_03.anm` | 130 | 260 | homing beams (state 9); volleys from frame 37; ends the state |
| boss | 4: `boss03A_04.anm` | 70 | 140 | spark bomb (state 10); release after frame 52; ends the state |
| boss | 5: `boss03A_05.anm` | 90 | 180 | phase 2 wide laser (state 8), mode once: held on its last frame until the laser is done |
| boss | 6: `boss03A_06.anm` | 30 | 60 | phase 1 idle (state 0), looping; same poses as animation 0 at the frames sampled (the two files differ in bytes) |
| shell | 0: `boss03B_00.anm` | 1 | - | pose (set by `0x18D5C0`; never advanced) |

Animation indexes for states 0, 1, 4, 7, 8, 9, 10: MIPS (0x17266C..0x1727E0, 0x173664).

## 2. The boss (0x1717A0)

### Position, yaw, model [H unless noted]

- Path: two values, angle `a` (radians, wrapped to -pi..pi by `0x146860`) and rate `w`.
  - `w += 0.0001 * dt`, except in states 7, 8 and 9, where `w -= 0.0001 * dt` (not below 0).
  - cap: 0.0075 in phase 1, 0.01 in phase 2.
  - `a += w * dt`; model x = `0 + 1700 * sin(a)`; model y = 0; model z = `(-750 + 500) + 250 * sin(2a)`.
  - So the boss runs a flat figure eight, 3400 wide and 500 deep (z -500..0), crossing its center (0, -250)
    twice per lap. Reaching or leaving full speed takes 75 frames (100 in phase 2). During the SMG burst
    (state 1) and the spark bomb (state 10) it keeps moving.
- Node position (hit sphere center, camera point) = model position with y = 100.
- Yaw (E `+0x18`, degrees; 0 looks along +z): in states 0 and 4 it moves `0.025 * dt` of the difference
  toward 0 (`0x1467B0` wraps the difference to -180..180). In the other states the boss task leaves it alone;
  the wide laser task turns it while firing. Model rotation = E rotation, copied each frame; node forward =
  (0, 0, 1) turned by the yaw.
- Shell: its model matrix = the matrix of boss skeleton node 1 (`ModelNodeMatrix(model, 1)`, MIPS 0x171EA8),
  copied every frame.
- Contact sphere k: position = its offset transformed by the matrix of its bone, then y forced to 100.
- Body shape in model space after the scale [M, computed from `boss03A_06.anm`]: x -305..305, y 4..451,
  z -1301..634: head at +z, a long tail behind. With the path above the tail end reaches z = -1085 - 500 =
  about -1585 (room wall at -1705) and the body sphere x = +-2000 (walls at +-2105). There is no wall test or
  clamp for the boss.

### Each frame [H unless noted]

1. Node state 0x13 (told to end): the clean-up of "Death" below, then the task ends.
2. If paused (`0x18CE40`): only steps 10-13.
3. Hits (below). Hit points <= 0: death.
4. Animation advanced by `0.5 * dt` (`0x14C0D0`).
5. Path and yaw as above.
6. State machine (below).
7. Shell explosions while they run (below).
8. Lockout timers of both B blocks and the two hit flashes with the unscaled dt.
9. The six beam slots (section "Homing beams").
10. Tint `0x18CE60(hp, max)` (redder as hit points fall) on both models; white while the body part's flash is
    in its "off" half (the test uses part 0's flash for both models, MIPS 0x171F28). Draw.
11. Contact sphere positions; `hdAsEnemyBodyHitPlayers(node, damage 20)` for the body node and the 7 sphere
    nodes; hit lists of both parts freed.
12. The 13 node positions of table `0x2D53F0` are stored for the next frame (so muzzles and beam origins lag
    one frame); each SMG block gets its muzzle position and the node forward as its direction.
13. `EW + 0x6CA0` = 100; `EW + 0x6C9C` = hit points; `EW + 0x6CA4` = node position.

### Hit rules [H]

| Target | When | Rule |
|---|---|---|
| Body sphere (radius 300 at y = 100) | phase 1, every state | `hdAsEnemyTakeHitsPart(node, node, B)` (0x18DA30): `hp -= damage * 0.2`, hit effect (size 1.5), per-player lockout, combo + 1, combo time + 30, sound 0x49. Return 1: the **shell** model flashes 3 times (`0x18E730(1.0, shell model, shell flash, 3)`) |
| Body sphere | phase 2, states 4, 8, 9, 10 | the same; return 1: the boss model flashes 3 times; return 2: death |
| Body sphere | state 7 (phase change, 60 frames) | no hit routine: the records are dropped, shots stop on the sphere |
| Shell node, 7 contact spheres | always | flags `0x1 | 0x2 | 0x4 | 0x8`: never hit, shots pass, no missile lock |

There is one sphere, no weak point and no damage factor other than the resistance; the shell changes nothing
in the damage taken. The head (z up to +634 from the origin) and the tail stick out of the hit sphere and
cannot be shot. In phase 1 a kill is still possible in states 1 and 8 (the phase test runs only in state 0):
after the hit call `hp <= 0` leads to death in either phase.

### States [H; animation indexes and timer values MIPS]

Phase flag 0 = phase 1, 1 = phase 2. `T` = attack timer (starts at 180), `n` = attack counter. `T` only runs
in the two idle states.

| State | Animation | What happens | Ends |
|---|---|---|---|
| 0 idle, phase 1 (start state) | 6, looping | first: if `hp < 0.6 * max`: phase change (below). Then `T -= dt`; at `T <= 0`: n = 0: both SMG blocks get flag `0x2`, burst timer = 60, T = 120, state 1; n = 1: wide laser request {track 1, request 1, charge 120, fire 120}, T = 360, state 8. Either way blend (time 0.1) to animation 0; n = (n + 1) mod 2 | see left |
| 1 SMG | 0 | burst timer -= dt; the boss keeps moving | burst timer <= 0: flag `0x2` cleared in both blocks, state 0, animation 6 |
| 8 wide laser | phase 1: 0; phase 2: 5, once | w falls; waits for the laser task | when the laser task clears the request word (after charge + fire + 60 frames): phase 1: state 0, animation 6; phase 2: state 4, animation 2; animation mode back to loop |
| 7 phase change | 1 | w falls; hits ignored | animation end (callback `0x173870`, 60 game frames): state 4, animation 2 |
| 4 idle, phase 2 | 2, looping | `T -= dt`; at `T <= 0`: n = 0: state 9, animation 3, volley timer 0, volley count 0; n = 1: state 10, animation 4, bomb command = 1; n = 2: state 8, animation mode once, animation 5, wide laser request {track 1, request 1, charge 60, fire 120}. In all three T = 240; n = (n + 1) mod 3 | see left |
| 9 homing beams | 3 | w falls. While the animation frame is > 37: volley timer -= dt; at <= 0 and volley count < 3: volley timer = 60, two beams are launched (below), sound 0x23, count + 1 | animation end (callback): state 4, animation 2 |
| 10 spark bomb | 4 | the boss keeps moving. While the animation frame is > 52: bomb command = 2 (release) every frame | animation end (callback): state 4, animation 2 |

Phase change [H]: in state 0, when `hp < 60`: state 7, phase flag 1, n = 0, animation 1, shell model hidden
(`0x14D250`), explosion sequence started. The code then falls into the rest of state 0 in the same frame
(MIPS 0x173650 -> 0x172534): `T` is still decremented, and if it reaches 0 in that very frame the SMG burst
starts and overrides state 7 with state 1 [H for the code path, M for it mattering: a 1-frame coincidence].
`T` is not reset by the change: phase 2's first idle lasts whatever phase 1 had left (up to 360 frames),
counted after the 60 frames of state 7.

Shell explosions [H]: every 4 frames, 31 times (124 frames): sound 0x2C and a `VFXND_TexAnim` (kind 4: frame
table at `0x3DFF64`, 1, 0x10, 8, 1; position = node position + (random -256..256, random 0..256, random
-256..256); drift (0, 4, 0); size s = random 512..768, 1.1 * s; 1.0, 2.0, 0.5, 0.3 * s, 60; color (255, 255,
255, 128)).

Callback `0x173870` (boss model animation end) [H]: node state 10, 9 or 7 -> state 4 and animation 2 from
time 0. Other states: nothing (so the looping idles and animation 5 are not touched).

Timeline at dt = 1 [M, arithmetic]: phase 1: 180 idle, SMG 60, 120 idle, laser 300 (120 + 120 + 60), 360
idle, SMG 60, ...: one cycle is 840 frames. Phase 2: beams 260, 240 idle, bomb 140 (its flight and blast run
on into the idle), 240 idle, laser 240 (60 + 120 + 60; animation 5 ends at 180 and holds), 240 idle: 1360
frames. Nothing depends on hit points except the one phase switch (no speed-up; the tint is cosmetic).

### SMG, phase 1 only (`HdAsBoss03SMGProc` 0x170E70, two tasks) [H]

Parameter block (0x70 bytes): `+0x08` flags (`0x2` fire, `0x4` quit request, never set; `0x10` task ended),
`+0x0C` bolt count 16, `+0x20` muzzle position, `+0x2C` direction, `+0x54` speed 48, `+0x58` damage 20,
`+0x5C` interval 8, `+0x60` life 60, `+0x64` the boss's E. Muzzles: skeleton node 3 for gun 0, node 4 for
gun 1: (+71, 83, 420) and (-73, 83, 420) from the model origin in the idle pose [M, computed].

- Fire timer -= dt (held at 0). When it is 0 and flag `0x2` is set and a bolt slot is free: timer = 8; the
  bolt's direction = block direction turned about y by random -3..3 degrees; tail = muzzle, head = muzzle +
  direction * 256, **both y = 135**; life 60; muzzle sparks (`VfxWallSparks`, color (255, 128, 32, 255));
  sound 0x4B. A 60-frame burst gives 8 bolts per gun (frames 0, 8, .. 56), 16 in all.
- Each bolt, each frame: head += direction * 48 * dt; tail = head - direction * 256. Hit description {word 0
  = 0, damage `20.0 * node + 0x88` = 20, speed, head position, (0, 0, 0), E}. The bolt ends: when an option
  attack is running (`0x18CDE0`); when `hdAsPlayersHitByLine(0, head, tail, description)` hits (player
  invulnerability timer <= 0, segment within `0.3 * 135` = 40.5 of the player center); when
  `hdAsStageLineHitWalls` from the old tail to the new head hits a wall (sparks); after 60 frames (2880
  units). It is drawn as a quad 32 wide (`0x141BA0`), texture `*0x3DFE60`, color (255, 128, 32, 255).
- The bolts do not aim: they leave along the boss's forward vector, which is +z within the few degrees the
  yaw has not yet eased back, while the boss slides sideways at up to 12.75 units per frame. The burst is a
  moving curtain the player sidesteps.

### Wide laser (`HdAsBoss03WideLaserProc` 0x16DB10) [H]

Parameter block: [0] track flag, [1] request (1 = start; the task writes 2 when it fires and 0 when done),
[2] charge frames, [3] fire frames, [4] boss node. Geometry, recomputed every frame: muzzle = node position +
(0, 64, 380) turned by the node rotation (so y = 164, 380 ahead of the origin); end = muzzle + node forward *
3000; half width `512 * width`.

| Laser state | What happens | Ends |
|---|---|---|
| 0 | waits for request == 1: timer = charge time; a `VFXND_Charge` (kind 0x1B: texture `*0x3DFE60`, 1, 100 sprites, attached to the muzzle point; 0, 1024, 512, 1024, 16, 32, duration = charge time; colors (255, 255, 255, 255) -> (255, 32, 255, 0)); sound 0x23 at pitch 0x200 | at once: state 1 |
| 1 charging | timer -= dt; no damage | timer <= 0: timer = fire time; screen flash (`ScreenFadeOn`, `ScreenFadeStart(fire time, (255, 255, 255, 224), (255, 255, 255, 0), 0)`); loop sound 0x3C; request = 2; width = 1.0; if the track flag is set: target = `hdAsEnemyNearestPlayer(node position)`; a `VFXND_Flash3D` (kind 5) at the muzzle; sound 0x29 at pitch 0x200; state 2 |
| 2 firing | every frame: `CameraShake(0.5 * dt, 0, 1.0, 1.0)`, pad vibration `0x18CD60(1.0, 1.0, 0x7F, 0, 0)`; if tracking and the target is alive: `hdAsEnemyTurnTo(0.0125 * dt, player position, E)` (yaw moves 1.25 % of the angle difference per frame); drawn width = `1.0 + dt * random(-1..1) * 0.1`; timer -= dt | timer <= 0: state 3 |
| 3 fading | width -= `dt / 60`; drawn width = width + `dt * random(-1..1) * 0.05` | width <= 0 (60 frames): state 0, request = 0, loop sound stopped |

Damage, in states 2 and 3, every frame: description {word 0 = 1, damage 100.0, muzzle, node forward, E};
`hdAsPlayersHitByLine(512 * 0.6 * drawn width, muzzle, end, description)`: every active living player with
invulnerability timer <= 0 whose center is within `40.5 + 307.2 * drawn width` of the 3000-unit segment
(about 348 at full width, flickering 317..378) gets the record. 100 is the players' full hit points at
difficulty 0 (100 / 85 / 70 / 1), so the laser kills on touch. The line is not shortened by walls for this
test: `hdAsStageLineHitWalls` is called afterwards and only moves the drawn end and, every 5 frames, puts a
`VfxRingBurst` (sizes 512w, 768w, 384w, 128w; color (128, 32, 255, 255)) at the wall point.

Tracking: the target is the player nearest to the boss at the moment of firing; it is dropped if that player
dies or is frozen (`0x18EC20`) and not replaced. At 1.25 % per frame the beam covers 78 % of the starting
angle error in the 120 firing frames, so it sweeps slowly; walking out of its 700-wide path sideways is the
way out [M, arithmetic]. The boss's own yaw easing does not run in state 8, so the yaw stays where the laser
left it until the next idle.

Drawing (cosmetic): a flat ribbon of 128 overlapping quads (each 1024w wide, 768 long, in the boss's
horizontal plane, texture `*0x3DFE64`, color (128, 32, 255, 255)) laid along the beam, plus up to 32 spiral
ribbons of 8 segments around it (one new per frame; radius 480..544 times the width, spin 10..18 degrees per
frame either way, speed 20..116 along the beam, fading in 30..60 frames).

### Homing beams, phase 2 (inside 0x1717A0) [H]

Six slots of 0x50 bytes: active, speed, life, position, previous position, direction, target position,
impact position, target player, trail effect.

Launch (state 9; volley v = 0, 1, 2 uses table entries `2 + 2v` and `3 + 2v`, that is nodes (0x35, 0x31),
(0x2D, 0x29), (0x21, 0x1D)): position = the node's position (stored the frame before); direction =
normalize(node position - position of node index - 1, its parent bone), which at animation frames 37..87 is
within about 12 degrees of straight ahead and slightly upward (y 0.05..0.20) [M, computed]; speed 20.0; life
240; target = `hdAsEnemyNearestPlayer(position)`; with no player the target point is (random -1600..1600,
135 + random 0..1000, random -1280..1280). Effects: a `VFXND_TraceVEC3` ribbon (kind 8, flag 0x10000:
texture `*0x3DFE60`, 1, 0x20 points, widths 48 / 48, 0, 0, 0, 1.0, colors (192, 255, 192, 255) -> (64, 255,
160, 0)) following the position, a `VFXND_Ring` (kind 6) along the direction and a `VFXND_Flash3D` (kind 5)
at the origin. The origins are 290..470 above the floor, 180..320 to either side and 210..510 ahead of the
model origin [M, computed].

Each active beam, each frame, in this order:

1. Target dropped when dead or frozen; with a target, target point = that player's position (`P + 0x3FC`).
2. previous = position; `position += direction * |speed| * dt` (`0x117070` is fabs); if y <= 135: y = 135.
3. Ends, impact = position: an option attack is running (`0x18CDE0`).
4. Ends, impact = position: `hdAsPlayersHitByLine(32, position, previous, {word 0 = 1, damage 50.0, speed,
   position, direction, E})` hits: player center within `40.5 + 32` = 72.5 of this frame's path segment.
5. Ends, impact = the wall point: `hdAsStageLineHitWalls(previous, position)`.
6. Speed: if speed <= 2.0: `speed -= 2.0 * dt`; else `speed -= 0.25 * dt`.
7. `Vec3SteerToward(0.045 * dt, direction, position, target point)`: direction = normalize(direction + 0.045
   * unit vector to the target).
8. life -= dt; at <= 0 it ends, impact = position.

On ending: the ribbon is told to finish; a `VFXND_ScatterSprite` burst (kind 3: texture `*0x3DFE68`, 1, 0x20
sprites, sizes 480..512, color (64, 255, 160, 255)) at the impact point and a `VFXND_Ring` at the position.

The speed rule makes the flight two-staged [H for the rule, M for the reading]: 20 falling to 2 over 72
frames (about 800 units, while the direction bends 0.045 per frame toward the player), then the stored speed
goes 0, -2, -4, ... and the step uses its absolute value: the beam stalls for one frame and then accelerates
by 2 units per frame per frame without limit (60 per frame after 30 frames, 900 units covered), still
steering. It ends on the first wall, on a player, or after 240 frames. The segment test in step 4 keeps a
fast beam from skipping over a player. Two beams leave per volley, 60 frames apart: all six are in the air
at once only if the first pair is still flying after 120 frames.

### Spark bomb, phase 2 (`HdAsBoss03SparkBombProc` 0x16F3C0) [H]

Parameter block {command, node}; the task clears the command every frame after reading it. Origin = skeleton
node 0x25 of the boss model (`ModelNodeMatrix(model, *0x2D5410)`).

| Bomb state | What happens | Ends |
|---|---|---|
| 0 | waits for command 1 (boss enters state 10): ball size 256, flicker 64, alpha 128; a `VFXND_Flash3D` at the node; sound 0x2E at pitch 0x1FFF | at once: state 1 |
| 1 charging | position = the node's position every frame; no damage | command 2 (animation frame > 52, game frame 104): size 480, flicker 128, alpha 255; timer 240; speed 24; direction = the boss node's forward; target = `hdAsEnemyNearestPlayer(position)` (none: point (random -1600..1600, 135, random -1280..1280)); sound 0x2B at pitch 0x500; state 2 |
| 2 flying | timer -= dt; target point = the target player's position while alive; direction y = 0; `position += (dir x, 0, dir z) * speed * dt`; `speed -= 0.4 * dt`, not below 5; `hdAsPlayersHitBySphere(0.4 * 480 = 192, position, description)`; then `Vec3SteerToward(0.04 * dt, direction, position, target point)` | timer <= 0 or the sphere test hit a player: explosion, state 3 |
| 3 blast | timer -= dt (starts at 120); every frame `hdAsPlayersHitBySphere(0.4 * size, position, description)`, then `size -= 8.533334 * dt` (1024 -> 0 in 120 frames) | timer <= 0: state 0 |

Hit description: {word 0 = 2, damage 50.0, speed, position, direction, E}. `hdAsPlayersHitBySphere` tests
players with invulnerability timer <= 0 and 3D distance < `0.5 * 135 + radius`: 259.5 while flying; in the
blast 477.1 in its first frame, shrinking by 3.41 per frame to 67.5.

Flight [M, arithmetic]: the bomb keeps the height the node had at release, about y = 266 (node 0x25 at
animation 4 frame 52 is at (-67, 266, 793) from the model origin), 131 above the players' center height of
135, so it "touches" a player within about 224 units horizontally. It covers about 690 units in the first 48
frames (speed 24 down to 5) and then 5 per frame: about 1650 units in its 240 frames. It passes through
walls (no wall test) and cannot be shot.

Explosion (once): `CameraShake(dt, 0, 1.0, 1.0)`, pad vibration `(1.0, 1.0, 0x7F)`, sounds 0x2E (pitch
0x1FFF) and 0x29 (pitch 0x400), size = 1024, timer = 120; effects: a `VFXND_ScatterSprite` (kind 3, texture
`*0x3DFE6C`, sizes 768..1024), four `VFXND_Ring2` (kind 7, random directions), a `VFXND_Flash3D`; colors (32,
128, 255, 255).

Drawing (cosmetic): 16 sprites at the position (texture `*0x3DFE68`, size = ball size + flicker * random
-1..1, color (32, 128, 255, alpha)), and 6 lightning arcs of 8 segments (texture `*0x3DFE60`, length = size /
3 + random 0..64, re-seeded every 30..60 frames, drawn on about half of the frames).

### Death [H]

When `hp <= 0` after the hit call (`hdAsEnemyTakeHitsPart` has already added 400000 points to the player of
the killing hit and + 1 to the kill count): `EW + 0x6C98 = 1`, `EW + 0x6C9C = 0`; node state 0x13; one yield
(the four helper tasks see state 0x13 on the node, free their buffers and end; the laser task stops its loop
sound); then `0x143110(0)` and `0x143110(1)` (reset of the two records at `0x3D9D00`, read as "pad vibration
off" [M]), both parts' effects, pool models and nodes released, the 7 sphere nodes released, `ScreenFadeOff`
(0x143590), the beam ribbons ended, task end. No death animation or effect in this code (the demo shows it),
as for the other bosses. Bolts, beams, the bomb and the laser vanish with their tasks.

## 3. Helpers

There are no helper enemies. The pieces that are not the boss itself:

| Piece | Routine | Model | Hit points | Can be shot | Damage to players | Count | Ends |
|---|---|---|---|---|---|---|---|
| Shell | none (part 1 of the boss task) | `boss03B` | - | no | - | 1 | hidden at the phase change |
| Contact spheres | none (task-less nodes, id 0x28) | none | 100 (never reduced) | no | 20 on contact | 7 | with the boss |
| SMG bolts | `HdAsBoss03SMGProc` 0x170E70 | drawn quads | - | no | 20 | 16 per gun | player, wall, option attack, 60 frames |
| Homing beams | inside 0x1717A0 | ribbon effect | - | no | 50 | 6 | player, wall, option attack, 240 frames |
| Spark bomb | `HdAsBoss03SparkBombProc` 0x16F3C0 | sprites | - | no | 50 (touch and blast) | 1 | 240 + 120 frames |
| Wide laser | `HdAsBoss03WideLaserProc` 0x16DB10 | drawn quads | - | no | 100 | 1 | fire time + 60 |

None gives score. The option attack removes bolts and beams only.

## 4. Start and end of the fight

- The boss task yields in a loop until `EW + 0x6C94` is nonzero, before it does anything; no boss model or
  node exists during the intro demo [H] (0x1717A0). The game-side set-up (camera limits from
  `hdAsCameraSetBossLimits` 0x18BE90, flag `0x1000`, music) is as for boss00.
- First frame: boss at (0, 0, -250), yaw 0, w = 0; it starts to move at once and reaches full speed after 75
  frames. First attack (SMG) 180 frames in. The players start at (-150, 1000) (logic_stage_player.md).
- Gauge [H]: `+0x6CA0` = 100 for the whole fight; `+0x6C9C` = hit points, written every frame, 0 at the kill.
  The phase change is at 60 on this gauge.
- Camera point `+0x6CA4` [H]: the node position (model x, 100, model z), every frame, also while paused.
- End [H]: `+0x6C98 = 1` in the frame the hit points reach 0; no delay.

## 5. Delta-morph (.dma) and UV animation files

None. `BOSSST03.FBC` has only `Model.fbc` and `Anm.fbc` in its two character containers (no slot 3
`Dma.fbc`, no slot 4 `Uva.fbc`) [H, fbc_list.py], and none of the four routines calls the morph functions
(`0x18D570`, `0x14DE60`, `0x14C9A0`, `0x14C7C0`) [H]. A port needs neither RpDMorph nor UV animation here.
The shell material carries a `MatEffectsPLG` chunk and the texture dictionary has three small `Boss4_ref*`
textures: environment maps [M]; a port can leave them out.

## 6. Sounds and music

Records `{id, volume, pitch}` at `0x2D52B0 + 12 * n`, played through `0x18CF90` / `0x18CF40` [H]; files from
fbc_list.py on `SE_BANK3.FBC`.

| Record | Id | Volume / pitch | Bank 3 file | Use |
|---|---|---|---|---|
| `0x2D52B0` | 0x4B (75) | 0xAFF / 0x1000 | `SE046.vag` | each SMG bolt (both guns play it) |
| `0x2D52BC` | 0x3C (60) | 0xAFF / 0x1000 | `SE031.vag` | wide laser loop, from firing to the end of the fade; volume 0xAFF each frame, 0 while paused or dt = 0 |
| `0x2D52C8` | 0x2C (44) | 0xAFF / 0x1000 | `SE015.vag` | each of the 31 shell explosions |
| `0x2D52D4` | 0x23 (35) | 0xAFF / 0x1000 | `SE005.vag` | each beam volley |
| `0x2D52E0` | 0x2E (46) | 0xAFF / 0x1FFF | `SE017.vag` | spark bomb starts to charge; again at its explosion |
| `0x2D52EC` | 0x2B (43) | 0xAFF / 0x500 | `SE013.vag` | spark bomb released |
| `0x2D52F8` | 0x29 (41) | 0xAFF / 0x400 | `SE011.vag` | spark bomb explosion |
| `0x2D5304` | 0x23 (35) | 0xAFF / 0x200 | `SE005.vag` | wide laser starts to charge |
| `0x2D5310` | 0x29 (41) | 0xAFF / 0x200 | `SE011.vag` | wide laser fires |
| `hdAsSePlay(0x49)` | 0x49 (73) | - | `SE044.vag` | a shot damages the boss |

Music (`0x15CF50`, table `0x3A0820`) [H as in boss00]: fight = track stage + 7 = 10 = `BGM08.wav`; 0x15
`JGL07.wav` on the way in; 0x14 `JGL03.wav` once `+0x6C98` is set.

## 7. Other things a port needs

- Effect kinds by name (table `0x2D3230`, 48-byte records) [H]: 3 `VFXND_ScatterSprite`, 4 `VFXND_TexAnim`,
  5 `VFXND_Flash3D`, 6 `VFXND_Ring`, 7 `VFXND_Ring2`, 8 `VFXND_TraceVEC3`, 0x1B `VFXND_Charge` (0x13A570);
  plus `VfxWallSparks`, `VfxRingBurst` and the shared hit effect. The laser, the bolts, the bomb ball and its
  arcs are not effects: the tasks fill their own quad buffers (`0x1513D0` .. `0x1505E0`).
- Camera shake and pad vibration [H]: every frame of the laser's firing state (`CameraShake(0.5 * dt, 0, 1,
  1)`, 120 frames) and once at the bomb's explosion (`CameraShake(dt, 0, 1, 1)`). Screen flash: white, alpha
  224 fading to 0 over the fire time, when the laser fires; switched off at the boss's death.
- Colors [H]: SMG (255, 128, 32); laser (128, 32, 255); beams (192, 255, 192) -> (64, 255, 160); bomb (32,
  128, 255); shell explosions white.
- Models [H] (rwchar.py / rwps2.py): `boss03A.dff` 3046 vertices, 4328 triangles, 63 bones, 4 materials
  (textures `Boss4_Texture1`, `Boss4_Texture2`); bind-pose bounds x -40.2..15.1, y -8.7..8.7, z -0.9..11.9 in
  model units; drawn at scale 35. `boss03B.dff` 252 vertices, 392 triangles, rigid, vertex colors. Textures
  in `boss03Tex.rp2`: `Boss4_Texture1`, `Boss4_Texture2`, `Boss4(shell)_Texture` (256 x 256 each),
  `Boss4_ref1`, `Boss4_ref2`, `Boss4_ref3`.
- Skeleton nodes used: 1 (shell matrix); 3, 4 (SMG); 0x35, 0x31, 0x2D, 0x29, 0x21, 0x1D and the node before
  each (beams); 0x25 (bomb); 2, 9, 10, 11 (contact spheres). The laser uses no node, only the offset
  (0, 64, 380).
- Draw list: boss model; shell with the matrix of node 1 in phase 1 only. No blob shadow call in this
  routine [H].
- Room [H] (`BSTAGE03.FBC`, only `MapModel.fbc`): `as_map03b.rp2` (3 sections of 946 / 569 / 880 vertices, 5
  textures), `as_map03bcoli.rp2` (walls, 160 triangles, x -2105..2105, z -1705..1705, y up to 1491.4) and
  `as_map03bcoli2.rp2` (floor, 78 triangles, the same x and z, y = 0). The boss stays in z -500..0 with its
  tail back to about -1585; the players have the +z half. Random target points (no player alive) use x
  +-1600 and z +-1280.
- Heights: everything aimed at players uses y = 135 (bolt height, beam floor, bomb fallback target), the
  players' center height [M].
- Difficulty: nothing in this fight varies with it. Time bonus and result as in boss00.
- The enemy time scale multiplies everything except the hit lockout and flash timers. While the game is
  paused the three helper tasks run with dt = 0 (they keep drawing).

## Not determined

- Whether skeleton node matrices include the model scale of 35 (assumed: all node positions above are file
  values times 35, and the contact sphere offsets of `0x2D5430` are taken as bone-space units before that
  scale).
- The exact release height of the spark bomb and the exact beam directions: they depend on the animation
  frame reached when the "> 52" and "> 37" tests first pass, and the stored node positions lag one frame.
- Which of animation 0 and 6 differ visibly (same length, same sampled poses, different bytes), and what the
  boss's seven animations look like; only node positions were computed.
- Whether the animation-end callback also runs at each wrap of the looping animations (harmless here: it
  only acts in states 7, 9, 10).
- What `0x143110` resets (two 0x4C-byte records at `0x3D9D00`, used by the pad code; read as vibration off).
- Hit description word 0 (0 for contact and bolts, 1 for laser and beams, 2 for the bomb): passed to the
  player's hit routine, meaning not followed here.
- B `+0x64` = 10.0 on the body part, stats `+0x28` = 10.0 and stats word `+0x10` = 0x1E: not read by these
  routines.
- Whether the shell's hit flash in phase 1 is visible (the white tint test looks at the body part's flash
  only) and what `0x18E600` does to the model during a flash.
- The looks of all effects and of the laser / bomb / bolt quads; only parameters were read. Whether sound
  0x3C loops by itself (VAG loop flag).
- How the option attack's zero time scale interacts with the laser (its damage test runs every frame the
  task runs, also with dt = 0).
- Whether the players can reach the boss's side of the room at all (no invisible wall was looked for in the
  collision file) and so whether the tail spheres ever matter.

## Proposed names

```
001717a0	Enemy36_hdAsBoss03Proc	whole boss: body + shell + 7 contact spheres + 6 homing beams; starts the three tasks below
00170e70	HdAsBoss03SMGProc	one gun: 16 bolts, fires while block flag 0x2 is set
0016f3c0	HdAsBoss03SparkBombProc	charge on node 0x25, homing ball, 120-frame blast
0016db10	HdAsBoss03WideLaserProc	charge, fire (tracking), fade; line hit of damage 100
00173870	hdAsBoss03AnimEnd	states 10 / 9 / 7 -> 4, animation 2
0018cde0	hdAsOptionAttackActive	1 while a player's option attack runs
00146860	AngleWrapPi	radians into -pi..pi
001467b0	AngleWrap180	degrees into -180..180
00117070	fabs	library fabs (double)
00143110	PadVibrationReset	(pad) clears a record at 0x3D9D00 [M]
0013a570	VFXND_Charge	effect kind 0x1B
0013dbb0	VFXND_TexAnim	effect kind 4
0013d290	VFXND_Flash3D	effect kind 5
0013cc30	VFXND_Ring	effect kind 6
0013c3e0	VFXND_Ring2	effect kind 7
001513d0	QuadBufferNew	(kind, flags, count, 1, world) immediate-mode quad buffer used by the three tasks
001505e0	QuadBufferDraw	submit the buffer for this frame
00151300	QuadBufferFree
00141ba0	QuadFromSegment	(width, width, out 4 points, head, tail)
```

---

Part of the [MiSTer Boomer Shooter Collection](../../../README.md).
This project was developed with the assistance of AI.
