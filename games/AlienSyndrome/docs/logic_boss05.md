# Alien Syndrome (PS2): the stage 5 boss room (boss05)

How the sixth boss fight works, read from the decompiled listing (`data/ghidra/annotated`), the tables in
`AS.ELF` and the unpacked files. Same conventions as [logic_boss00.md](logic_boss00.md),
[logic_boss01.md](logic_boss01.md), [logic_boss02.md](logic_boss02.md), [logic_boss03.md](logic_boss03.md)
and [logic_boss04.md](logic_boss04.md), which describe everything shared (enemy ids, placement and pool
tables, parts / nodes / block B, the three hit functions, `EW + 0x6C94 / 0x6C98 / 0x6C9C / 0x6CA0 / 0x6CA4`,
sound ids = slots of `SE_BANK3.FBC`): **[H]** the code or data shows it directly, **[M]** mechanics shown and
meaning inferred, **[L]** a guess that fits; `(0x......)` is the function a claim comes from. "dt" is about
1.0 per 1/60 s frame (times the enemy time scale `EW + 0x6C90`). All speeds and timers are per 1/60 s frame;
animation frames are on the 24-per-second timeline of the files. Everything marked [H] was read in the
listing or dumped from the ELF / files. The calls whose arguments the listing drops (animation indexes, the
yaw calls, the wall test of the helper) were read in the raw MIPS code with the small disassembler of the
boss03 work; the listing and the MIPS agree everywhere else. Positions of skeleton nodes were computed from
the `.anm` files with `rwchar.py`'s posing code and multiplied by the model scale 0.95. Nothing here was
verified by running the game.

The boss ("Boss05") is a four-legged creature about 500 wide and 430 tall with a pulsating flesh cover on
its back. It repeats a fixed list of five actions: **jump, vomit, jump, drop helpers, walk**. Its body
takes almost no damage; it has two weak points that only count during certain actions: a spot on the back
cover (while it crouches before a jump and while it drops helpers) and the mouth (while it vomits). Three
routines: `Enemy50_hdAsBoss05Proc` (0x177CB0, the boss and its 12 parts), `hdAsBoss05VomitProc` (0x176660,
a task the boss starts: the vomit blobs and puddles) and `Enemy52_hdAsBoss05ZakoProc` (0x177210, one task
per helper "Boss05_zako", a small kamikaze creature).

## What a port needs

### Numbers

| Item | Value |
|---|---|
| Boss | id 0x35; model scale 0.95; starts at (0, 0, -320), yaw 0 (facing +z, toward the players); x and z clamped to -1024..1024 |
| Hit points | 100 (max 100), all difficulties; resistance 40 %; score 600000 |
| Body sphere | radius 300 at skeleton node 1 (y about 190 standing); shots on it and on the 8 leg spheres (radius 64) take `weapon damage * 0.6 * 0.01` off the hit points |
| Weak point "back" | sphere radius 192 at node 1 + (160, 160, 64): takes `weapon damage * 0.6`, only during the jump crouch (120 frames) and the helper drop (176 frames) |
| Weak point "mouth" | sphere radius 96 at node 0x37 + (-32, 48, 0): takes `weapon damage * 0.6`, only during the vomit (304 frames) |
| Speed-up | at hit points <= 50 the boss task runs at `dt * (1.5 - hp / 100)`: 1.0 at 50, 1.5 at 0 |
| Action order | jump, vomit, jump, helper drop, walk, then again from the start; fixed, no random choice |
| Jump | crouch 120 frames, then a 60-frame arc of height 640 to a **random point** in x, z = -1024..1024, landing turned toward the nearest player; landing animation 24 frames; no damage other than contact |
| Vomit | 304 frames; during animation frames 45..140 (game frames 90..280) one blob every 2 frames from the mouth, in a 90 degree fan ahead; each lands after about 30..50 frames 430..940 from the mouth and becomes a puddle: damage 40 to players within `67.5 + 0.4 * size` (size 285..470 and growing 1..3 per frame) for 135..180 frames |
| Helper drop | 176 frames; up to 5 helpers, one every 24 frames from game frame 20 on, thrown to the boss's +x side |
| Walk | toward the nearest player at 5 per frame for 240 frames (yaw eases by 2 % of the difference per frame); if the player is more than 90 degrees off: first a 48-frame turn on the spot, then only 48 frames of walking |
| Contact damage | 20, all the time: body `13.5 + 0.9 * 300` = 283.5 (3D, from node 1), back spot 186.3, mouth 99.9, each leg sphere 71.1 |
| Helper (Boss05_zako) | id 0x37, radius 80, hit points 10, resistance 0, speed 6, score 200; lands, then chases the nearest player and explodes on touch: damage 25 within 80 (3D from y = 64: 48 on the floor); can only be shot after it has landed; pool of 15 |
| Boss gauge | max `EW + 0x6CA0` = 100; current `EW + 0x6C9C` = boss hit points |
| Camera point | `EW + 0x6CA4` = world position of skeleton node 1 (the body; it rises with the jump) |
| Death | hit points <= 0: `EW + 0x6C98 = 1` in the same frame, all helpers told to end, everything released; 600000 points when the last hit was on a weak point |
| Sounds (bank 3 slots) | 0x35 jump take-off, 0x1F landing, 0x31 helper thrown, 0x2F vomit blob, 0x3D blob lands, 0x3A helper killed, 0x49 hit |
| Music | track 12 = `BGM08.wav` during the fight (stage + 7); `JGL07.wav` before, `JGL03.wav` after, as in boss00 |

### Sequence

1. Boss phase as in boss00: `BOSSST05.FBC` is loaded, the pools are built, the one placement record (id 0x35)
   starts the boss task. The task does nothing until the intro demo has set `EW + 0x6C94`; then it builds
   the boss (12 parts) and starts the vomit task.
2. The players start at (-150, 1000) and (-15, 1000); the boss stands at (0, -320) facing them.
3. Jump: the boss crouches for 2 seconds (back weak point open), leaps to a random place in the middle
   2048 x 2048 of the room and lands facing the nearest player (screen flash, camera shake, dust).
4. Vomit: it stays where it landed and sprays green blobs in a fan in front of it for about 3 seconds
   (mouth weak point open for the whole 5-second animation); the puddles stay dangerous for 2 to 3 seconds
   each.
5. Jump again (as 3).
6. Helper drop: it squats for 3 seconds and throws up to five helpers to its right (back weak point open).
   The helpers bounce, then run at the nearest player and burst on contact.
7. Walk: it walks at the nearest player for 4 seconds (or turns for 0.8 s and walks 0.8 s). No weak point
   is open. Then 3 again.
8. Under 50 hit points everything in the boss task speeds up, to 1.5 times at the end (blobs and helpers
   keep their normal speed).
9. Hit points at 0: `+0x6C98 = 1`, helpers and vomit end with the boss. `hdAsGameUpdate` then runs demo 3 as
   for boss00.

## 1. Room set-up

### Tables [H]

- Placement table `0x2D3E50[5]` = `0x3A1860`: one record, then the end marker 0x3C:

| Record | Id | Position | Rotation | Words 8-10 | Starts |
|---|---|---|---|---|---|
| `0x3A1860` | 0x35 | (0, 0, 0) | 0, 0, 0 | 1.0, 1.0, 1.0 | `Enemy50_hdAsBoss05Proc` |

  The routine never reads the record: it sets its own start position (0, 0, -320).
- Model pool table `0x2D3E10[5]` = `0x3A1400` (16-byte records `{id, count, 0, 0}`, in model order; stage
  6's table starts right after the third record, at `0x3A1430`, with id 0x38):

| Model index | Id | Instances | Model (container order of `BOSSST05.FBC`) | Used as |
|---|---|---|---|---|
| 0 | 0x35 | 1 | `boss05A.fbc`: `boss05A.dff` (skinned, 58 bones), `boss05A_00..07.anm` | the boss |
| 1 | 0x36 | 1 | `boss05B.fbc`: `boss05B.dff` (not skinned, delta-morph), `boss05B.anm`, `boss05B.dma` | the flesh cover on the boss's back, part 1 |
| 2 | 0x37 | 15 | `boss05C.fbc`: `boss05C.dff` (skinned, 23 bones), `boss05C.anm` | the helpers (Boss05_zako) |

Container order (fbc_list.py on `data/AS/DATA/AS/ENM/BOSSST05.FBC`): slot 0 `boss05Tex.rp2`, slot 1
`boss05A.fbc`, slot 2 `boss05B.fbc`, slot 3 `boss05C.fbc`; inside each slot 0 `Model.fbc` and slot 1
`Anm.fbc`; only `boss05B.fbc` also has slot 3 `Dma.fbc`; no slot 4 `Uva.fbc` anywhere [H].

- Type table `0x3A26E0` (0x30-byte records) [H]: index 50 (id 0x35) = `hdAsBoss05Proc` 0x177CB0; index 51
  (id 0x36) is all zero: a model pool and the id of a task-less part; index 52 (id 0x37) =
  `hdAsBoss05ZakoProc` 0x177210 (word `+0x24` zero for all). The vomit routine is not in the table; it is
  started with `TaskCreate(0x176660, priority 0x7FFF, 0x8000, stack 0x2000, "hdAsBoss05VomitProc")`
  (name at `0x3A18E0`).

### Templates and stats [H]

Template = 0x8C bytes (only id and radius nonzero); stats = 0x38 bytes.

| Kind | Template / stats | Name | Id | Radius | Hit points | Max | Speed | `+0x24` | `+0x28` | Resistance % | Score | Word `+0x10` |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Boss | `0x2D5840` / `0x2D57D0` | "Boss05" | 0x35 | 300 | 100 | 100 | 5 | 1.0 | 10.0 | 40 | 600000 | 0x3C |
| Helper | `0x2D58CC` / `0x2D5808` | "Boss05_zako" | 0x37 | 80 | 10 | 10 | 6 | 1.0 | 10.0 | 0 | 200 | 0x1E |

Used: radius, hit points, max, speed, resistance, score. `+0x24`, `+0x28` and word `+0x10` are not read by
these routines. Difficulty [H]: nothing varies; `0x18CEB0` is not called by any of the three routines.

### Skeleton node tables [H]

- `0x2D5960` (boss model), 15 entries: [0] 1 (the body: hit sphere, camera point, mount of the back cover);
  [1] 0x37 (the mouth: vomit origin, mouth weak point, three drool strands); [2] 0x22 (on the back, +x side:
  where helpers come out, one drool strand); [3..5] 0x27, 0x28, 0x29; [6..8] 0x2D, 0x2E, 0x2F; [9..11] 0x2A,
  0x2B, 0x2C; [12..14] 0x24, 0x25, 0x26 (the four legs, three nodes each, top to bottom).
- `0x2D59A0`, 10 entries {2, 1, 4, 5, 7, 8, 0xA, 0xB, 0xD, 0xE}: for parts 2..11 the index into the table
  above (the first two are not read; parts 2 and 3 use fixed offsets instead). So the leg spheres sit on
  nodes 0x28, 0x29 (front, +x), 0x2E, 0x2F (front, -x), 0x2B, 0x2C (rear, +x), 0x25, 0x26 (rear, -x).
- `0x2D59D0`, 4 records {node table index, offset vec3}: {1, (20, 0, 10)}, {1, (10, 0, 0)}, {1, (20, 0,
  -10)}, {2, (60, 0, 0)}: where the four drool effects hang (three at the mouth, one at node 0x22).

Node positions in boss space, standing (animation 0 frame 0, scale 0.95 applied) [M, computed]: node 1 (0,
190, 0); node 0x37 (0, 295, 345); node 0x22 (198, 388, 15); feet 0x29 (259, 25, 297), 0x2F (-259, 25, 297),
0x2C (258, 29, -280), 0x26 (-258, 29, -280); knees 0x28 (223, 133, 207), 0x2B (210, 165, -275) and mirrored;
back weak point (152, 342, 61); mouth weak point (0, 345, 323). Skinned bounds x -249..248, y 82..432, z
-267..346.

### What the boss task builds (0x177CB0) [H]

After `EW + 0x6C94` becomes nonzero: 12 parts of 0xBC bytes (layout as in boss00). Node flags
(logic_enemies_stage0.md): `0x1` not an obstacle for other enemies, `0x2` not a missile target, `0x4` cannot
be hit, `0x8` takes no damage.

| Part | Node | Radius | Flags at start | Contact damage (B `+0x64`) | Position each frame | Set-up |
|---|---|---|---|---|---|---|
| 0 body | the task's own node, id 0x35, pool model 0x35 | 300 | `0x1 \| 0x2` | 20 | world position of node 1 | E and model position (0, 0, -320); model scale 0.95; model shown (`0x18D5C0`), animation 5 set (replaced in the first frame), animation-end callback `0x179D70`; B color 255, size factor 1.5 |
| 1 back cover | new node (`0x191720`), id 0x36, pool model 0x36, Boss05 template and stats | 0 | `0x1 \| 0x2 \| 0x4 \| 0x8` | 10 | never set (stays at the origin) | model scale 0.95; model flag `0x10` (model `+8`) cleared; model shown; delta-morph switched on, looping (`0x18D570`); B color 255, size factor 1.5. Each frame the model's matrix (model `+0x30`, 16 words) is copied from the world matrix of boss node 1 |
| 2 back weak point | new node, no model, template and stats copied from Boss05 (id 0x35) | 192 | `0x1 \| 0x8` | 20 | node 1 matrix applied to (160, 160, 64) | B color 255, size factor 1.5 |
| 3 mouth weak point | the same | 96 | `0x1 \| 0x8` | 20 | node 0x37 matrix applied to (-32, 48, 0) | the same |
| 4..11 legs | the same | 64 | `0x1 \| 0x2` | 20 | world position of nodes 0x28, 0x29, 0x2E, 0x2F, 0x2B, 0x2C, 0x25, 0x26 | the same |

Each of the 12 nodes has its own copy of the stats (hit points 100, resistance 40); only the body node's hit
points are ever changed. Then: a 0x48-byte block of state variables (target, target point, start point,
destination, timers, yaws), the vomit task (parameter block {vomit-on flag, boss node}), the action counter
= 1, the helper counter = 0, and four drool slots {effect, position, on flag, timer} with timers
`(2 + random 0..1) * 60` = 120..180.

### Animations [H] (rwchar.py anim; lengths in 24-per-second frames; the boss plays at `0.5 * dt'` per game frame)

| Model | Index: file | Frames | Game frames | Used for |
|---|---|---|---|---|
| boss | 0: `boss05A_00.anm` | 48 | 96 | standing (state 0), looping; set at the end of the walk and by the callback after landing, vomit, helper drop |
| boss | 1: `boss05A_01.anm` | 12 | 24 | jump crouch (state 0xE), mode once, held at its last frame (body from y 190 down to 31) for the rest of the 120 frames |
| boss | 2: `boss05A_02.anm` | 48 | 96 | in the air (state 0xF), mode once; only its first 60 game frames are seen (legs tucked up by frame 15) |
| boss | 3: `boss05A_03.anm` | 32 | 64 | walk (state 0xD), looping |
| boss | 4: `boss05A_04.anm` | 24 | 48 | turn on the spot (state 0xC) |
| boss | 5: `boss05A_05.anm` | 152 | 304 | vomit (state 1); blobs while the frame is > 45 and < 140; the head (node 0x37) goes down and forward to (54, 125, 451) at frame 45, forward to (30, 204, 526) at 70, up to (0, 444, 548) at 100 and back to (0, 405, 359) at 140 |
| boss | 6: `boss05A_06.anm` | 88 | 176 | helper drop (state 8); helpers while the frame is > 10; the body squats to y 107..135, node 0x22 at about (246..273, 224..260, 23) |
| boss | 7: `boss05A_07.anm` | 12 | 24 | landing (state 0x10), mode once: from the crouch (body y 107) back up to standing |
| back cover | 0: `boss05B.anm` | 48 | - | one node; set by `0x18D5C0`, never advanced by this code; the motion is the delta-morph (section 5) |
| helper | 0: `boss05C.anm` | 48 | 16 | the only animation, looping at `3.0 * dt` per game frame |

Animation step [H]: `0x14C0D0(0.5 * dt', boss model, layer 0)` and the same for layer 2 (the morph layer,
which the boss model does not have) every frame.

## 2. The boss (0x177CB0)

### Position, yaw, model [H unless noted]

- Model position (x, y, z): the boss's place on the floor; y is 0 except in the jump. After the state
  machine x and z are clamped to -1024..1024 every frame. No wall or player test moves the boss.
- E position of the body node (hit sphere center, camera point) = world position of skeleton node 1, written
  at the end of every frame (so it is one frame behind the model).
- Yaw (E `+0x18`, degrees; 0 looks along +z); model rotation = E rotation, every frame.
- Time step dt' [H]: `dt` while hit points > max / 2 (50); else `dt * (1.5 - (0.5 / 50) * hp)`. It drives the
  state machine, the boss animation and the drool timers. The vomit task and the helpers use the plain dt.

### Each frame [H]

1. Node state 0x13 (told to end): the clean-up of "Death" below.
2. If paused (`0x18CE40`): only steps 8-12.
3. dt' as above; animation steps.
4. Body hits: `sum` = `hdAsEnemySumHits(node, B)` over parts 0, 1 and 4..11 (the body, the cover - which
   cannot be hit - and the 8 leg spheres); `hp -= sum * 0.01`. If `hp <= 0`: `EW + 0x6C98 = 1`.
5. Weak points: `hdAsEnemyTakeHitsPart(part 2 node, body node, B of part 2)` and the same for part 3. A
   return of 2: `EW + 0x6C98 = 1`; a return of 1: the boss model and the back cover flash 3 times
   (`0x18E730(1.0, model, flash record of part 0, 3)`).
6. If `EW + 0x6C98 == 1`: `EW + 0x6C9C = 0` and the clean-up of "Death".
7. The target is dropped when dead or frozen (`0x18EC20`). State machine (table below). Clamp of x and z.
8. Model rotation; tint `0x18CE60(hp, max)` (redder as hit points fall) on the boss model and the back
   cover, alternating with white during a hit flash; both drawn (`0x18EB10`); blob shadow
   `hdAsShadowRequest(2 * radius = 600, (model x, 1, model z))`.
9. Part positions (table above) and the four drool positions (node matrix applied to the offset).
10. Drool (not while paused; cosmetic), per slot: off timer -= dt' (120..180 frames); at 0, unless the boss
    is in the air (state 0xF): on for `(5 + random 0..3) * 60` = 300..480 frames with a `VFXND_Slaver`
    effect (kind 0x1E, through `0x142830`: length 32..40, 0, 0.00002..0.0005, width 16..64 twice, 2.0, fade
    2..3 s, texture `*0x3DFE80`, 1, 0x18 points, following the slot position, its time step = dt'; colors
    (64, 255, 32, 255) -> (64, 255, 32, 32)); the three mouth strands also start one `VfxWallSparks(24, 32,
    0, 0, 4, 16, 0.2..0.75, 0.05, 0, -1, 1, 8 sprites)` along the boss's forward direction in the same
    colors. When the on timer runs out the effect is told to end and the slot waits 120..180 frames again.
11. `hdAsEnemyBodyHitPlayers(node, B + 0x60)` for all 12 nodes (also while paused): every active, living
    player with invulnerability timer <= 0 and 3D distance to the node < `0.1 * 135 + 0.9 * radius` gets a
    hit record of the part's contact damage (20; 10 for part 1).
12. Hit flash (`0x18E600`, mirrored onto the back cover model) and lockout timers (`hdAsEnemyTimers`) with
    the unscaled dt; all 12 hit lists freed; E position = node 1 position; `EW + 0x6CA0` = max hit points
    (100); `EW + 0x6C9C` = hit points; `EW + 0x6CA4` = E position.

### Hit rules [H]

| Target | When | Rule |
|---|---|---|
| Body sphere (radius 300) and 8 leg spheres (radius 64) | always | `hdAsEnemySumHits` (0x18DCC0): per-player lockout, hit effect (size 1.5), combo + 1, combo time + 5, no sound, no flash; `hp -= damage * (1 - 0.40) * 0.01`: a 0.6 % trickle |
| Back weak point (radius 192) | node flag `0x8` clear: states 0xE (jump crouch) and 8 (helper drop) | `hdAsEnemyTakeHitsPart` (0x18DA30): `hp -= damage * 0.6` (the part's own resistance copy, 40) on the **body's** hit points, hit effect, per-player lockout, combo + 1, combo time + 30, sound 0x49, flash; the killing hit gives the body's score 600000 and kill count + 1 |
| Mouth weak point (radius 96) | node flag `0x8` clear: state 1 (vomit) | the same |
| Either weak point | flag `0x8` set (all other states) | the sphere still stops shots: lockout, combo + 1, combo time + 30, but no damage, no hit effect, no sound (0x18DA30 tests the flag) |
| Back cover (part 1) | never | flags `0x4 \| 0x8`, radius 0 |

- Flag changes [H]: state 0 sets `0x8` on both weak points every frame it runs; the back opens (`&= ~0x8`)
  when a jump crouch or the helper drop starts and closes when the leap starts (the helper drop's stays open
  until state 0 runs again, the frame after its animation ends); the mouth opens when the vomit starts and
  closes when state 0 runs again.
- The two weak points are missile targets (flag `0x2` cleared at set-up) even while closed; the body and
  legs are not (flag `0x2`). Nothing has flag `0x1` clear, so helpers and other enemies are not pushed away
  by the boss.
- 100 hit points at 0.6: 167 weapon damage on open weak points kills it; the body alone would need 16667.
- If the trickle of step 4 brings the hit points to 0, the fight ends without the 600000 points and without
  the kill count (only `hdAsEnemyTakeHitsPart` adds them) [H].
- A weak point is a sphere fixed to a skeleton node, so it moves with the animation: the back spot is at
  about (169, 159, 71) in boss space when crouched for the jump and (189..197, 188..227, 67) during the
  helper drop, instead of (152, 342, 61) standing; the mouth spot goes from (64, 147, 500) at vomit frame 45
  to (0, 475, 503) at frame 100 [M, computed].

### States [H]

The state is the body node's state word. `p`, `rate` are two floats of the state block. "End" = animation-end
callback `0x179D70` (it must also run when a looping animation wraps: states 1 and 8 are left only through
it and their animations are still in loop mode [M]).

| State | Animation | What happens | Ends |
|---|---|---|---|
| 0 choose (start state) | 0 (5 before the first action) | target = `hdAsEnemyNearestPlayer(E position)`; flag `0x8` set on both weak points. With no player: nothing more. Else: target point = player position; start = model position; target yaw = `YawToward(model position, target point)` (0x146680: atan2(dx, dz) in degrees); start yaw = yaw; rate = 1 / 48; p = 0; then the action by the counter (below) and counter = (counter + 1) mod 5 | the same frame |
| 0xE jump crouch | 1, once | p += dt' | p >= 120: animation 2, once; state 0xF; back weak point closed; destination = (random -1024..1024, 0, random -1024..1024); start = model position; target = nearest player; aim point = its position, or the destination with no player; target yaw = `YawToward(destination, aim point)`; start yaw = yaw; rate = 1 / 60; height = 640; p = 0; `ScreenFadeOn` (0x1435B0), `ScreenFadeStart(120, (255, 255, 255, 224), (255, 255, 255, 0), 0)` (0x1435D0); sound record `0x2D578C` (id 0x35) |
| 0xF in the air | 2, once | p += dt' / 60 (max 1); model position = start + (destination - start) * p; model y = `640 * sin(pi * p)`; yaw = start yaw + (target yaw - start yaw) * p, wrapped to 0..360 (the plain difference, not the short way round: it can spin almost a full turn) | p >= 1 (the position is still set that frame): animation 7, once; state 0x10; `CameraShake(0.5, 0, 30.0, 1.0)`; pad vibration `0x18CD60(30.0, 1.0, 0x7F, 0, 0)`; sound record `0x2D5798` (id 0x1F, volume 0x1FFF, pitch 0x400); dust effect (below) |
| 0x10 landing | 7, once | nothing | End (24 game frames): state 0, animation 0, loop |
| 1 vomit | 5 | vomit-on flag = 1 while the animation frame is > 45 and < 140, else 0 | End (304 game frames): state 0, animation 0, loop |
| 8 helper drop | 6 | while the animation frame is > 10: spawn timer -= dt'; at <= 0: timer = 24 and one helper is thrown if the conditions below hold | End (176 game frames): state 0, animation 0, loop |
| 0xC turn | 4 | p += dt' / 48 (max 1); yaw = start yaw + AngleDiff(target yaw - start yaw) * p (`0x1467B0`, the short way) | End (48 game frames): state = 0xD, animation 3, loop (p is 1 by then and the rate still 1 / 48, so the walk lasts 48 frames) [M for the timing] |
| 0xD walk | 3, loop | with a target: target point = player position, target yaw = `YawToward(model position, target point)`; yaw += AngleDiff(target yaw - yaw) * 0.02 * dt'; model position += forward(yaw) * 5.0 * dt' (the speed field); p -= rate * dt' | p <= 0: animation 0, state 0 |

Actions chosen in state 0 by the counter (it starts at 1) [H; animation indexes from the MIPS code]:

| Counter | Action | Set-up |
|---|---|---|
| 1 | jump | animation 1, once; state 0xE; back weak point open |
| 2 | vomit | animation 5; state 1; vomit-on flag = 0; mouth weak point open; `ScreenFadeOn`, `ScreenFadeStart(300, (255, 255, 255, 224), (255, 255, 255, 0), 0)` |
| 3 | jump | exactly as counter 1 |
| 4 | helper drop | spawn timer = 0; helper counter = 0; animation 6; state 8; back weak point open |
| 0 | walk | d = AngleDiff(target yaw - yaw). \|d\| <= 90: animation 3, loop; state 0xD; p = 1.0; rate = 1 / 240 (240 frames, 1200 units). \|d\| > 90: animation 4; state 0xC, next state 0xD |

Notes:

- Timeline at dt' = 1 [M, arithmetic]: jump 1 + 120 + 60 + 24 = 205; vomit 305; jump 205; helper drop 177;
  walk 241 or 97: one round is 1133 (or 989) frames, about 19 seconds; divide by dt' under 50 hit points.
- Weak-point time per round at dt' = 1: back 120 + 120 + 176, mouth 304.
- Nothing depends on hit points except dt'. There is no phase change and no random choice other than the
  jump destination, the helper spread and the vomit blobs [H].
- The jump is not aimed: the destination is uniform in the 2048 x 2048 square around the room center. The
  body's contact sphere leaves the floor with it (node 1 up to about 950 high); only where the feet come
  down (leg spheres, test distance 71.1) and where the crouched body settles can a player be touched [M].
- Landing dust [H]: effect `VFXND_ScatterSprite` (kind 3, flag 0): texture `*0x3DFE6C`, 0, 0x20 sprites, at
  (E x, 100, E z), direction (0, 0, 0), values 512, 640, 2, 4, 8, 16, 1.0, 3.0, 2.0, 1.0, 0, 0, 256, 100,
  120; color (64, 64, 64, 160).
- In state 0xD the yaw follows the player slowly (2 % of the difference per frame), so the boss walks in a
  curve; a target that dies is not replaced until state 0 (it keeps the last target yaw).
- The turn is taken when the player is more than 90 degrees to the side or behind [H: `0x100280` is "less or
  equal", read from its code].

### Vomit (`hdAsBoss05VomitProc` 0x176660) [H]

Parameter block {vomit-on flag, boss node}. The task owns 96 slots of 0x3C bytes and two quad buffers of 96
quads each: `0x1513D0(6, 2, 0x60, 1, ...)` with texture `*0x3DFE84` for the flying blobs (camera-facing
sprites) and `0x1513D0(7, 2, 0x60, 1, ...)` with flag `0x100` and texture `*0x3DFE80` for the puddles (flat
quads on the floor). Its dt is the plain enemy dt; nothing runs while the game is paused.

- Each frame: spawn timer -= dt; origin = world position of boss node 0x37; a matrix from the boss's yaw.
- Slot state 0 (free): if the vomit-on flag is set and the timer is <= 0: timer = 2.0 (**one blob every 2
  frames**; about 95 in the 190-frame window at dt' = 1, fewer when the boss is sped up); position = origin;
  direction = normalize(random -1..1, 1, 1) turned by the boss yaw (up 35..45 degrees, up to 45 degrees to
  either side); speed = 16 + random 0..16; size = 256 + random 0..64; growth = 1 + random 0..2; angle =
  random 0..360; spin = random -3..3; alpha = 128; fade = -128 / (180 + random 0..60) per frame; state 1;
  sound record `0x2D57B0` (id 0x2F).
- State 1 (flying): `position += direction * speed * dt`; `direction.y -= 0.05 * dt` (not renormalized);
  sprite drawn with side = size, rotated by angle, color (64, 255, 32, alpha); `size += growth * dt`; `angle
  += spin * dt`. **No hit test in flight.** When y <= 0: y = 0, state 2, sound record `0x2D57BC` (id 0x3D),
  splash `VfxWallSparks(24, 32, 0, 0, 16, 32, 0.75, 0.05, 0, -1, 1, 0x20 sprites, position, direction (0,
  1, 0), colors (64, 255, 32, 128) twice)`.
- State 2 (puddle): `size += growth * dt`; a floor quad with corners at +-size (side 2 * size) turned by
  the angle about y, color (64, 255, 32, alpha); `alpha += fade * dt`; at alpha <= 0 the slot is free (180..240
  frames). While alpha > 32 (the first three quarters: 135..180 frames):
  **`hdAsPlayersHitBySphere(0.4 * size, (x, 100, z), description)`**.
- Hit description: {word 0 = 4, damage 40.0}. `hdAsPlayersHitBySphere` (0x18F020) hits players with
  invulnerability timer <= 0 and 3D distance < `67.5 + 0.4 * size` from the point 100 above the puddle
  center.
- Numbers [M, arithmetic]: from a mouth height of 125..445 a blob flies about 30..50 frames and lands 430
  (speed 16, low mouth) to 940 (speed 32, high mouth) from the mouth, which itself is 450..550 in front of
  the boss's center: the puddles cover a 90 degree fan from about 900 to 1500 ahead of the boss. Size at
  landing about 285..470, so the hit distance starts at about 180..255 (150..235 along the floor) and grows
  by 0.4..1.2 per frame; the visible quad is 2 * size wide.
- Blobs and puddles are not removed by the option attack, ignore walls, and cannot be shot. They end with
  the boss (the task frees its buffers when the boss node's state is 0x13).

### Death [H]

`EW + 0x6C98 = 1` is set in step 4 or 5; step 6 writes `EW + 0x6C9C = 0`; then: body node state 0x13;
`0x18D0C0(0x37)` puts state 0x13 into every enemy node of id 0x37 (all helpers end without their burst); one
yield (the vomit task sees state 0x13 and frees everything); living drool effects are told to end;
`ScreenFadeOff` (0x143590); for all 12 parts: hit list freed, part effects released (`0x18E410`), node
unlinked (`0x191690`), the 11 extra nodes freed, the two pool models returned (`0x191AC0`); task end. No
death animation or effect in this code (the demo shows it), as for the other bosses.

## 3. Helpers

### Boss05_zako (`Enemy52_hdAsBoss05ZakoProc` 0x177210, id 0x37) [H]

Spawn (boss state 8, every 24 dt'-frames while animation 6 is past frame 10, the first at once): needs a
living player (`hdAsPlayerNearest` 0x193B30) and helper counter < 5; the counter is then raised, and if the
pool has a free model (`0x191A50(0x37)`): `0x1917C0(0x37, template 0x2D58CC, stats 0x2D5808, 0, 0)` creates
the enemy and its task. Node state 7; position = world position of boss node 0x22; rotation = the boss's
with yaw + 90; velocity = normalize(1.0, 0.75, random -0.1..0.1) turned by the boss yaw, times the speed
field 6: about (4.8, 3.6, +-0.5), toward the boss's +x side and up; model animation 0; model scale 0.01;
sound record `0x2D57A4` (id 0x31). So one helper drop makes at most 5 (at about game frames 21, 45, 69, 93, 117 at
dt' = 1), and at most 15 exist at once (the pool).

Task start: B color 255, size factor 1.25; model shown; animation 0 looping; a blood splash `VFXND_Blood00`
(kind 0xC: texture `*0x3DFE80`, 0, 8 sprites, at the position, direction = its velocity, values 256, 1, 1,
10, 0.1, 4, 0.06, 60, color from `0x191290` for the id: (160, 128, 64, 255)); hit description {word 0 = 0,
damage 25.0}.

Each frame (not paused), with the plain dt:

1. Node state 0x13: released (`0x18D8E0`), task end.
2. If `EW + 0x6C98 == 1`: it will burst this frame.
3. Model scale += `0.008 * dt` on all axes while it is < 0.5 (61 frames from 0.01); animation step `3.0 *
   dt`.
4. By state:

| State | Behavior |
|---|---|
| 7 thrown | `p += velocity * dt`; velocity y -= `0.5 * dt`; at y <= 64: y = 64, velocity * (0.25, -0.25, 0.25); if then \|velocity y\| < 0.5: target = nearest player, state 0, floor splat `0x1417A0(size 256 + random 0..64, angle random 0..360, (x, 1, z), up, id color)`. Hits are not applied (the hit list is thrown away each frame): it cannot be damaged in this state |
| 0 chasing | target dropped when dead or frozen. No target: take the nearest player and stand still this frame. Else yaw eases by `0.1 * dt` of the difference toward the player (`0x18EDC0`) and `p += forward(yaw) * 6.0 * dt`. Then `hdAsEnemyApplyHits` (0x18DEC0): a kill (10 hit points, resistance 0) gives 200 points, the death effect, kill sound 0x3A (`0x1911D0` for id 0x37), combo, and state 0x12 |
| 0x12 killed | it bursts this frame |

5. If it is not bursting: nearest player; if the 3D distance from its position to the player's position is <
   its radius 80: a hit record with damage 25 is added to that player directly (`HitRecordAdd`, **no
   invulnerability test**), and it bursts (kamikaze, no score). This runs in state 7 too.
6. If it is not bursting: `hdAsStageLineHitWalls(out, from, position)`; on a hit the position becomes the
   hit point (see "Not determined" for `from`).
7. Node position = position; `0x18F480(node)`: pushed out of every other enemy node that has flag `0x1`
   clear and hit points > 0 to `0.8 * (radius + other radius)` (in practice the other helpers: 128; the
   boss's parts all have flag `0x1`); x and z taken back, y kept. Lockout timers and flash with the unscaled
   dt.
8. Always: model position = position (y = 64 on the floor); node position = (x, 100, z) (the hit sphere
   center); rotation; draw; blob shadow of radius 80; hit list freed.
9. Burst: `VFXND_ScatterSprite` (kind 3: texture `*0x3DFE84`, 0, 0x10 sprites, at the node position,
   direction (0, 1, 0), values 256, 320, 2, 4, 16, 32, 0, 1.0, 4.0, 1.0, 0.075, -10000, 0, 20, 30, color
   (255, 0, 0, 192) from `0x191670`); released; task end. The burst itself does no damage.

Numbers [M, arithmetic]: thrown from about (246..273, 224..260, 23) in boss space, a helper first touches
the floor after about 35 frames some 170 farther out (about 440 to the right of the boss's center), bounces
twice more (about 14 and 3 frames) and starts chasing about 52 frames after the throw, nearly full size. The
player's position is at floor height, so the touch test (80 from y = 64) reaches 48 along the floor.

### Summary

| Piece | Routine | Model | Hit points | Can be shot | Damage to players | Count | Ends |
|---|---|---|---|---|---|---|---|
| Helper | `hdAsBoss05ZakoProc` 0x177210 | `boss05C` at scale 0.5 | 10 | after landing | 25 on touch | 5 per drop, 15 at once | killed (200 points), touch, or with the boss |
| Vomit blob / puddle | `hdAsBoss05VomitProc` 0x176660 | quads | - | no | 40 (puddle only) | pool of 96, one per 2 frames | 180..240 frames after landing, or with the boss |
| Back cover | part 1 of 0x177CB0 | `boss05B` | - | no | - | 1 | with the boss |
| Weak points, leg spheres | parts 2..11 of 0x177CB0 | none | (the boss's) | see hit rules | 20 on contact | 2 + 8 | with the boss |
| Drool | `VFXND_Slaver` | effect | - | no | - | 4 | with the boss |

## 4. Start and end of the fight

- The task yields in a loop until `EW + 0x6C94` is nonzero; nothing is built before that, so no boss model
  exists during the intro demo [H] (0x177CB0). The game-side set-up (camera limits from
  `hdAsCameraSetBossLimits` 0x18BE90, flag `0x1000`, music) is as for boss00.
- First frame: the boss at (0, 0, -320), yaw 0, state 0; with a living player it starts the first jump
  crouch at once. The players start at (-150, 1000) and (-15, 1000) (logic_stage_player.md), 1320 away.
- Gauge [H]: `+0x6CA0` = 100 (the max field) every frame; `+0x6C9C` = boss hit points every frame, 0 at the
  kill.
- Camera point `+0x6CA4` [H]: the body node's E position = world position of skeleton node 1, every frame
  (one frame behind the model): it follows the boss, including the height of the jump (up to about 640 + 310)
  and the squat of the crouch.
- End [H]: `+0x6C98 = 1` in the frame the hit points reach 0; no delay.

## 5. Delta-morph (.dma) and UV animation files

- Only `boss05B.fbc` (the back cover) has a `Dma.fbc`. The boss task calls `0x18D570(cover model)` once
  (morph animation 0 bound to every atomic, time 0, loop; speed 0.5 from `0x14DE60`, see logic_boss00.md)
  [H]. The per-frame morph step `0x14C0D0(0.5 * dt', model, layer 2)` is applied to the **boss** model, which
  has no morph data, not to the cover; so the cover's morph runs at its set-up speed 0.5 and is not sped up
  under 50 hit points [M].
- `boss05B.dma` (layout as in logic_boss00.md) [H]: one target, six frames: {0 -> 1, 1.0 s, next 1}, {1 ->
  0, 1.0 s, next 2}, {0 -> 0.75, 0.5 s, next 3}, {0.75 -> 0, 0.5 s, next 4}, {0 -> 0.75, 0.5 s, next 5},
  {0.75 -> 0, 0.5 s, next 0}: one slow swell and two quick ones, 4.0 s of animation time = 192 game frames
  per loop [M: a heartbeat-like pulse of the flesh cover]. The target is in the `DMorphPLG` chunk of
  `boss05B.dff` (14490 bytes, not decoded).
- UV animation: there is no `Uva.fbc` in `BOSSST05.FBC`; one material of `boss05B.dff` carries a `UVAnimPLG`
  chunk (and MatEffects), but no routine here drives it [H for the files, M that it stays still].
- A port can skip both: the cover then is a rigid shell that follows boss node 1. Nothing in the game logic
  reads the morph (the weak point is a fixed offset from node 1).

## 6. Sounds and music

Records `{id, volume, pitch}`, played through `0x18CF90` [H]; files from fbc_list.py on
`data/AS/DATA/AS/SOUND/SE_BANK3.FBC`.

| Record | Id | Volume / pitch | Bank 3 file | Use |
|---|---|---|---|---|
| `0x2D5780` | 0x34 (52) | 0xAFF / 0x1000 | `SE023.vag` | not referenced by any of the three routines |
| `0x2D578C` | 0x35 (53) | 0xAFF / 0x1000 | `SE024.vag` | jump take-off (state 0xE -> 0xF) |
| `0x2D5798` | 0x1F (31) | 0x1FFF / 0x400 | `SE001.vag` | landing (played two octaves down) |
| `0x2D57A4` | 0x31 (49) | 0xAFF / 0x1000 | `SE020.vag` | a helper is thrown |
| `0x2D57B0` | 0x2F (47) | 0xAFF / 0x1000 | `SE018.vag` | each vomit blob leaves the mouth (every 2 frames) |
| `0x2D57BC` | 0x3D (61) | 0xAFF / 0x1000 | `SE032.vag` | each vomit blob lands |
| `0x1911D0(0x37)` | 0x3A (58) | - | `SE029.vag` | helper killed |
| `hdAsSePlay(0x49)` | 0x49 (73) | - | `SE044.vag` | a shot damages an open weak point |

The records from `0x2D5A10` on (ids 0x3B, 0x3E, ...) belong to the next routine (boss06).

Music (`0x15CF50`, table `0x3A0820`, 76-byte entries) [H for the table, formula as in boss00]: fight = track
stage + 7 = 12 = `BGM08.wav`; 0x15 `JGL07.wav` on the way in; 0x14 `JGL03.wav` once `+0x6C98` is set.

## 7. Other things a port needs

- Effect kinds by name (table `0x2D3230`, 48-byte records) [H]: 3 `VFXND_ScatterSprite` (0x13E280; landing
  dust, helper burst), 0xC `VFXND_Blood00` (0x1383D0; helper spawn splash), 0x1E `VFXND_Slaver` (0x127860;
  drool); plus `VfxWallSparks` (0x142D30; drool drops, blob splash), the floor splat `0x1417A0` (helper
  landing) and the shared hit and death effects. Vomit blobs and puddles are not effects: the task fills its
  own two quad buffers.
- Camera shake and pad vibration [H]: once per landing: `CameraShake(0.5, 0, 30.0, 1.0)`, vibration (30.0,
  1.0, 0x7F).
- Screen tint [H]: `ScreenFadeOn` + `ScreenFadeStart(frames, (255, 255, 255, 224) -> (255, 255, 255, 0))`
  with 120 frames at each take-off and 300 frames at the start of each vomit; switched off at the boss's
  death [M: a white flash that fades out].
- Colors [H]: vomit and drool (64, 255, 32); landing dust (64, 64, 64, 160); helper splash and floor splat
  (160, 128, 64, 255) (ids 0x35..0x37 share it in `0x191290`); helper burst (255, 0, 0, 192).
- Models [H] (rwps2.py info): `boss05A.dff` 6 meshes (1318, 548 and four times 770 triangles: body, one
  more piece and the four legs [M]), 2992 vertices, 4946 triangles, 58 bones; `boss05B.dff` 1 mesh, 648
  vertices, 1188 triangles, 2 materials, bounds x -171..272, y 78..320, z -204..225 in the space of boss
  node 1; `boss05C.dff` 435 vertices, 700 triangles, 23 bones, bounds x -146..284, y -147..76, z -173..173
  before the scale 0.5. Textures in `boss05Tex.rp2`: `boss03_00`, `boss03_01`, `boss03_02`, `boss03_03` (256
  x 256), `boss03_06` (128 x 128), `boss03_tama` (256 x 128). Boss and cover are drawn with scale 0.95.
- Draw list: boss model, back cover, the helpers; blob shadows: boss radius 600 at its floor position (it
  does not shrink in the jump), helpers radius 80.
- Room [H] (`BSTAGE05.FBC`, only `MapModel.fbc`): `as_map05B.rp2` (drawn map, 804 triangles),
  `as_map05Bcoli.rp2` (walls, 120 triangles) and `as_map05Bcoli2.rp2` (floor, 18 triangles at y = 0). The
  floor is a rectangle x -1650..1650, z -1500..1500 with cut corners through (+-1350, +-1500), (+-1450,
  +-1475), (+-1550, +-1400), (+-1625, +-1300), (+-1650, +-1200). The wall file has the same outline (y 0..401
  and 726) plus a curved block standing in each corner, between the arcs (+-1080, +-1164) .. (+-1320, +-931)
  (inner face, to y 1598) and (+-1201, +-1295) .. (+-1468, +-1036) (to y 726) [M for the reading]. No pits,
  no holes, nothing in the middle. The boss keeps to x, z in -1024..1024 by its own clamp and never tests
  the walls; only the helpers do.
- Heights: player positions are at floor height (y = 0). Puddles test from y = 100, helpers from y = 64, the
  boss's contact spheres from their node heights (body about 190 standing, 31..107 crouched).
- Contact reach along the floor [M, arithmetic]: body (test distance 283.5 from node 1): about 210 from the
  boss's center when it stands, about 280 when it is crouched; feet (71.1 from nodes 0x29, 0x2F, 0x2C, 0x26
  at y about 25): about 66 around each foot, which stand about 390 from the center on the diagonals; the knee
  spheres and both weak-point spheres are normally too high to touch a player.
- Part 1's node is never positioned: it stays at the world origin with radius 0 and contact damage 10, so
  a player whose position is within 13.5 of (0, 0, 0) is hit for 10 [H for the code, M that it is an
  oversight a port may drop].
- Difficulty: nothing in this fight varies with it. Time bonus and result as in boss00.
- The enemy time scale multiplies everything except the hit lockout and flash timers. Only the boss task
  applies the speed-up factor.

## Not determined

- Whether skeleton node matrices include the model scale 0.95 (assumed: node positions above are file values
  times 0.95) and how the fixed offsets (160, 160, 64) and (-32, 48, 0) are scaled.
- The `from` point of the helper's wall test: the listing and the MIPS code pass a stack vector (sp + 640)
  that the routine never writes. Whether helpers are reliably stopped by walls is therefore unknown; a port
  can test the step from the previous position.
- Hit description word 0 = 4 for the vomit (0 for everything else in the boss rooms so far); the player side
  was not followed for it.
- Whether the animation-end callback runs at the wrap of a looping animation (the state machine needs it to:
  vomit and helper drop have no other exit).
- Whether the back cover's morph really advances at 0.5 per frame without a per-frame step call, and whether
  its `UVAnimPLG` material moves.
- What sound record `0x2D5780` (id 0x34) was meant for (the jump crouch would fit; nothing plays it).
- How the white screen tint looks (blend mode of the fade layer).
- The looks of all effects, of the blob sprites and puddle quads (textures `*0x3DFE84`, `*0x3DFE80`), and of
  the animations beyond the node positions computed.
- Whether the tinted color or the white one is shown in the "on" half of the hit flash (the test of flash
  record word 0 was read as in boss00).
- The comparison helper `0x1002B0` (helper landing, "|velocity y| < 0.5") is read as "less than" from its
  code; the compare routine `0x11A840` behind it and `0x100280` was not read.
- The unread fields: stats `+0x24`, `+0x28`, word `+0x10`; the first two entries of `0x2D59A0`.

## Proposed names

```
00177cb0	Enemy50_hdAsBoss05Proc	boss: 12 parts, action list jump / vomit / jump / helper drop / walk
00176660	hdAsBoss05VomitProc	96 blobs, one per 2 frames while the flag is set; puddles hit with spheres, damage 40
00177210	Enemy52_hdAsBoss05ZakoProc	helper: thrown (7), chases (0), bursts on touch for 25
00179d70	hdAsBoss05AnimEnd	0xC -> next state (0xD: anim 3 loop; 1: anim 5); 0x10 / 8 / 1 -> 0 (anim 0, loop)
0018d0c0	hdAsEnemyEndAllOfId	(id) state 0x13 into every enemy node of that id
00186dc0	hdAsEnemyEnd	(node) state = 0x13
00191a50	hdAsEnemyPoolFree	(id) free model of that pool, 0 if none
0018f480	hdAsEnemySeparate	(node) push out of other obstacle nodes to 0.8 * (r1 + r2)
00142830	VfxSlaver	(length, .., width, .., fade seconds, texture index, .., points, position pointer, color, color) VFXND_Slaver
00127860	VFXND_Slaver	effect kind 0x1E
0013e280	VFXND_ScatterSprite	effect kind 3
001417a0	VfxFloorSplat	(size, angle, position, normal, color)
0018e5d0	hdAsFlashIsOn	(flash record)
00100280	__ledf2_bool	a <= b on doubles
001002b0	__ltdf2_bool	a < b on doubles
00117070	fabs	library (double)
```

---

Part of the [MiSTer Boomer Shooter Collection](../../../README.md).
This project was developed with the assistance of AI.
