# Alien Syndrome (PS2): the stage 2 boss room (boss02)

How the third boss fight works, read from the decompiled listing (`data/ghidra/annotated`), the tables in
`AS.ELF` and the unpacked files. Same conventions as [logic_boss00.md](logic_boss00.md) and
[logic_boss01.md](logic_boss01.md), which describe everything shared (enemy ids, placement and pool tables,
parts / nodes / block B, the three hit functions, `EW + 0x6C94 / 0x6C98 / 0x6C9C / 0x6CA0 / 0x6CA4`, sound
ids = slots of `SE_BANK3.FBC`): **[H]** the code or data shows it directly, **[M]** mechanics shown and
meaning inferred, **[L]** a guess that fits; `(0x......)` is the function a claim comes from. "dt" is about
1.0 per 1/60 s frame (times the enemy time scale). All speeds and timers are per 1/60 s frame; animation
frames are on the 24-per-second timeline of the files. Everything marked [H] was read in the listing or
dumped from the ELF / files; positions of skeleton nodes were computed from the `.anm` files with
`rwchar.py`'s posing code. Nothing here was verified by running the game.

The boss is a walking spider-like body ("Boss02") run by **one task**, `Enemy25_boss02_proc` (0x16B500),
which owns 11 parts: the body, 8 legs (each with 3 task-less armor spheres) and 2 eyes. It starts a
`Enemy29_boss02_Maggot_proc` (0x16AEE0) helper every 30 frames. A second placement record starts
`Enemy30_boss02_Egg_proc` (0x16A8B0), one task that runs a field of 80 destructible eggs. There are no
projectiles: every attack is a contact test (body, leg spheres, the two flying eyes, maggots).

## What a port needs

### Numbers

| Item | Value |
|---|---|
| Body | id 0x1C, "Boss02", one sphere of radius 300 centered on skeleton node 1 of the boss model (248..276 above the model origin while walking, 110 after the collapse); starts at the placement position (0, 0, 0), yaw 0 |
| Legs | 8, "Boss02Leg": hit points 8.75 each; each has 3 hit spheres of radius 64 ("Boss02LegArmor") on its lower segment at 0, 112 and 224 units from the knee; shots on them do weapon damage * 0.5 to that leg; 200 points per leg |
| Body hit points | 30, resistance 70 % (takes weapon damage * 0.3); **cannot be damaged until all 8 legs are destroyed** and the 60-frame collapse has ended; 300000 points |
| Totals | legs: 17.5 weapon damage each, 140 in all; body: 100 weapon damage; no per-difficulty change |
| Boss gauge | max `EW + 0x6CA0` = 100; current `EW + 0x6C9C` = body hit points + the 8 legs' hit points (30 + 8 * 8.75 = 100) |
| Walk | speed 2.0 per frame, straight between (0, 0, 0) and (0, 0, 2000), 1000 frames per crossing; walk animation at 0.1 frames per game frame |
| Turn | at each end: 180 frames, yaw moves linearly to face the other end (1 degree per frame) |
| Eye attack, walking phase | after each turn: eye 0 launches at once, eye 1 after 30 frames; each flies a 418-frame authored path (`eyeL.anm` / `eyeR.anm`) at ground height: 4 widening loops reaching 827, 1300, 1844 and 2433 units ahead of the boss, 301..512 behind it, up to 690 to either side |
| Eye attack, collapsed phase | first at once, then 120 frames after both eyes are back: `eyeL2.anm` / `eyeR2.anm`, a 418-frame widening spiral around the body, radius 365 to 735 |
| Eye | id 0x1F, "Boss02Eye", radius 96, contact damage 40 (test distance 99.9); stops shots, takes no damage |
| Contact damage | body 10 (test distance 283.5 from the sphere center), each living leg sphere 20 (test distance 71.1), eyes 40 |
| Maggot | id 0x20, "Boss02Maggat": pool of 20; first spawned 240 frames into the fight, then one per 30 frames while a pool model is free, at the body's position; hit points 0.1 (0.001 in difficulty 3: one hit in any case), radius 48, speed 5, homing on a random player with a turn rate of 1..3 % of the angle difference per frame; contact damage 10 and it dies on touch; 200 points when shot |
| Eggs | id 0x21, "Boss02Egg": 80 in a fixed grid, radius 128, hit points 10 (0.001 in difficulty 3), 200 points; no attack; they block players (pushed out to the player radius from the egg center) and shots |
| Collapse | when the last leg dies: animation 1 (60 game frames, no hits taken), then camera shake `(0.5, 0, 30, 1.0)` and pad vibration, state 5: the body stays where it is and can be damaged |
| Death | killing hit on the body: 300000 points, `EW + 0x6C98 = 1` in the same frame, all maggots told to end, everything of the boss released at once |
| Sounds (bank 3 slots) | 0x34 footsteps, 0x3C eye flight loop, 0x31 maggot spawned, 0x3F collapse loop, 0x49 hit, 0x37 maggot killed or burst, 0x2F egg destroyed |
| Music | track 9 = `BGM09.wav` during the fight (stage + 7); `JGL07.wav` before, `JGL03.wav` after, as in boss00 |

### Sequence

1. Boss phase as in boss00: `BOSSST02.FBC` is loaded, the pools are built, the two placement records start
   the boss task (id 0x1C) and the Egg task (id 0x21). The Egg task builds its 80 eggs at once. The boss
   task does nothing until the intro demo has set `EW + 0x6C94`; only then it creates its parts.
2. **Walking phase.** The boss walks from (0, 0, 0) to (0, 0, 2000) - the players start at (-150, 2100) -
   turns around in 180 frames, sends out both eyes (about 448 frames), walks back, turns, sends the eyes,
   and so on. A maggot leaves the body every 30 frames. The players shoot the leg spheres; each leg
   disappears when its 8.75 hit points are gone. The body and the eyes absorb shots without damage.
3. When all 8 legs are gone (gauge at 30): collapse animation, 60 frames, then the shake.
4. **Collapsed phase.** The body lies still, takes 30 % of weapon damage, and the eyes fly spirals around it
   with 120-frame pauses. Maggots keep coming.
5. Killing hit: score, `+0x6C98 = 1`, the boss task ends. `hdAsGameUpdate` then runs demo 3 as for boss00.
   The eggs are not touched by the boss's death.

## 1. Room set-up

### Tables [H]

- Placement table `0x2D3E50[2]` = `0x3A15E0`: two records, then the end marker 0x3C:

| Record | Id | Position | Rotation | Words 8-10 | Starts |
|---|---|---|---|---|---|
| `0x3A15E0` | 0x1C | (0, 0, 0) | 0, 0, 0 | 1.0, 1.0, 1.0 | `Enemy25_boss02_proc` |
| `0x3A161C` | 0x21 | (0, 0, 0) | 0, 0, 0 | 1.0, 1.0, 1.0 | `Enemy30_boss02_Egg_proc` |

  Neither routine reads the record; the boss walks from wherever its model starts, taken to be the record's
  (0, 0, 0) [M]. The eggs take their positions from their own table.
- Model pool table `0x2D3E10[2]` = `0x3A1330` (16-byte records `{id, count, 0, 0}`, in model order; stage
  3's table follows at `0x3A13C0`):

| Model index | Id | Instances | Model (container order of `BOSSST02.FBC`) | Used as |
|---|---|---|---|---|
| 0 | 0x1C | 1 | `boss02A.fbc`: `boss02A.dff` (skinned, 36 bones), `boss02A_00..03.anm` | the boss's animated skeleton model: carries the walk, gives every other piece its matrix |
| 1 | 0x1D | 8 | `boss02B.fbc`: `boss02B.dff`, `boss02B.anm` | upper leg segment, one per leg |
| 2 | 0x1E | 8 | `boss02C.fbc`: `boss02C.dff`, `boss02C.anm` | lower leg segment, one per leg |
| 3 | 0x1F | 2 | `boss02D.fbc`: `boss02D.dff`, `boss02D.anm`, `eyeL.anm`, `eyeR.anm`, `eyeL2.anm`, `eyeR2.anm` | flying eye (texture `eyeH`), one per eye |
| 4 | 0x20 | 20 | `boss02E.fbc`: `boss02E.dff` (10 bones), `boss02E.anm` | Maggot |
| 5 | 0x21 | 1 | `boss02F.fbc`: `boss02F.dff`, `boss02F.anm` | Egg: the pool instance is not used; the Egg task makes 80 instances of this model handle itself (`EW + 0x44` = handle 5) |
| 6 | 0x22 | 1 | `boss02G.fbc`: `boss02G.dff`, `boss02G.anm` | body shell (1162 vertices), drawn with the matrix of boss node 1; its nodes 1 and 2 are the eye sockets |
| 7 | 0x23 | 1 | `boss02H.fbc`: `boss02H.dff`, `boss02H.anm` | an Opa-Opa model (texture `opaopa`) hidden in egg 0 by the Egg task |
| 8 | 0x24 | 2 | `boss02I.fbc`: `boss02I.dff`, `boss02I.anm` | eye at rest in its socket (texture `B02_02`), one per eye |

Container order (fbc_list.py on `data/AS/DATA/AS/ENM/BOSSST02.FBC`): slot 0 `boss02Tex.rp2`, then slots 1-9
`boss02A.fbc` .. `boss02I.fbc` in the order of the table; inside each only slot 0 `Model.fbc` and slot 1
`Anm.fbc` [H]. Handle k is at `EW + 0x30 + 4 * k` (0x192F70) [H].

- Type table `0x3A26E0` [H]: index 25 (id 0x1C) = `boss02 proc` 0x16B500; indexes 26-28 (ids 0x1D-0x1F) are
  zero (model pools / task-less parts); index 29 (id 0x20) = `boss02 Maggot proc` 0x16AEE0; index 30 (id
  0x21) = `boss02 Egg proc` 0x16A8B0, the only record with a nonzero word at `+0x24` (0xC800; a larger task
  stack [L]); index 31 (id 0x22) zero. Ids 0x22-0x24 are model pools only.

### Templates and stats [H]

Template = 0x8C bytes (only id and radius nonzero), stats = 0x38 bytes.

| Template / stats | Name | Template id | Radius | Hit points | Max | Speed | Resistance % | Score | Word `+0x10` |
|---|---|---|---|---|---|---|---|---|---|
| `0x2D4B30` / `0x2D49E0` | "Boss02" | 0x1C | 300 | 30 | 30 | 2 | 70 | 300000 | 0x1E |
| `0x2D4BBC` / `0x2D4A18` | "Boss02Leg" | 0x1C | 64 | 8.75 | 8.75 | 3 | 75 | 200 | 0x1E |
| `0x2D4C48` / `0x2D4A50` | "Boss02LegArmor" | 0x1C | 64 | 100 | 100 | 3 | 50 | 200 | 0x1E |
| `0x2D4CD4` / `0x2D4A88` | "Boss02Eye" | 0x1F | 96 | 100 | 100 | 3 | 50 | 0 | 0x1E |
| `0x2D4D60` / `0x2D4AC0` | "Boss02Maggat" | 0x20 | 48 | 0.1 | 0.1 | 5 | 0 | 200 | 1 |
| `0x2D4DEC` / `0x2D4AF8` | "Boss02Egg" | 0x21 | 128 | 10 | 10 | 0 | 0 | 200 | 1 |

What is actually used: the body's hit points, speed, resistance and score; the leg's hit points and score
(its resistance 75 is never read: the factor comes from the armor node that was hit); the armor's resistance
50 (its 100 hit points only keep the sphere "alive" and are zeroed when the leg dies); the eye's radius; the
Maggot's and the Egg's rows as they stand. The leg, armor and eye speeds are not read.

Difficulty [H]: nothing in these tables varies. `0x18CEB0` (hit points 0.001 in difficulty 3) is called for
each Maggot and each egg only.

### What the boss task builds (0x16B500) [H]

After `EW + 0x6C94` becomes nonzero. The task keeps 11 parts of 0xBC bytes (layout as in boss00): part 0 the
body, parts 1-8 the legs, parts 9-10 the eyes.

| Piece | Node flags (`+0x10`) | Set-up |
|---|---|---|
| Body (part 0) | `0x1 | 0x8` (not an obstacle, takes no damage) | the task's own node, template / stats "Boss02", pool id 0x1C; model shown, animation 0 looping, animation-end callback `0x16D9A0`; B: color 255, size factor 1.25; contact description damage 10.0; node state 0xC |
| Shell | - | pool id 0x22, shown; model flag `0x10` at model `+0x08` cleared (its matrix is written directly every frame [M]) |
| Eye i = 0, 1 (parts 9, 10) | `0x1 | 0x2 | 0x8 | 0x20` (not an obstacle, no missile target, takes no damage, skipped by the option attack) | new node (`0x191720`), template / stats "Boss02Eye", pool id 0x1F: model shown, animation 0, animation-end callback `0x16D930`, then hidden; B: color 255, size 1.5; contact description damage 40.0; a second model, pool id 0x24, shown; look target (0, 0, 0); two effect handles 0; node state 0 |
| Leg l = 0..7 (parts 1-8) | `0x1 | 0x2 | 0x4 | 0x8 | 0x20` | new node, template / stats "Boss02Leg", no pool model; B: color 255, size 1.0; contact description damage 20.0; node state 0. The node itself is never positioned and never tested |
| Leg armor j = 0, 1, 2 (three per leg) | j = 0: `0x1`; j = 1, 2: `0x1 | 0x20` | new task-less node, template `0x2D4C48`, stats "Boss02LegArmor": can be hit, takes damage, is a missile target |
| Leg models | - | per leg one instance of pool id 0x1D and one of 0x1E, shown, model flag `0x10` cleared |

Other start values: `EW + 0x6CA0` = `EW + 0x6C9C` = 100.0; Maggot timer 240; animation rate 0.1; walk
target (0, 0, 2000), walk direction reference (0, 0, -1), "other end" = (0, 0, 0) (`*0x39FD10`); three loop
sound handles -1; the two sound-flag arrays at `0x3E3570` (15 words) and `0x3E3560` (3 words) cleared.

### Animations [H] (rwchar.py anim; lengths in 24-per-second frames)

| Model | Index: file | Frames | Used for |
|---|---|---|---|
| boss | 0: `boss02A_00.anm` | 70 | walk (state 0xC), looping at 0.1 per game frame = 700 game frames per loop; 15 footstep sounds |
| boss | 1: `boss02A_01.anm` | 30 | collapse (state 4), once at 0.5 = 60 game frames; node 1 sinks from 225 to 110 |
| boss | 2: `boss02A_02.anm` | 60 | standing while the eyes are out (state 1), looping at 0.5 = 120 game frames; node 1 dips 225 -> 212 -> 225 |
| boss | 3: `boss02A_03.anm` | 20 | turning (state 0xD), looping at 0.5 = 40 game frames; footstep sound at frames 0 and 10 |
| leg B, leg C | 0: `boss02B.anm`, `boss02C.anm` | 1 | pose (set by `0x18D5C0`; never advanced) |
| eye | 0: `boss02D.anm` | 1 | rest pose (node 1 at the model origin) |
| eye | 1: `eyeL.anm`, 2: `eyeR.anm` | 96 | flight path of eye 0 / eye 1 in the walking phase; `eyeR` is `eyeL` mirrored in x |
| eye | 3: `eyeL2.anm`, 4: `eyeR2.anm` | 96 | flight path of eye 0 / eye 1 in the collapsed phase; mirrored likewise |
| Maggot | 0: `boss02E.anm` | 16 | crawl, looping at **1.0** per game frame (16 game frames) |
| Egg | 0: `boss02F.anm` | 1 | pose |
| shell | 0: `boss02G.anm` | 60 (3 nodes, 11 keys, the sockets do not move) | set, never advanced |
| Opa-Opa | 0: `boss02H.anm` | 16 | set, never advanced |
| eye at rest | 0: `boss02I.anm` | 1 | pose |

The eye flight animations are not played at a constant rate: each game frame the eye model advances by
`(0.1 + 0.25 * sin(pi * t / length)) * dt` frames, `t` = its current frame [H] (0x16B500; `0x117460` is the
library sine). One flight is therefore **418 game frames** at dt = 1 (slow at both ends, 0.35 frames per game
frame in the middle) [M, summed numerically].

## 2. The boss (0x16B500)

### Body, shell, legs, eyes: where things are [H unless noted]

- The boss has one position, the position of its model (`model + 0x0C`), and one yaw (`model + 0x1C`).
  Model y is never written (0 [M]).
- Body node position (hit sphere center, shadow, camera point, Maggot spawn point) = position of skeleton
  node 1 of the boss model. In the files node 1 is on the model's vertical axis at y = 248..276 during the
  walk, 225..244 during the turn, 212..225 while standing, and 110 at the end of the collapse.
- Shell: its model matrix = the matrix of boss node 1, copied every frame. Shell nodes 1 and 2 are the eye
  sockets; with the node 1 matrix of the walk animation they come out about 148 above node 1 and 54 to
  either side of the axis: socket 0 near (-54, +149, -6) and socket 1 near (+53, +148, -4) from node 1, for
  yaw 0 [M, computed from `boss02G.anm` and `boss02A_00.anm` at frame 0].
- Leg l uses two skeleton nodes of the boss model (table `0x2D4E80`, pairs `{a, b}`): (2, 4), (6, 8),
  (10, 12), (15, 18), (20, 22), (24, 26), (28, 30), (32, 34). The upper segment model (id 0x1D) gets the
  matrix of node a, the lower segment model (id 0x1E) the matrix of node b; in both the "up" and "at" rows
  are multiplied by 1.5 (the segments are drawn 1.5 times thicker, same length). For leg 3 the matrix of
  node 18 is first multiplied by a rotation of (180, 180, 0) degrees (lower segment and spheres only).
- Leg armor sphere j of leg l: center = (-112 * j, 0, 0) transformed by the matrix of node b: three spheres
  of radius 64 in a row down the lower segment, from the knee (j = 0) toward the foot (the segment model is
  about 279 long in -x; the foot node is about 295 from the knee) [H for the formula, M for "knee" and
  "foot"]. In the walk pose at frame 0 the knees are 290..370 above the floor and 350..390 from the axis, the
  feet 3..150 above the floor and 350..560 from the axis, so mostly the j = 2 sphere is at shot height [M].
- Eye i: the flying eye model and the resting eye model are both placed at socket i every frame. The flying
  eye model's rotation is (x = -90, y = boss yaw, z = boss z rotation). The eye node position (hit sphere
  center) = position of skeleton node 1 of the flying eye model, read after the model update (one frame
  late). With the rest pose that is the socket itself.

### Each frame [H unless noted]

1. Body node state 0x13 (told to end): the clean-up of "Death" below, then the task ends.
2. Volume of the two eye loop sounds: `0x8CC` when not paused and dt > 0, else 0.
3. If paused (`0x18CE40`): only steps 12-14.
4. Maggot timer -= dt. Boss animation advanced by `rate * dt` (rate 0.1 while walking, 0.5 from the first
   arrival at an end until the next walk starts, 0.5 from the collapse on).
5. Hits on the body, by state (below).
6. Maggot timer <= 0: timer = 30, and if a Maggot model is free (`0x191A50(0x20)`), one Maggot is created
   (section 3) and sound 0x31 played. This runs in every state, the collapse and the collapsed phase
   included.
7. State machine (below).
8. Both eyes (below).
9. Legs: hits (below).
10. Lockout timers of all 11 B blocks and the hit flashes with the unscaled dt. The body's flash also
    switches the shell's material state (`0x14C6E0` / `0x18E910`), a leg's flash is applied to its two
    segment models.
11. Contact tests: `hdAsEnemyBodyHitPlayers(body node, damage 10)`, the same for both eye nodes with
    damage 40, and for all 24 leg armor nodes with damage 20 (nothing happens for a node with hit points
    <= 0, so a destroyed leg stops hurting).
12. Tint `0x18CE60(gauge, gauge max)` (redder as the gauge falls) on the boss model, the shell, the four
    eye models and the 16 leg segment models; white during the "off" half of a hit flash (the body's flash
    for body, shell and eyes; each leg's own flash for its segments).
13. Draw; body node position from node 1; one blob shadow of radius 600 (`2 * radius`) at (x, 1, z) of the
    body node; eye node positions; shell and leg matrices as above; all hit lists freed.
14. `EW + 0x6CA0` = 100; `EW + 0x6C9C` = body hit points + the eight legs' hit points; `EW + 0x6CA4` = body
    node position.

### Hit rules [H]

| Target | When | Rule |
|---|---|---|
| Body sphere (radius 300) | states 0xC, 0xD, 1 (and 0, never set) | `hdAsEnemySumHits(body node, B)` (0x18DCC0): hit effect, per-player lockout, combo + 1, combo time + 5, no sound; the sum is not used and is 0 anyway (node flag `0x8`). The body just absorbs shots |
| Body sphere | state 4 (collapse, 60 frames) | hit records are dropped unprocessed |
| Body sphere | state 5 | `hdAsEnemyTakeHitsPart(body node, body node, B)` (0x18DA30): flag `0x8` was cleared when the collapse began, so `hp -= damage * 0.3`, hit effect (size 1.25), combo + 1, combo time + 30, sound 0x49. Return 1: boss model and shell flash 3 times (`0x18E730(1.0, model, flash, 3)`). Return 2: death |
| Leg armor spheres | leg state 0, in every boss state | for j = 0, 1, 2 until one returns nonzero: `hdAsEnemyTakeHitsPart(armor node j, leg node, leg B)`: the records of the sphere are subtracted from the **leg's** hit points with the armor's resistance (50 %): `leg hp -= damage * 0.5`; lockout per player in the leg's B (shared by its three spheres); sound 0x49. Return 1: the leg's two segment models flash 3 times. Return 2: the leg dies |
| Eye spheres (radius 96) | always | flags `0x8`, no hit routine is called for them: they stop shots, nothing else. Not a missile target |
| Leg nodes themselves | - | flag `0x4`: never hit |

Leg death [H]: leg state 3 (final); the three armor nodes' hit points set to 0 (no more shots stopped [M:
the shared shot test skips dead nodes], no more contact damage); both segment models hidden; one
`VFXND_Mince` (kind 0x1D) at armor node 2 (the lowest sphere): texture = one of the two at `0x3DFE8C` chosen
at random, second texture `*0x3DFE80`, counts 0 / 6 / 8, sizes `1.25 * (8, 32, 32, 64, 96, 128)`, then 0.05,
0, 4.0, 1.25, colors (192, 192, 192, 255) (`0x191290` for id 0x1C) and (255, 0, 0, 192) (`0x191670`). The
leg's 200 points go to the player of the killing hit (inside `hdAsEnemyTakeHitsPart`), kill count + 1. Legs
never come back. The walk does not change as legs are lost: no speed, timing or pattern depends on hit
points, except the one switch to the collapse.

Collapse trigger [H]: in states 0xC, 0xD, 1 (and 0), each frame after the body's hit processing: if
`EW + 0x6C9C <= 0.3 * EW + 0x6CA0` (gauge <= 30, that is, every leg at 0; the gauge value is the one written
at the end of the previous frame): state 4, body node flag `0x8` cleared, animation mode once, blend (time
0.0333) to animation 1, rate 0.5, loop sound 0x3F started.

### States [H]

| State | Animation | What happens | Ends |
|---|---|---|---|
| 0xC walk (the start state) | 0 at 0.1 (after the first eye attack: blended in with time 1.0) | footstep sound 0x34 once each when the animation frame passes 2, 6, 7, 12, 15, 20, 23, 30, 36, 41, 48, 50, 55, 57, 66 (table `0x2D4990`, 15 floats; flags at `0x3E3570`). `pos += normalize(target - pos) * 2.0 * dt` (x and z; the speed is the stats speed) | when `dot(normalize(pos - target), reference) <= 0` (the target is reached or passed): pos = target, state 0xD, blend (1.0) to animation 3, rate 0.5; target and "other end" swap ((0, 0, 2000) <-> (0, 0, 0)); reference = normalize(pos - new target); turn fraction = 0; yaw0 = current yaw; yaw1 = `AngleWrap360(atan2(dx, dz))` toward the new target |
| 0xD turn | 3 at 0.5, looping | footstep sound 0x34 when the frame passes 0, 10, 20 (table `0x2D49D0`; flags at `0x3E3560`; 20 is the animation's length, so in practice 0 and 10 of every 40-game-frame loop [M]). fraction += `dt / 180`; yaw = yaw0 + fraction * (yaw1 - yaw0) | fraction >= 1 (180 frames) or yaw1 == yaw0: fraction = 1, state 1, blend (1.0) to animation 2; eye 0: delay 0, eye state 1; eye 1: delay 30, eye state 1 |
| 1 eyes out | 2 at 0.5, looping | stands; the eyes do their flight (below) | when both eye nodes are in state 0 again: state 0xC, blend (1.0) to animation 0, rate 0.1 |
| 4 collapse | 1 at 0.5, once (60 game frames) | nothing; eyes already out finish their flight | animation end (callback `0x16D9A0`): state 5, a `VFXND_ScatterSprite` burst (`0x142990`: sizes 320..480, 2..4, 8..16, 3.0, 1.0; 32 sprites; color (96, 96, 96, 160)) at the body node position, `CameraShake(0.5, 0, 30.0, 1.0, camera, 0)`, pad vibration `0x18CD60(30.0, 1.0, 0x7F, 0, 0)` |
| 5 collapsed | 1 held at its last frame | loop sound 0x3F stopped. Each eye in state 0 has its loop sound stopped. When both eyes are in state 0: pause -= dt (starts at 0); at <= 0: pause = 120, eye i gets delay `30 * i` and state 1, its two effects are told to end | death only |
| 3 | - | tested ("skip the state machine") but never set for the body | - |

Both sound-flag arrays are cleared by the animation-end callback `0x16D9A0` every time it runs, whatever the
state (so the footsteps repeat on every loop of the walk and of the turn) [H for the clearing, M that the
callback also runs at the wrap of looping animations, as in boss00].

Yaw: yaw 0 looks along +z (the first walk). At (0, 0, 2000) the new target is (0, 0, 0): yaw1 = 180; back at
(0, 0, 0): yaw1 = 0. So the boss always turns to face the stretch it is about to walk, and the eyes fly out
over that stretch [H / M, arithmetic].

One full cycle at dt = 1: 1000 (walk) + 180 (turn) + 448 (eyes: 30 delay + 418) = 1628 frames. The first
eye attack comes 1180 frames into the fight, with the boss standing on the players' start area.

### The eyes [H unless noted]

Per eye, its node state:

| Eye state | What happens | Ends |
|---|---|---|
| 0 at rest | its loop sound stopped; the resting model shown; effects told to end | set to 1 by the boss (state 0xD end, or state 5) |
| 1 waiting | delay -= dt | delay <= 0: loop sound 0x3C started (per eye), the flying model shown, the resting model hidden, state 8, blend (1.0) to animation `i + 1` (`eyeL` / `eyeR`), or `i + 3` (`eyeL2` / `eyeR2`) if the boss is in state 5; two effects attached to the eye node position: a `VFXND_TraceVEC3` ribbon (kind 8: texture `*0x3DFE78`, 1, 0x20 points, widths 64 / 32, 0, 0.1, 0, 1.0) and a `VFXND_DischargeSprite` glow (kind 9: texture `*0x3DFE80`, 1, 0x10 sprites, drift (0, 1, 0), 320, 512, -24, -32, 24, 32, 0, 2.0), both with colors (96, 255, 192, 255) -> (32, 128, 255, 0) |
| 8 flying | the flight animation advances at the sine rate above; the eye node follows node 1 of the model | animation end (callback `0x16D930`): state 0, blend to animation 0, flying model hidden |

In states 0 and 1 the resting eye looks around: with 5 % chance per frame a new target rotation x, z =
random -45..45 degrees; its rotation moves `0.2 * dt` of the difference per frame. Cosmetic.

Ground rule: if the eye node's y (from the previous frame) is <= its radius (96), the flying model's y is set
to `96 + (socket y - node y)`; that is, the sphere center is held at y = 96 instead of going below [M: read
as a clamp].

Damage: only the contact test of step 11: `hdAsEnemyBodyHitPlayers(eye node, damage 40)`, test distance
`13.5 + 0.9 * 96` = 99.9 from the sphere center, every frame, in every eye state (at rest the sphere is in
its socket some 400 above the floor, out of reach) [H / M].

Flight paths (node 1 of the eye model; file values (x, y, z) in the eye model's space). With the model
rotation (-90, yaw, 0) and `MatrixFromEulerDeg` applying x first, then y (0x146B50), a file point maps to:
side = x, forward = -y, height = z, and then world = socket + (side * cos(yaw) + forward * sin(yaw), height,
-side * sin(yaw) + forward * cos(yaw)) [M: the sign of the x rotation was chosen as the one RenderWare's
rotate gives; it is also the only one that brings the eye down to the floor, the file heights being -200 and
-300 against a socket height of about 260 to 425].

| Animation frame | Game frame | `eyeL`: side | forward | height | `eyeL2`: side | forward | height |
|---|---|---|---|---|---|---|---|
| 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| 8 | 62 | 120 | 801 | -295 | 407 | -171 | -200 |
| 16 | 104 | 313 | -78 | -296 | 269 | 333 | -200 |
| 24 | 136 | -420 | -41 | -297 | -292 | 240 | -200 |
| 32 | 163 | -181 | 1228 | -297 | -251 | -371 | -200 |
| 40 | 187 | 479 | 427 | -298 | 406 | -395 | -200 |
| 48 | 210 | -116 | -408 | -299 | 504 | 299 | -200 |
| 56 | 233 | -556 | 896 | -300 | -222 | 477 | -200 |
| 64 | 257 | 320 | 1631 | -300 | -489 | -266 | -200 |
| 72 | 284 | 374 | -286 | -301 | 264 | -630 | -200 |
| 80 | 316 | -615 | 11 | -302 | 724 | 123 | -200 |
| 88 | 357 | -190 | 2366 | -302 | -8 | 684 | -200 |
| 96 | 418 | 5 | 5 | -16 | -32 | 23 | -2 |

- `eyeL` / `eyeR` (walking phase): the eye drops to floor height within the first 4 frames (35 game frames)
  and runs four elongated loops: forward peaks 827, 1300, 1844, 2433 (frames 6.5, 33.8, 61.5, 89.5), rear
  peaks -301, -413, -512 (frames 20, 47.2, 75.2), sideways up to 690; it snaps back to the socket in the
  last 4 frames. `eyeR` has the opposite side sign, so the two eyes (30 game frames apart) cross each other.
  From the boss at z = 2000 facing -z the last loop reaches z = -433; from z = 0 facing +z it reaches z =
  2433. Since the height in the file (-300) is more than the socket is above y = 96, the eye spends the
  whole flight on the ground rule: sphere center at y = 96 [M, arithmetic].
- `eyeL2` / `eyeR2` (collapsed phase): a spiral around the socket axis at constant file height -200 (again
  the ground rule: y = 96), radius growing from about 365 to 735 over about three turns (one turn is about 33
  animation frames), the two eyes turning in opposite directions.

A port should read node 1's keys from the four files (116 keys each) rather than use this table.

### Death [H]

On return 2 from `hdAsEnemyTakeHitsPart` in state 5 (which has already added 300000 points to the player of
the killing hit and + 1 to the kill count): `EW + 0x6C98 = 1`, `EW + 0x6C9C = 0`; the eyes' effects are
stopped; `0x18D0C0(0x20)` sets state 0x13 on every Maggot (twice, once more in the clean-up); the three loop
sounds are stopped; after one yield the body node, both body models, the eye nodes and their four models,
the 8 leg nodes, 24 armor nodes and 16 segment models are released; the task ends. No death animation or
effect in this code (the demo shows it), as for boss00 and boss01. The Egg task is not told to end here.

## 3. Helpers

### Maggot (id 0x20, `Enemy29_boss02_Maggot_proc` 0x16AEE0) [H]

Spawn (boss task, step 6): `0x1917C0(0x20, template 0x2D4D60, stats 0x2D4AC0, animation 0, loop)`; node and
model position = the body node position with y = 100; rotation (0, random 0..360, 0); sound 0x31. One per 30
frames from frame 240 on, as long as one of the 20 pool models is free; so up to 20 alive.

Start: `0x18CEB0` (difficulty 3: hit points 0.001); B color 255, size 0.5; contact description damage 10.0;
model shown; its own turn factor `k` = random 0.01..0.03.

Each frame (not while paused): animation `1.0 * dt`; target dropped when dead or frozen (`0x18EC20`).

| State | Behavior |
|---|---|
| 0 | No target: take a **random** living active player (`0x18D620`) and stand still this frame. Else: yaw eases toward the player by `k * dt` of the difference (`0x18EDC0`); `pos += forward(yaw) * 5.0 * dt`; y = 100. Then `hdAsEnemyApplyHits`: a kill (any hit: 0.1 hit points, resistance 0) gives 200 points, the death effect, kill sound 0x37 (`0x1911D0` for id 0x20), combo, and state 0x11. If not killed: `hdAsEnemyBodyHitPlayers(node, damage 10)` (test distance `13.5 + 0.9 * 48` = 56.7); if it touched a player: state 0x11, `hdAsSePlay(0x37)` and a `VFXND_ScatterSprite` burst (kind 3, texture `*0x3DFE84`, 16 sprites, sizes `0.5 * (256, 320, 2, 4, 16, 32)`, color (255, 0, 0, 192)); no score |
| 0x11 | alpha -= `8 * dt`; at 0: state 0x12, the task cleans up (`0x18D8E0`) and ends |
| 0x13 | told to end (boss death): clean-up at once, no effect, no score |

Every frame, in both states: pushed out of other living enemies without flag `0x1` (`0x18D080` ->
`0x18F480`; every boss part and every egg has flag `0x1`, so in practice only out of other Maggots), wall
push as a sphere of `1.2 * radius` = 57.6 (`0x18D020`), lockout timers and flash, model position and
rotation = node's with y = 100, blob shadow of radius 48. Effect color for id 0x20: (140, 160, 16, 255).

The turn factor makes Maggots weak homers: 1 to 3 % of the angle error per frame at speed 5, so they curve in
wide arcs.

### Eggs (id 0x21, `Enemy30_boss02_Egg_proc` 0x16A8B0) [H]

One task for all eggs. Its own node: id set to 0x21, flags `0x1 | 0x2 | 0x4 | 0x20` (never hit, no missile
target). It allocates 80 records of 0x200 bytes. For each egg: a new task-less node with flags `0x1 | 0x20`,
template `0x2D4DEC`, stats "Boss02Egg", a new model instance made from model handle 5 (`boss02F`, `EW +
0x44`) and shown, B color 255, size 1.0, contact description damage 10.0 (**never used**: the task makes no
contact test), `0x18CEB0` (difficulty 3: hit points 0.001).

Positions: an 18-row by 14-column map of words at `0x2D4EC0` (row r, column c); every nonzero cell, in row
order, is an egg at **x = 150 * c - 1082, z = 150 * r - 300**; node y = 100, model y = 0. Exactly 80 cells
are set:

```
row  z      columns 0..13 (x = -1082, -932, ... 868)
 0   -300   . . X . . . . . . . . . X .
 1   -150   . X . X . . . . . . . X . X
 2      0   . . X . . . . . . . . . X .
 3    150   . . . X . . . . . . . X . .
 4    300   . . X . . . . . . . . . X .
 5    450   . . . X . . . . . . . X . .
 6    600   . . X . X . . . . . X . X .
 7    750   . X . X . X . X . X . X . X
 8    900   X . X . X . X . X . X . X .
 9   1050   . X . X . X . X . X . X . X
10   1200   . . X . X . X . X . X . X .
11   1350   . . . X . X . X . X . X . X
12   1500   . . X . X . X . X . X . X .
13   1650   . . . X . X . X . X . X . .
14   1800   . . X . X . X . X . X . X .
15   1950   . . . X . X . X . X . X . .
16   2100   . . X . X . . . . . X . X .
17   2250   . X . X . . . . . . . . . X
```

So: two columns of eggs along the side walls for z -300..600, and a full checkerboard band (300 apart in a
row, rows offset by 150) across the room for z 750..1950, with a gap in rows 16-17 where the players start
((-150, 2100) and (-15, 2100)). The band lies between the players and the far end of the boss's walk.

Per egg each frame (not while paused):

| Egg state | Behavior |
|---|---|
| 0 | `hdAsEnemyApplyHits(node, B)`: 10 hit points, resistance 0; a kill gives 200 points, the death effect (id color (32, 224, 224, 255)), kill sound 0x2F (`0x1911D0` for id 0x21), combo; then state 0x11. If the hit points changed: flash 3 times. Then `0x18F2E0(0, egg position)`: every active player nearer (3D) than its own radius (`P + 0x4C0`) to the egg center is moved out to exactly that distance, y kept: eggs are solid for players |
| 0x11 | alpha -= `8 * (int)dt` per frame; at 0: state 0x12, model hidden, effects stopped |
| 0x12 | gone for good (the node stays, with 0 hit points) |

Eggs never attack, never hatch and are not connected to the Maggots (which come from the boss). They do not
block the boss, the eyes or the Maggots (flag `0x1`), only players and their shots. With rows offset by 150
the diagonal gap between two eggs is 212 center to center, less than two player push radii, so the band has
to be shot open [M, arithmetic with the player radius 135 of logic_boss01.md].

The Opa-Opa [H]: the task also takes the one pool model of id 0x23 (`boss02H`, the Opa-Opa ship) and puts it
at egg 0's position (-782, 100, -300) with yaw 90 and scale 0.5. While egg 0 (row 0, column 2) has hit
points it stays that size, hidden inside the egg [M]; once egg 0 is destroyed its scale grows by `0.025 *
(int)dt` per frame to 1.5 (40 frames). It has no node, no collision, no pickup and no score: a visual Easter
egg [M].

End: the task runs until its own node gets state 0x13, then frees the 80 nodes and models and the Opa-Opa
model. Nothing in the boss code sets that state; it comes from the general "end all enemies" path [M].

### Callbacks [H]

- `0x16D9A0` (boss model animation end): clears the two sound-flag arrays; if the body is in state 4: state
  5, the burst, the shake and the vibration.
- `0x16D930` (flying eye model animation end): if the eye is in state 8: state 0, blend (1.0) to animation
  0, flying model hidden.

## 4. Start and end of the fight

- The boss task yields in a loop until `EW + 0x6C94` is nonzero, before it does anything; no boss model or
  node exists during the intro demo [H] (0x16B500). The Egg task does not wait: the eggs (and their player
  push) exist from the moment the room is set up [H] (0x16A8B0). The game-side set-up (camera limits 1800 /
  5000 from `hdAsCameraSetBossLimits` 0x18BE90, flag `0x1000`, music) is as for boss00.
- From its first frame the boss walks: there is no opening pause. The first Maggot comes after 240 frames.
- Gauge [H]: `+0x6CA0` = 100 for the whole fight. `+0x6C9C` = 100 at the start, rewritten every frame as
  body + legs: it falls by `0.5 * weapon damage` per leg hit down to 30 when the last leg dies, then by
  `0.3 * weapon damage` per body hit, and is set to 0 at the kill.
- Camera point `+0x6CA4` [H]: the body node position (skeleton node 1: about 250..275 above the floor while
  walking, 110 when collapsed), every frame, also while paused.
- End [H]: `+0x6C98 = 1` in the frame of the killing hit; no delay. Maggots end with the boss; eggs stay
  until the room is torn down.

## 5. Delta-morph (.dma) and UV animation files

None. `BOSSST02.FBC` has only `Model.fbc` and `Anm.fbc` in each of its nine character containers (no slot 3
`Dma.fbc`, no slot 4 `Uva.fbc`) [H, fbc_list.py], and neither routine calls the morph functions
(`0x18D570`, `0x14DE60`, `0x14C9A0`, `0x14C7C0`) [H]. A port needs neither RpDMorph nor UV animation for this
room.

## 6. Sounds and music

Records `{id, volume, pitch}` at `0x2D4960 + 12 * n` [H]; files from fbc_list.py on `SE_BANK3.FBC`.

| Record | Id | Volume / pitch | Bank 3 file | Use |
|---|---|---|---|---|
| `0x2D4960` | 0x34 (52) | 0x57F / 0x999 | `SE023.vag` | footstep: 15 per walk loop, 2 per turn loop |
| `0x2D496C` | 0x3C (60) | 0x8CC / 0xCCC | `SE031.vag` | loop, one voice per eye, from launch until the eye is back (`SeLoopRestart` 0x18CF40); volume forced to 0x8CC each frame, 0 while paused |
| `0x2D4978` | 0x31 (49) | 0x57F / 0x1000 | `SE020.vag` | Maggot spawned |
| `0x2D4984` | 0x3F (63) | 0xAFF / 0x1000 | `SE034.vag` | loop from the start of the collapse (state 4) to the first frame of state 5 (60 frames) |
| `hdAsSePlay(0x49)` | 0x49 (73) | - | `SE044.vag` | a shot damages a leg or the collapsed body |
| `hdAsSePlay(0x37)`, `0x1911D0` | 0x37 (55) | - | `SE026.vag` | Maggot bursts on a player; Maggot shot |
| `0x1911D0` | 0x2F (47) | - | `SE018.vag` | egg destroyed |

Music (`0x15CF50`, table `0x3A0820`) [H]: fight = track stage + 7 = 9 = `BGM09.wav`; 0x15 `JGL07.wav` on the
way in; 0x14 `JGL03.wav` once `+0x6C98` is set.

## 7. Other things a port needs

- Effect kinds by name (table `0x2D3230`, 48-byte records) [H]: 3 `VFXND_ScatterSprite` (collapse burst,
  Maggot burst), 8 `VFXND_TraceVEC3` and 9 `VFXND_DischargeSprite` (flying eye), 0x1D `VFXND_Mince` (0x1284C0;
  leg destroyed), plus the shared hit and death effects.
- Camera shake and pad vibration: once, at the end of the collapse: `CameraShake(0.5, 0, 30.0, 1.0)`,
  `0x18CD60(30.0, 1.0, 0x7F, 0, 0)` [H] (0x16D9A0). Nothing else shakes; no screen flash.
- Effect colors (`0x191290`) [H]: ids 0x1C-0x1F (192, 192, 192, 255); 0x20 (140, 160, 16, 255); 0x21
  (32, 224, 224, 255). Second color for all (`0x191670`): (255, 0, 0, 192).
- Models [H] (rwchar.py / rwps2.py): `boss02A.dff` 200 vertices, 368 triangles, 36 bones (texture
  `Boss3_Texture1`); `boss02B.dff` 40 / 76, rigid, x -144..-9; `boss02C.dff` 80 / 156, rigid, x -279..100;
  `boss02D.dff` and `boss02I.dff` spheres of radius 60 (58 / 112 and 66 / 112), 2 nodes; `boss02E.dff` 87 /
  136, 10 bones (texture `B03_tama`); `boss02F.dff` 20 / 30, rigid, radius 100, y 3..174 (texture
  `map03_11`); `boss02G.dff` 1162 / 1616, rigid, 3 nodes, x, z +-278, y -110..102 in its own space;
  `boss02H.dff` three pieces, 4 nodes. Textures in `boss02Tex.rp2`: `map03_11`, `map03_11S`, `B02_01`,
  `B02_02`, `B02_03`, `eyeH`, `eye`, `Boss3_Texture1`, `opaopa`, `B03_tama`.
- Skeleton nodes used: boss 1 (body sphere, shell matrix) and the 16 leg nodes of table `0x2D4E80`; shell 1
  and 2 (eye sockets); eye model 1 (the eye itself).
- Draw list of the boss: skeleton model A, shell G, 8 x (B + C) while the leg lives, per eye either I (at
  rest) or D (flying). One shadow (radius 600) for the body; none for legs or eyes.
- Room [H] (`BSTAGE02.FBC`, only `MapModel.fbc`): `as_map02b.rp2` (1 section of 932 vertices / 944
  triangles, 2 textures), `as_map02bcoli.rp2` (walls, 162 triangles, x -1281.9..1281.9, z -1061.2..3061.2,
  y up to 457.2) and `as_map02bcoli2.rp2` (floor, 32 triangles, x -1070..1070, z -840.2..2840.2, y 0.5..4.6).
  The room is long in z; the boss's walk (z 0..2000 on the center line) and the eye sweeps (to z = -433 and
  2433, 690 to the sides of the center line) stay inside it; the boss and the eyes have no wall test or
  clamp [H].
- Players start at (-150, 2100) (player 1 at +135 x), 100 units beyond the far end of the boss's first walk.
- Difficulty: nothing but the one-hit rule (0.001 hit points) for Maggots and eggs in difficulty 3. Time
  bonus and result as in boss00.
- The enemy time scale multiplies everything except the hit lockout and flash timers. The egg fade and the
  Opa-Opa growth use the integer part of dt.

## Not determined

- Whether the spawner puts the placement position into the boss model (assumed; the record is all zeros
  anyway), and the model's start yaw (assumed 0, facing +z).
- The sign of the eye model's -90 degree x rotation and of the yaw in the world mapping of the flight paths
  (chosen as described; the file data and the ground rule fit only this reading). Exact socket positions
  come from the animation and the shell's node matrices; the numbers given are for one frame.
- The ground rule's exact effect (it uses the node position of the previous frame); read as "sphere center
  not below y = 96".
- Whether the animation-end callback runs at every wrap of a looping animation (needed for the footsteps to
  repeat), as assumed in boss00.
- Whether a hidden flying-eye model still updates its node matrix (so the resting eye's sphere sits in the
  socket), and whether nodes with 0 hit points (dead leg armor, dead eggs) still stop shots.
- Heights of the leg spheres against the players' shot height through the walk cycle; which legs are easiest
  to hit.
- What sets state 0x13 on the Egg task's node, and whether surviving eggs are visible during the end demo.
- Whether the Opa-Opa can be seen through the egg before egg 0 breaks, and whether anything else reacts to
  it (nothing in these three routines does).
- Words `B + 0x58` = 160.0 and `B + 0x5C` = -1.0 set by the Maggot; stats word `+0x10` (0x1E, 1); type-table
  word `+0x24` = 0xC800 of the Egg record.
- What the shell flash calls `0x14C6E0` / `0x18E910` do to the materials, and the looks of `VFXND_Mince` and
  the other effects; only parameters were read.
- Whether sounds 0x3C and 0x3F loop by themselves (VAG loop flags).
- Why `boss02G.anm` (60 frames) and `boss02H.anm` (16 frames) exist; this code never advances them. The
  demos were not searched.

## Proposed names

```
0016b500	Enemy25_boss02_proc	whole boss: body + shell + 8 legs (24 armor nodes) + 2 eyes; spawns Maggots
0016aee0	Enemy29_boss02_Maggot_proc	homing crawler, dies on touch (id 0x20)
0016a8b0	Enemy30_boss02_Egg_proc	80 eggs in the grid of 0x2D4EC0 + the Opa-Opa model (id 0x21)
0016d9a0	hdAsBoss02AnimEnd	clears the footstep flags; state 4 -> 5 with burst, shake, vibration
0016d930	hdAsBoss02EyeAnimEnd	eye state 8 -> 0, animation 0, flying model hidden
0018d160	hdAsEnemyPartInit	(part, node, pool id or 0, template, stats) fills a 0xBC-byte part
0018f2e0	hdAsPlayersPushOutOfSphere	(extra radius, center) players moved out to radius + extra, y kept
00192f70	hdAsEnemyPoolsBuild	(EW + 0x20, boss flag) pool entries from table 0x2D3DF0 / 0x2D3E10 [stage]
0014e0e0	ModelInstanceNew	(model object, model handle, 0) new instance of a loaded model
00146680	AngleToPointDeg	(add, from, to) atan2(dx, dz) in degrees + add
00117460	sin	library sine (double)
001284c0	VFXND_Mince	effect kind 0x1D
```

---

Part of the [MiSTer Boomer Shooter Collection](../../../README.md).
This project was developed with the assistance of AI.
