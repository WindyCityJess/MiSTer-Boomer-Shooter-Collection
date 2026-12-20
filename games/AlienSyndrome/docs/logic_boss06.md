# Alien Syndrome (PS2): the last stage, stage 6 (boss06)

How the last stage works, read from the decompiled listing (`data/ghidra/annotated`), the tables in
`AS.ELF` and the unpacked files. Same conventions as [logic_boss00.md](logic_boss00.md),
[logic_boss01.md](logic_boss01.md), [logic_boss02.md](logic_boss02.md), [logic_boss03.md](logic_boss03.md),
[logic_boss04.md](logic_boss04.md) and [logic_boss05.md](logic_boss05.md), which describe everything shared
(enemy ids, placement and pool tables, parts / nodes / block B, the three hit functions, `EW + 0x6C94 /
0x6C98 / 0x6C9C / 0x6CA0 / 0x6CA4`, sound ids = slots of `SE_BANK3.FBC`): **[H]** the code or data shows it
directly, **[M]** mechanics shown and meaning inferred, **[L]** a guess that fits; `(0x......)` is the
function a claim comes from. "dt" is about 1.0 per 1/60 s frame (times the enemy time scale `EW + 0x6C90`).
All speeds and timers are per 1/60 s frame; animation frames are on the 24-per-second timeline of the files.
Everything marked [H] was read in the listing or dumped from the ELF / files. The calls whose arguments the
listing drops (animation indexes, the ring start, the hit calls) were read in the raw MIPS code with the
small disassembler of the boss03 work; the listing and the MIPS agree everywhere else. Positions of skeleton
nodes were computed from the `.anm` files with `rwchar.py`'s posing code (model scale 1.0: this boss sets no
scale). Nothing here was verified by running the game.

Stage 6 has no regular stage: the game starts it directly in its boss room. The boss ("Boss06") does not
move. Its body sits at the far end of the room behind a low barrier; a head on a long neck sways in front
of it, and six tentacles stand on its back. It repeats a fixed list: **three swipes, then a flame**. A
swipe sends six energy balls (three per side) on a fixed sweeping path through the room; a ball kills on
touch (damage 100). The flame comes out of the head while it lies low in front of the body. The only thing
that takes damage is the head (a sphere of radius 64). Three routines: `Enemy53_hdAsBoss06Proc` (0x17B4C0,
the boss, its 3 parts and 2 path models), `Boss06FlameProc` (0x17ACB0, one task: the flame) and
`Boss06ST6Proc` (0x179E70, six tasks: one per energy ball). There are no helper enemies.

## What a port needs

### Numbers

| Item | Value |
|---|---|
| Boss | id 0x38; model scale 1.0; model position fixed at (0, 0, -350), yaw 0 (facing +z, toward the players); it never moves or turns |
| Hit points | 100 (max 100), all difficulties; resistance 0 % |
| Score | by difficulty 0..3: 1000000, 1500000, 2000000, 2500000 (written into the body's stats at set-up) |
| Weak point "head" | sphere radius 64 at skeleton node 0x35 (the head at the end of the neck); takes the full weapon damage; always open (no flag changes); a missile target |
| Body sphere | radius 300 at skeleton node 3 = world (0, 130, -350); stops shots (hit effect, combo) but takes no damage |
| Push-out | every frame players nearer than 420 + their radius (135) = 555 to (0, 0, -350) are moved out to 555 (y kept); the boss has **no contact damage** |
| Action order | idle 256 frames (once, at the start), then for ever: swipe, swipe, swipe, flame; fixed, no random choice, no change with hit points or difficulty |
| Swipe | 512 frames (animation 1 or 2, then 3; 256 each). At frame 80 the three balls of one side start, at frame 120 the three of the other side; the side that goes first alternates from swipe to swipe. Each ball follows a fixed 192-frame path (table in section 2) |
| Energy ball | `hdAsPlayersHitBySphere(128, ball position, damage 100)` every frame while it flies: players within 128 + 67.5 = 195.5 (3D) of the ball center |
| Flame | 1024 frames (animations 4, 5, 6 = 256 + 512 + 256). During animation 5, frames 60..150 (game frames 121..299): one puff per frame from node 0x3B (the mouth) along the head's direction; each puff: damage 50 within `67.5 + 0.4 * size * (1 - age)` of its center, size 256..320 growing 2..4 per frame, life 128 frames |
| Boss gauge | max `EW + 0x6CA0` = 100; current `EW + 0x6C9C` = boss hit points |
| Camera point | `EW + 0x6CA4` = world position of skeleton node 3 = (0, 130, -350), constant |
| Death | hit points <= 0: `EW + 0x6C98 = 1` in the same frame, the two helper task kinds end with the boss, everything released; score and kill count go to the player whose shot it was |
| Time limit | 240 / 180 / 150 / 180 s by difficulty (the normal stage time), with no boss-room bonus; it starts to run when the fight starts |
| Players start | (-150, 600) and (-15, 600) |
| Sounds (bank 3 slots) | 0x3B each group of balls starts, 0x3E flame (loop), 0x49 hit on the head |
| Music | track 13 = `BGM10.wav` during the fight (stage + 7); `JGL03.wav` after |

### Sequence

1. `hdAsCtlProc` starts stage 6 with the boss-phase flags already set: only `BStage06.fbc` and
   `BOSSST06.FBC` are loaded, the players are placed at the boss-room start point, hidden and frozen, and
   the boss intro demo (demo 2) runs. There is no stage intro, no exit, no prisoners and no quota.
2. The one placement record (id 0x38) starts the boss task. It does nothing until the intro demo has set
   `EW + 0x6C94`; then it builds the boss (3 parts), takes the two path models, starts the flame task and
   the six ball tasks.
3. The boss stands at (0, 0, -350) behind the barrier at z = -300. Its head sways in a figure of eight in
   front of it (x -496..496, y 85..488, z 165..263) through all of the idle and swipe animations. Six
   electric glows burn on the tentacle tips on and off (cosmetic).
4. After 256 frames: swipe. 80 frames in, three balls leave the tentacle tips of one side, sweep across the
   floor in front of the boss to the other side and curl back into the body (192 frames); 40 frames later
   the three of the other side do the mirrored path. A ball kills a player with full hit points on every
   difficulty (damage 100 against a maximum of 100 / 85 / 70 / 1).
5. Two more swipes, each starting with the other side.
6. Flame: the head lifts, goes back over the body and comes down low in front of it (animation 4); then for
   3 seconds it breathes a stream of fire puffs down and forward along the floor, swinging 18.6 degrees to
   each side (animation 5, white screen tint, camera shake, pad vibration); then the head goes back out the
   same way (animation 6). Then 4 again.
7. Head hit points at 0: `+0x6C98 = 1`. `hdAsGameUpdate` then runs demo 3 as for boss00, and after the
   result screen `hdAsCtlProc` plays the ending instead of loading a next stage.

## 1. Room set-up and stage flow

### How stage 6 differs from the other stages [H unless noted]

- `hdAsStageProc` loads the boss room file directly when the stage is 6 (logic_stage_player.md; the stage
  file table `0x2D3870` has only `BStage06.fbc`). Stage 6 points at stage 0's item / door / trigger tables
  but never uses them: no items, no doors, no prisoners, no terminals, no exit boxes, and the stage map
  table `0x2DDE40` has no entry for it.
- `hdAsCtlProc` (0x143C60), for stage 6 only: sound bank set 2 instead of 1 (`0x15CE00(2, 1)`, the call the
  other stages make at the boss-room transition); after the tasks are up: game flags `|= 0x20A040` (`0x40`
  quota reached, `0x2000` all players have left, `0x8000` boss phase, `0x200000` a player has entered the
  exit); `hdAsPlayerSetInPlay`; every joined player gets `hdAsPlayerExitStage`, `hdAsPlayerSetNoDamage`,
  `hdAsPlayerFreeze`; `hdAsPlayerPlaceAtStart(1)` (the boss-room start point); the demo task is created.
  The stage intro (demo 1), the stage music call `0x15CF50` and the UI requests 4 / 3 of the other stages
  are skipped.
- From there `hdAsGameUpdate` (0x144A90) runs its normal boss-room code: when the stage task has the room
  (flag `0x10`), the enemy task the boss table (`0x100`) and the demo task is ready (`0x1`): flag `0x4000`,
  demo 2, fade in. When that fade is finished: camera boss limits (`hdAsCameraSetBossLimits` 0x18BE90),
  flag `0x1000`, players unfrozen, shown and vulnerable again, UI requests 4 and 2 (the stage timer starts
  to run), music `0x15CF50`.
- Time limit: `0x1B8280` sets it to `table 0x3A6370[difficulty] * 60` = 240, 180, 150, 180 seconds as for
  every stage; the boss-room bonus of `0x3A6380` is only added when the stage is < 6 (0x1B7FC0). So the
  whole of stage 6 has the plain stage time, counted from the start of the fight. Time over works as in
  the other stages.
- Start points (0x193E10): boss room 6 = (-150, 0, 600), player 1 135 to the +x side: (-15, 0, 600). The
  "stage" start point of stage 6, (0, 800), is never used [M: `hdAsPlayerPlaceAtStart(0)` is not called for
  stage 6].
- Music (0x15CF50, table `0x3A0820`): the fight = stage + 7 = track 13 = `BGM10.wav`; once `+0x6C98` is set
  track 0x14 = `JGL03.wav`. The way-in jingle (track 0x15, `JGL07.wav`) is selected only by a call made
  between flags `0x8000` and `0x1000`; for stage 6 no such call exists (the transition branch of
  `hdAsGameUpdate` needs flag `0x8000` clear), so nothing but the demo's own sound plays before the fight
  [M].
- End: when the stage loop ends with flag `0x10` set and the stage is 6, `hdAsCtlProc` does not load a next
  stage: it runs two story screens (`0x15C0F0(0x1C, 0)`, `0x15C0F0(0x1D, 0)`), waits and returns result 2
  (the ending path) [H for the calls, M for what the screens show].

### Tables [H]

- Placement table `0x2D3E50[6]` = `0x3A1900`: one record, then the end marker 0x3C:

| Record | Id | Position | Rotation | Words 8-10 | Starts |
|---|---|---|---|---|---|
| `0x3A1900` | 0x38 | (0, 0, 0) | 0, 0, 0 | 1.0, 1.0, 1.0 | `Enemy53_hdAsBoss06Proc` |

  The routine never reads the record: it sets its own model position (0, 0, -350).
- Model pool table `0x2D3E10[6]` = `0x3A1430` (16-byte records `{id, count, 0, 0}`, in model order; four
  records, the next table starts at `0x3A1470`):

| Model index | Id | Instances | Model (container order of `BOSSST06.FBC`) | Used as |
|---|---|---|---|---|
| 0 | 0x38 | 1 | `boss06A.fbc`: `boss06A.dff` (skinned, 63 bones), `boss06A_00..06.anm` | the boss |
| 1 | 0x39 | 1 | `boss06C.fbc`: `boss06C.dff` (not skinned, 4 nodes), `boss06C.anm` | path model of ball group 0 (starts on the +x side) |
| 2 | 0x3A | 1 | `boss06B.fbc`: `boss06B.dff` (not skinned, 4 nodes), `boss06B.anm` | path model of ball group 1 (starts on the -x side; the mirror image of `boss06C`) |
| 3 | 0x3B | 1 | `boss06D.fbc`: `boss06D.dff` (not skinned, delta-morph), `boss06D.anm`, `boss06D.dma` | the face on top of the body, part 2 |

Container order (fbc_list.py on `data/AS/DATA/AS/ENM/BOSSST06.FBC`): slot 0 `boss06Tex.rp2`, slot 1
`boss06A.fbc`, slot 2 `boss06C.fbc`, slot 3 `boss06B.fbc`, slot 4 `boss06D.fbc` (note C before B); inside
each slot 0 `Model.fbc` and slot 1 `Anm.fbc`; only `boss06D.fbc` also has slot 3 `Dma.fbc`; no slot 4
`Uva.fbc` anywhere [H].

- Type table `0x3A26E0` (0x30-byte records) [H]: index 53 (id 0x38) = `hdAsBoss06Proc` 0x17B4C0; indexes
  54, 55, 56 (ids 0x39, 0x3A, 0x3B) are all zero: model pools of task-less pieces. It is the last entry
  with a routine. The other two routines are not in the table; they are started with
  `TaskCreate(0x17ACB0, priority 0x7FFF, 0x8000, stack 0x2800, "Boss06FlameProc")` (once) and
  `TaskCreate(0x179E70, 0x7FFF, 0x8000, stack 0x400, "Boss06ST6Proc")` (six times).

### Templates and stats [H]

Template = 0x8C bytes (only id and radius nonzero); stats = 0x38 bytes.

| Kind | Template / stats | Name | Id | Radius | Hit points | Max | Speed | `+0x24` | `+0x28` | Resistance % | Score | Word `+0x10` |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Boss | `0x2D5AA0` / `0x2D5A30` | "Boss06" | 0x38 | 300 | 100 | 100 | 4 | 1.0 | 10.0 | 0 | 0 (set by code) | 0x3C |
| Head and face | `0x2D5B2C` / `0x2D5A68` | "Boss06 face" | 0x38 | 64 | 100 | 100 | 4 | 1.0 | 10.0 | 0 | 0 | 0x3C |

Used: radius, the body's hit points, the head's resistance, the body's score. Speed, `+0x24`, `+0x28` and
word `+0x10` are not read by these routines. Difficulty [H]: only the score: after set-up the body's stats
`+0x30` = 1000000, 1500000, 2000000 or 2500000 for `*0x3DFE28` = 0, 1, 2, 3 (0x17B4C0). `0x18CEB0` is not
called.

### Skeleton node table `0x2D5BC0` (boss model) [H]

| Entry | Node | Use |
|---|---|---|
| [0] | 3 | the body: body hit sphere, camera point, mount of the face model |
| [1] | 0x35 | the head (end of the 9-bone neck 0x2D..0x35): weak point; base of the flame direction |
| [2] | 0x3B | the mouth tip (0x35 -> 0x3A -> 0x3B): flame origin |
| [3], [4] | 0x2B, 0x28 | not referenced by any of the three routines |
| [5..7] | 0x13, 0x1B, 0x23 | tips of the three tentacles of the -x side (chains 0x10..0x13, 0x18..0x1B, 0x20..0x23): glow slots 0..2 |
| [8..10] | 0x0F, 0x17, 0x1F | tips of the three tentacles of the +x side (chains 0x0C.., 0x14.., 0x1C..): glow slots 3..5 |

Node positions in boss space, idle animation frame 0 [M, computed]; add (0, 0, -350) for the world: node 3
(0, 130, 0); head 0x35 (0, 290, 613); mouth 0x3B (0, 228, 704); tips 0x13 (-348, 758, -112), 0x1B (-425, 764,
-463), 0x23 (-92, 799, -400) and mirrored for 0x0F, 0x17, 0x1F; 0x2B (-510, 280, 74), 0x28 (510, 280, 74).
Skinned bounds idle: x -585..585, y 6..845, z -561..776.

### What the boss task builds (0x17B4C0) [H]

After `EW + 0x6C94` becomes nonzero: 3 parts of 0xBC bytes (layout as in boss00). Node flags: `0x1` not an
obstacle for other enemies, `0x2` not a missile target, `0x4` cannot be hit, `0x8` takes no damage.

| Part | Node | Radius | Flags | Position each frame | Set-up |
|---|---|---|---|---|---|
| 0 body | the task's own node, id 0x38, pool model 0x38 (`hdAsEnemyPartInit` 0x18D160) | 300 | `0x1 \| 0x2 \| 0x8` | world position of node 3 | model shown (`0x18D5C0`); animation 0 (`0x14CB50(0, model, 0)`), loop mode (`0x14C8C0(1.0, model, 0)`); model position (0, 0, -350); animation-end callback `0x17C680` with {body node, pointer to the side word}; B color 255, size factor 1.5, B `+0x64` = 20.0 (unused: no contact test); score by difficulty |
| 1 head (weak point) | new node (`0x191720`), no model; template `0x2D5B2C` and stats `0x2D5A68` copied in by hand | 64 | none (0) | world position of node 0x35 | B color 255, size factor 1.5, B `+0x64` = 20.0 (unused) |
| 2 face | new node, id 0x3B, pool model 0x3B, template `0x2D5B2C`, stats `0x2D5A68` | 64 | `0x1 \| 0x2 \| 0x8` | never set (stays at the world origin) | model shown; delta-morph switched on, looping (`0x18D570`); model flag `0x10` (model `+8`) cleared. Each frame the model's matrix (model `+0x30`, 16 words) is copied from the world matrix of boss node 3 |

Then:

- The flame task, with the parameter block {flame-on flag, body node}.
- Six slots of 0x3C bytes: {glow state, glow position vec3, ball position vec3, glow direction vec3, glow
  timer, glow effect, ball-on flag, body node, pointer to the ball position}. One `Boss06ST6Proc` task per
  slot, its parameter = the slot's last three words.
- Two path models: `hdAsEnemyPoolTake(0x39)` and `(0x3A)` (0x191B20); position (0, 0, 0); animation 0;
  mode once (`0x14C8C0(1.0, model, 0x10)`); one animation step of 0.5; animation-end callback `0x17C660`
  with a record {pointers to the ball-on flags of slots 3g, 3g + 1, 3g + 2; model} for group g = 0 (model
  0x39) and 1 (model 0x3A). So group 0 = slots 0..2, group 1 = slots 3..5; ball k of a group follows node
  k + 1 of its path model.
- Idle timer = length of boss animation 0 (`0x14C220`, 128) * 2 = 256; swipe counter 0; side word 0.

### Animations [H] (rwchar.py anim; lengths in 24-per-second frames; everything plays at `0.5 * dt` per game frame)

| Model | Index: file | Frames | Game frames | Used for |
|---|---|---|---|---|
| boss | 0: `boss06A_00.anm` | 128 | 256 | idle (state 0), looping; the head makes one figure of eight |
| boss | 1: `boss06A_01.anm` | 128 | 256 | swipe that starts with ball group 0 (state 1); the tentacle tips come down to both sides by frame 40 (0x0F / 0x13 at (+-580, 154, 108), 0x17 / 0x1B at (+-709, 336, -137), 0x1F / 0x23 at (+-491, 510, -15) in boss space) and stay there; the head goes on with its figure of eight |
| boss | 2: `boss06A_02.anm` | 128 | 256 | swipe that starts with ball group 1 (state 1); as animation 1 with the sides' small second movement (frames 40..80) exchanged |
| boss | 3: `boss06A_03.anm` | 128 | 256 | after a swipe (state 8): the tentacles go back up |
| boss | 4: `boss06A_04.anm` | 128 | 256 | before the flame (state 0xD): the head rises (y 1258 at frame 32), goes back over the body and down into it: (0, 62, 42) at frame 64 |
| boss | 5: `boss06A_05.anm` | 256 | 512 | flame (state 9): head low in front of the body at about (0, 138, 285) from frame 16 to 192; flame while the frame is > 60 and < 150; back to (0, 80, 130) at the end |
| boss | 6: `boss06A_06.anm` | 128 | 256 | after the flame (state 0xE): animation 4 backward: in the body until frame 64, up and over (y 1242 at 96), back at the idle pose at 128 |
| path models | 0: `boss06C.anm` / `boss06B.anm` | 96 | 192 | the flight of three balls (nodes 1..3); mode once; restarted from 0 for each swipe |
| face | 0: `boss06D.anm` | 128 | - | one node, 2 keys; set by `0x18D5C0`, never advanced by this code; the motion is the delta-morph (section 5) |

Animation step [H]: `0x14C0D0(0.5 * dt, boss model, 0, 0)` once per frame, not while paused; `0x14C0D0(0.5 *
dt, path model, 0, 0)` for both path models every frame (also while paused, with the last dt).

## 2. The boss (0x17B4C0)

### Position [H]

The model position is written once, (0, 0, -350), and no code changes it or the rotation. The body node's
position = world position of node 3 = (0, 130, -350) in every animation [M, computed]. The head part's
position = world position of node 0x35, written at the end of every frame (one frame behind the model).

Head (node 0x35) in world coordinates [M, computed; animation frame: position]:

| Animation | Path |
|---|---|
| 0, 1, 2 | 0: (0, 290, 263); 16: (-255, 488, 195); 32: (-496, 280, 198); 40: (-391, 151..170, 193); 48: (-251, 85, 189); 56: (-123, 165, 223); 64: (0, 290, 257); 80: (261..301, 472, 181..198); 96: (495, 281, 199); 104: (390, 150, 195); 112: (250, 88, 191); 120: (123, 164, 215); 128: (0, 290, 263) |
| 3 | the same figure with y 68..531 (lowest at frame 112) |
| 4 | 0: (0, 290, 263); 16: (0, 202, 194); 24: (0, 939, 156); 32: (0, 1258, -572); 48: (0, 469, -457); 56: (0, 184, -452); 64..128: (0, 62..67, -308..-286) |
| 5 | 0: (0, 80, -220); 8: (0, 130, -86); 16..192: (0, 138..140, -61..-76), x swinging -39..13 during the flame; 208: (0, 132, -132); 224..256: (0, 82..80, -230..-220) |
| 6 | 0..64: (0, 80, -220..-205); 72: (0, 263, -453); 88: (0, 1016, -507); 96: (0, 1242, -568); 104: (0, 932, 147); 112: (0, 208, 187); 128: (0, 290, 263) |

In animations 0..3 the head is lower than y = 200 during frames 37..58 and 100..122 (game frames 74..116
and 200..244 of each 256); in 4, 5, 6 it is low but at the body.

### Each frame [H]

1. Body node state 0x13 (told to end): the clean-up of "Death" below.
2. If paused (`0x18CE40`): only steps 9 and 10.
3. dt = enemy dt.
4. Head hits: `hdAsEnemyTakeHitsPart(head node, body node, B of part 0)`. A return of 2: `EW + 0x6C98 = 1`
   and the clean-up of "Death"; a return of 1: the boss model and the face model flash 3 times (`0x18E730(1.0,
   model, flash record, 3)` with the flash records of parts 0 and 2).
5. Body hits: `hdAsEnemySumHits(body node, B of part 1)`; the result is thrown away.
6. Boss animation step `0.5 * dt`. The animation-end callback `0x17C680` runs inside it and changes the
   state (table below).
7. State machine (below). Then the six glow slots (below).
8. Flash timers of parts 0 and 2 (`0x18E600`) and lockout timers of the three B blocks (`hdAsEnemyTimers`)
   with the unscaled dt; the three hit lists freed; `hdAsPlayersPushOutOfSphere(420.0, model position)`
   (0x18F2E0): each joined player whose 3D distance to (0, 0, -350) is less than his radius (`P + 0x4C0`,
   135) + 420 is put at exactly that distance in the same direction, his y kept.
9. Tint `0x18CE60(hp, max)` on the boss model, alternating with white during a hit flash; boss model drawn
   (`0x18EB10`); face matrix = world matrix of node 3; face tinted the same way and drawn; both path models
   stepped and drawn; glow positions; ball positions = world positions of nodes 1..3 of the path models
   into the six slots.
10. Body node position = node 3; head node position = node 0x35; `EW + 0x6CA0` = 100.0 (a constant);
    `EW + 0x6C9C` = hit points; `EW + 0x6CA4` = body node position. Yield.

Not in this routine [H]: `hdAsEnemyBodyHitPlayers` (no contact damage), a shadow request, a wall test, a
target or nearest-player search, a call of `0x18CEB0`, any use of the hit points other than the gauge and
the tint.

### Hit rules [H]

| Target | When | Rule |
|---|---|---|
| Head sphere (radius 64, node 0x35) | always | `hdAsEnemyTakeHitsPart` (0x18DA30): per-player lockout (kept in part 0's B), `hp -= damage * (1 - 0 / 100)` on the **body's** hit points, hit effect, combo + 1, combo time + 30, sound 0x49, flash; the killing hit gives the body's score (1000000..2500000) and kill count + 1 |
| Body sphere (radius 300 at (0, 130, -350)) | always | `hdAsEnemySumHits` (0x18DCC0): per-player lockout (part 1's B), hit effect (size 1.5), combo + 1, combo time + 5; no damage (flag `0x8`), no sound, no flash |
| Face part (radius 64 at the world origin) | always | flags `0x1 \| 0x2 \| 0x8`, not `0x4`: it can collect hit records, which are freed unread every frame |

- 100 hit points at resistance 0: 100 points of weapon damage on the head end the fight. Nothing else
  damages the boss.
- No flag ever changes: the head is open in every state. What limits the player is where the head is
  [M]: in the idle and swipe animations it swings between y 85 and 488 at z 165..263, so shots flying at a
  fixed height (logic_weapons.md: y = 100 for weapon 0) only meet the radius-64 sphere while it is low, the
  two windows per 256 frames given above, at x about -390..-120 and 120..390; during animation 5 it lies
  at about (0, 139, -67), 3 units in front of the body sphere's front (z = -50 at that height), so shots
  from the front reach it first; at the ends of animations 4, 5 and 6 (z -220..-308, y 62..82) it is inside
  the body sphere and the body takes the shots.
- The head is the only missile target (the body and the face have flag `0x2`).
- All three nodes have flag `0x1`; there are no other enemies anyway.

### States [H]

The state is the body node's state word. "End" = animation-end callback `0x17C680` (it must also run when a
looping animation wraps, as in boss05: the boss model stays in loop mode and every state is left only
through it [M]). The callback sets animations with `0x14CB50(0, model, index)` (no blend); the state machine
uses `0x14C990(0, 1.0, model, index, 0)` (blend 1.0).

| State | Animation | What happens | Ends |
|---|---|---|---|
| 0 idle (start state) | 0 | idle timer -= dt. When it is <= 0: by the swipe counter (below) | the same frame. The timer is loaded only once (256) and never reloaded, so after the first wait state 0 lasts no time: the next action starts in the frame the callback sets state 0 |
| 1 swipe | 1 or 2 | with launches < 2: launch timer -= dt; at <= 0: timer = 40; group = order[launches]; the three ball-on flags of that group = 1; path model of the group: `0x14CB50(0, model, 0)` (animation 0 from the start); sound record `0x2D5A10` (id 0x3B); launches + 1 | End (256 game frames): state 8, animation 3 |
| 8 after the swipe | 3 | nothing (the balls are still flying) | End (256): state 0, animation 0 |
| 0xD before the flame | 4 | nothing | End (256): state 9, animation 5 |
| 9 flame | 5 | flame-on flag = 0; if the animation frame (`0x14C360`) is > 60 and < 150: flame-on flag = 1, `ScreenFadeOn` (0x1435B0), `ScreenFadeStart(120, (255, 255, 255, 192), (255, 255, 255, 0), 0)` (0x1435D0), `CameraShake(0.5 * dt, 0, 1.0, 1.0)` (0x148C00, on the camera's shake object), and if dt > 0 pad vibration `0x18CD60(1.0, 1.0, 0x7F, 0, 0)`, all of it every frame | End (512): state 0xE, animation 6 |
| 0xE after the flame | 6 | nothing | End (256): state 0, animation 0 |
| 0xC | - | never set; the callback would treat it like 8 and 0xE | - |

Action chosen in state 0 [H; animation indexes from the MIPS code]:

| Swipe counter | Action | Set-up |
|---|---|---|
| 0, 1, 2 | swipe | state 1. Side word 0: animation 1, order = {group 0, group 1}, side word = 1. Side word 1: animation 2, order = {group 1, group 0}, side word = 0. Launch timer = 80, launches = 0, counter + 1 |
| 3 | flame | state 0xD, animation 4, counter = 0 |

Notes:

- Timeline at dt = 1 [M, arithmetic]: 256 idle once; then each round = 3 * (256 + 256) + 256 + 512 + 256 =
  2560 frames = 42.7 s: swipes start at round frames 0, 512, 1024; balls start at 80 and 120 after each;
  flame-on from round frame 1536 + 256 + 121 = 1913 to 2091.
- The side word is not reset by the flame, and each round has three swipes, so the first group alternates
  for ever: round 1 = groups 0, 1, 0 first (animations 1, 2, 1), round 2 = 1, 0, 1, and so on.
- The path animation takes 192 frames, so the balls of a swipe fly during frames 80..272 and 120..312 of
  its 512: both groups are in the air together for 152 frames, and the last ball is gone 200 frames before
  the next swipe starts.
- Nothing depends on the hit points, the difficulty, the players' positions or random numbers. The boss
  never aims.
- With the time limits of 240 / 180 / 150 / 180 s a fight has 5.5 / 4.1 / 3.4 / 4.1 rounds at most [M].

### The energy balls (`Boss06ST6Proc` 0x179E70, six tasks) [H]

Parameter block {ball-on flag, body node, pointer to the ball position}. The position is written by the boss
task every frame (node k + 1 of the group's path model, world coordinates; the path models stand at the
origin). The flag is set by the boss (state 1) and cleared by the path model's animation-end callback
`0x17C660`, which zeroes the three flags of its group: on for 192 game frames.

Each frame (dt = enemy dt, 0 while game flags `0x9` are set; the task itself never stops):

1. Body node state 0x13: the glow is told to end, the ribbon buffers are freed, task end.
2. While the flag is 1: **`hdAsPlayersHitBySphere(128.0, ball position, description)`** (0x18F020): every
   joined, living player with invulnerability timer <= 0 whose 3D distance to the ball center is less than
   `0.5 * 135 + 128` = 195.5 gets a hit record. Description: {word 0 = 2, damage **100.0**, words 2..9 zero,
   word 10 = the body node's E (`node + 0x14`), word 11 = 0}. The test is not gated by dt.
3. Flag 0 -> 1: a glow `VFXND_DischargeSprite` (kind 9, flag `0x10000`): texture `*0x3DFE6C`, 1, 0x10
   sprites, following the ball position, its time step = this task's dt; `+0xA0` = 8..10; values 256, 320,
   2, 4, 2, 4, 0.1, 4; colors (96, 32, 255, 255) -> (32, 128, 255, 0). Flag 1 -> 0: the glow is told to
   fade out (`effect + 0x10 = 1`).
4. Ribbons (cosmetic): six slots of 0x4C bytes, each with a 16-point trail (`0x1413F0(0x10)`) and a quad
   buffer of 16 quads (`0x1513D0(7, 0x12, 0x10, 1, ...)`, flag `0x100`, texture `*0x3DFE6C`). While the
   flag is 1 a free slot is started every 10 frames: angle (0, random 0..360, 0); turn speed 16..20 degrees
   per frame about y, random sign; radius 64..80 growing 0.5..1.0 per frame; height 0 rising 2..4 per frame;
   width 48..64; fade value 1.0 falling 1 / 60 per frame. Each frame: angle += speed * dt; head point = (0,
   0, radius) turned by the angle; the trail is shifted by one point when dt > 0 (`0x140E60`) and turned
   into a strip (`0x141300(width, 0, trail)`); every strip vertex is drawn at `vertex + ball position + (0,
   height, 0)`; segment i (0..15) has the color (192 - 11 i, 192 - 4 i, 255, 255) and u = i / 16..(i + 1) /
   16. When the fade value reaches 0, or at once when the ball-on flag is 0, the slot goes to a fade-out:
   alpha * fade value, falling 1 / 16 per frame, then free. So each ball carries up to six spiral ribbons
   that turn around it, widen and rise: a whirl [M].

The balls cannot be shot, are not removed by the option attack, ignore walls and end only with their path
animation or with the boss.

Path of the three balls of group 0 (`boss06C.anm`, world coordinates = the file's; game frame after the
launch; group 1 = the same with x negated) [M, computed with the posing code]:

| Frame | Ball 0 (node 1) | Ball 1 (node 2) | Ball 2 (node 3) |
|---|---|---|---|
| 0 | (495, 526, -285) | (569, 151, -184) | (727, 346, -401) |
| 16 | (527, 391, -116) | (635, 127, -69) | (807, 297, -242) |
| 32 | (509, 281, 54) | (657, 119, 65) | (852, 247, -72) |
| 48 | (439, 196, 231) | (642, 111, 226) | (845, 194, 110) |
| 64 | (317, 137, 405) | (594, 106, 414) | (803, 138, 306) |
| 80 | (161, 97, 528) | (487, 102, 570) | (719, 97, 483) |
| 96 | (-38, 79, 598) | (316, 89, 702) | (588, 80, 649) |
| 112 | (-244, 74, 605) | (84, 75, 767) | (385, 74, 754) |
| 128 | (-393, 70, 523) | (-154, 70, 698) | (142, 69, 731) |
| 144 | (-453, 73, 379) | (-282, 73, 531) | (-21, 70, 612) |
| 160 | (-407, 84, 238) | (-299, 84, 354) | (-98, 85, 442) |
| 176 | (-257, 104, 100) | (-207, 104, 166) | (-92, 99, 226) |
| 192 | (-4, 133, -43) | (-4, 133, -43) | (-4, 133, -43) |

- The start points are where the tentacle tips of the +x side are at boss animation frame 40 (game frame
  80): nodes 0x1F, 0x0F, 0x17 in world coordinates are (491, 510, -366), (579, 154, -242), (709, 336, -487)
  [M]. So the balls leave the tips, sweep forward along the +x wall, cross the room in front of the boss at
  z up to 767 and come back along the other side into the body.
- Reach on the floor [M, arithmetic; player positions are at y = 0]: `sqrt(195.5^2 - ball y^2)`: 0 above
  y = 195 (balls 0 and 2 for their first 48 frames), 125 at y = 150, 168 at y = 100, 182 at y = 70.
- With the push-out circle of 555 around (0, 0, -350) and the barrier at z = -300 a player can stand
  between z = -300 and 960; the three balls of one group cover a band about 300..400 wide that passes over
  most of that area, and the second group mirrors it 40 frames later [M].

### The flame (`Boss06FlameProc` 0x17ACB0, one task) [H]

Parameter block {flame-on flag, body node}. The task owns 128 slots of 0x3C bytes and one quad buffer of
128 camera-facing sprites (`0x1513D0(6, 0x12, 0x80, 1, ...)`, texture `*0x3DFE80`). Its dt is the enemy dt;
nothing moves while the game is paused (`0x18CE40`).

- Each frame: spawn timer -= dt; origin = world position of boss node 0x3B; direction = normalize(node
  0x3B - node 0x35).
- Free slot, flame-on flag set, timer <= 0: timer = 1.0 (**one puff per frame**, 179 per flame at dt = 1);
  position = origin; direction as above; size = 256 + random 0..64; growth = 2 + random 0..2; speed = 20;
  slow-down = 0.2 + random 0..0.1; angle = random 0..360; spin = random -2..2; age = 0; age rate = 1 / 128.
- A flying puff, in this order: `position += direction * speed * dt`; `direction.y += 0.001 * dt` (not
  renormalized); if `y <= 0.4 * size`: `y = 0.4 * size`; **`hdAsPlayersHitBySphere(0.4 * size * (1 - age),
  position, description)`**; `size += growth * dt` (not below 0); sprite drawn with the old size, turned by
  the angle, color (255, 128 - 64 age, 32 - 16 age, 255 - 255 age); `speed -= slow-down * dt`, not below
  1.0; `angle += spin * dt`; `age += dt / 128`; at age >= 1 the slot is free (128 frames).
- Hit description: {word 0 = 0, damage **50.0**}. The hit distance is `67.5 + 0.4 * size * (1 - age)` in 3D
  from the puff center.
- Sound: while the flag is set the loop `0x2D5A1C` (id 0x3E) is started if it is not playing (`0x18CF40`);
  with the flag clear it is stopped (`SeLoopStop`). Its volume is set every frame: `0x15FE` normally, 0
  while game flags `0x9` are set or dt <= 0.
- Geometry [M, computed]: during the flame-on window the mouth (node 0x3B) is at about (x, 72..82, 4..42)
  in the world with x swinging -66..66; the direction points forward and 32..38 degrees down, and its yaw
  swings between -18.6 and +18.6 degrees with a period of 48 animation frames (96 game frames): -18.7 at
  animation frame 64, +18.6 at 76, -18.6 at 88, +18.6 at 100, ... , -18.5 at 136, then straight ahead and
  rising (pitch -16 at 144). Because the direction points down, a puff is at the height clamp `0.4 * size`
  (102..128, rising with the size) from its first frame, and it travels along the floor: about 170 after
  10 frames, 300 after 20, 400..430 after 30, 470..540 after 40.
- Danger zone [M, arithmetic]: a player on the floor is hit only while the hit distance is larger than the
  puff's height, which holds for the first 43..58 frames of a puff (floor reach 136..148 at the start, 100
  at 30 frames, 0 at the end), i.e. up to about 490..690 from the mouth. So the flame burns a strip about
  270 wide from the boss's front (z about 20) to z about 500..700, swinging 18.6 degrees to both sides; the
  rest of a puff's life (to 128 frames, 600..850 from the mouth, size up to 830) is only visible.
- Puffs cannot be shot, ignore walls and are not removed by the option attack. The task ends when the body
  node's state is 0x13 (loop sound stopped, buffer freed).

### Tentacle glows (cosmetic, in the boss task) [H]

Per slot i (0..5): position = tip + 0.2 * (tip - previous node), with tip = node table [5 + i] and the
node before it (0x12, 0x1A, 0x22, 0x0E, 0x16, 0x1E); the normalized direction is stored but not read.
Timer -= dt; at <= 0: if off: on for `(2 + random 0..2) * 60` = 120..240 frames with a
`VFXND_DischargeSprite` (kind 9, flag `0x10000`): texture `*0x3DFE6C`, 1, 0x20 sprites, following the slot
position, time step = the boss's dt; `+0xA0` = 2..4; values 128, 160, 2, 4, 2, 4, 0.1, 4; colors (96, 32,
255, 255) -> (32, 128, 255, 0); if on: the effect is told to fade out and the slot waits `(2 + random 0..1) *
60` = 120..180 frames. All six timers start at 0, so all six glows switch on in the first frame.

### Death [H]

`hdAsEnemyTakeHitsPart` returns 2 in the frame the body's hit points reach 0 (it has already added the
score and the kill count): `EW + 0x6C98 = 1`; body node state 0x13; one yield (the flame task and the six
ball tasks see state 0x13 and free everything); for the 3 parts: hit list freed, part effects released
(`0x18E410`), node unlinked (`0x191690`), the two extra nodes freed, the pool models of parts 0 and 2
returned (`0x191AC0`); both path models returned; living glow effects told to end; task end. The same
clean-up runs when something else puts state 0x13 into the node. `EW + 0x6C9C` is not written again (it
keeps the value of the frame before) and `ScreenFadeOff` is not called. No death animation or effect in
this code (demo 3 shows it).

## 3. Helpers

There are no helper enemies, and nothing in this fight has its own hit points besides the boss.

| Piece | Routine | Model | Can be shot | Damage to players | Count | Ends |
|---|---|---|---|---|---|---|
| Energy ball | `Boss06ST6Proc` 0x179E70 | none (ribbons + glow); position from `boss06C` / `boss06B` nodes 1..3 | no | 100 within 195.5 | 6 tasks; 3 + 3 per swipe | after 192 frames (path animation end) or with the boss |
| Flame puff | `Boss06FlameProc` 0x17ACB0 | sprites | no | 50 within `67.5 + 0.4 * size * (1 - age)` | pool of 128, one per frame for 179 frames | after 128 frames or with the boss |
| Path models | pool ids 0x39, 0x3A, no routine | `boss06C`, `boss06B`: three boxes of +-100 each, vertex color (0, 0, 0, 0), material (150, 150, 150, 0), no texture | no | - | 1 each | with the boss |
| Face | part 2 of 0x17B4C0, pool id 0x3B | `boss06D` | no (absorbs) | - | 1 | with the boss |
| Head sphere | part 1 of 0x17B4C0 | none | yes | - | 1 | with the boss |
| Tentacle glows | `VFXND_DischargeSprite` | effect | no | - | 6 | with the boss |

The path models are drawn every frame (`0x18EB10`), but all their colors have alpha 0: they are invisible
markers [M]; a port only needs their node tracks.

## 4. Start and end of the fight

- The boss task yields in a loop until `EW + 0x6C94` is nonzero; nothing is built before that, so no boss
  model exists during the intro demo [H] (0x17B4C0). The game-side set-up is in section 1.
- First frame: boss at (0, 0, -350), idle. The two path animations are set to their start at set-up and
  play once (192 frames) with the ball flags off, which has no effect [H]. The first swipe starts 256 frames after the fight starts, its balls at 336 and 376. The players start at
  (-150, 600) and (-15, 600).
- Gauge [H]: `+0x6CA0` = 100.0 (a constant, not the max field) every frame; `+0x6C9C` = boss hit points
  every frame.
- Camera point `+0x6CA4` [H]: the body node's position = (0, 130, -350), constant. Camera limits as for
  the other boss rooms (`hdAsCameraSetBossLimits`, logic_stage_player_2.md).
- End [H]: `+0x6C98 = 1` in the frame the hit points reach 0; no delay. Then demo 3, `JGL03.wav`, the result
  screen, and the ending (section 1).

## 5. Delta-morph (.dma) and UV animation files

- Only `boss06D.fbc` (the face) has a `Dma.fbc`. The boss task calls `0x18D570(face model)` once (morph
  animation 0 bound to every atomic, time 0, loop; speed 0.5 from `0x14DE60`, see logic_boss00.md) [H]. No
  per-frame morph step is called for the face model (the only `0x14C0D0` calls are for the boss model and
  the path models, layer 0), so as in boss05 the morph runs at its set-up speed [M].
- `boss06D.dma` (layout as in logic_boss00.md) [H]: one target, four frames: {0 -> 0.5, 1.3333 s, next 1},
  {0.5 -> 0, 1.3333 s, next 2}, {0 -> 1, 1.3333 s, next 3}, {1 -> 0, 1.3333 s, next 0}: one half and one
  full swell, 5.333 s of animation time = 256 game frames per loop, the length of the boss's animations
  [M: the face's expression moving]. The target is in the `DMorphPLG` chunk of `boss06D.dff` (8353 bytes,
  not decoded).
- The face model in boss space (through node 3's matrix, idle): x -230..230, y 274..489, z -252..241: it
  sits on top of the body, not on the neck [M, computed].
- UV animation: there is no `Uva.fbc` in `BOSSST06.FBC`; two materials of `boss06A.dff` carry a `UVAnimPLG`
  chunk (and MatEffects), but no routine here drives them [H for the files, M that they stay still].
- A port can skip both: the face then is a rigid shell that follows boss node 3. Nothing in the game logic
  reads the morph.

## 6. Sounds and music

Records `{id, volume, pitch}` [H]; files from fbc_list.py on `data/AS/DATA/AS/SOUND/SE_BANK3.FBC`.

| Record | Id | Volume / pitch | Bank 3 file | Use |
|---|---|---|---|---|
| `0x2D5A10` | 0x3B (59) | 0xAFF / 0x1000 | `SE030.vag` | each group of three balls starts (`0x18CF90`; twice per swipe) |
| `0x2D5A1C` | 0x3E (62) | 0x15FE / 0x1000 | `SE033.vag` | flame, looping while the flame-on flag is set (`0x18CF40`, `SeLoopStop`, `SeSetVolume`) |
| `hdAsSePlay(0x49)` | 0x49 (73) | - | `SE044.vag` | a shot damages the head |

Music (`0x15CF50`, table `0x3A0820`, 76-byte entries) [H for the table]: fight = track stage + 7 = 13 =
`BGM10.wav` (the bosses of stages 0..5 use `BGM09.wav` and `BGM08.wav` in turn; only this fight has
`BGM10.wav`); 0x14 `JGL03.wav` once `+0x6C98` is set; no way-in jingle (section 1).

## 7. Other things a port needs

- Effect kinds by name (table `0x2D3230`, 48-byte records) [H]: only 9 `VFXND_DischargeSprite` (0x13AC30;
  tentacle glows and ball glows), plus the shared hit effect. Ribbons and flame puffs are not effects: the
  tasks fill their own quad buffers (ribbon texture `*0x3DFE6C`, flame texture `*0x3DFE80`).
- Camera shake, vibration, screen tint [H]: only during the flame-on window, every frame: `CameraShake(0.5 *
  dt, 0, 1.0, 1.0)`, vibration (1.0, 1.0, 0x7F) and `ScreenFadeOn` + `ScreenFadeStart(120, (255, 255, 255,
  192) -> (255, 255, 255, 0))`. As the fade is restarted every frame it stays at its start color for the
  179 frames and then fades out over 120 [M: a white veil over the screen while the fire burns].
- Per-difficulty values [H]: the score (above), the time limit, and the players' own hit points (100 / 85 /
  70 / 1, logic_stage_player.md). Nothing else.
- Colors [H]: glows (96, 32, 255, 255) -> (32, 128, 255, 0); ribbons (192, 192, 255) at the head to (27,
  132, 255) at the tail; flame (255, 128, 32, 255) -> (255, 64, 16, 0).
- Models [H] (rwps2.py info): `boss06A.dff` one mesh, 3407 vertices, 5860 triangles, 63 bones, 7 materials
  (`boss07_01`, `_04`, `_02`, `_01`, `_03`, `_05`, `_04`); `boss06D.dff` 346 vertices, 580 triangles, 1
  material (`boss07_01`, MatEffects); `boss06B.dff` / `boss06C.dff` 3 boxes of 12 triangles each. Textures
  in `boss06Tex.rp2`: `boss07_01`, `boss07_06`, `boss07_04`, `boss07_02`, `boss07_03`, `boss07_05` (256 x
  256), `boss07_02Spec` (128 x 128). Everything is drawn at scale 1.
- Draw list: boss model, face model (matrix of node 3), the two invisible path models, six glows, up to 36
  ribbons, up to 128 flame sprites. No blob shadow is requested for the boss.
- Room [H] (`BSTAGE06.FBC`, only `MapModel.fbc`): `as_map06B.rp2` (drawn map, 1511 triangles, x and z to
  +-2414, y down to -2396: the surroundings are a deep shaft, only to look at), `as_map06Bcoli.rp2` (walls,
  56 triangles) and `as_map06Bcoli2.rp2` (floor, 28 triangles at y = 0). Floor and walls have the same
  outline, an octagon with small notches at both ends, symmetric in x and z: (+-900, 0), (+-900, +-400),
  (+-400, +-900), (+-270, +-900), (+-250, +-960), (0, +-960); walls from y = 0 to 1110. The wall file also
  has one straight low wall across the room at **z = -300** from x = -908 to 900, y -50..50 (8 quads): the
  barrier in front of the boss [M: it keeps the players in z > -300]. No pits, no holes in the floor,
  nothing else in the room.
- Where a player can be [M]: inside the octagon, in front of z = -300, and outside the circle of radius 555
  around (0, 0, -350) (it reaches z = 205 on the center line and meets the barrier at x = +-553). The boss
  model itself reaches x +-585..770, z -911..426 in the world.
- Heights: player positions are at floor height (y = 0). The balls test from their node height (70..526),
  the flame puffs from `0.4 * size`.
- The face part's node stays at the world origin with radius 64 and takes hit records that nobody reads: a
  shot that passes within 64 of (0, 0, 0) is stopped there [H for the code, M that it is an oversight; the
  point is inside the push-out circle, 350 in front of the boss's center].
- The ball tasks run their hit test even while dt is 0 (game flags `0x9`) and do not ask `0x18CE40`; a
  ball that is on keeps hitting at its place while the game is paused, limited only by the players'
  invulnerability timers [H for the code, M for the effect].
- The enemy time scale multiplies everything except the hit lockout and flash timers.

## Not determined

- Whether the animation-end callback runs at the wrap of a looping animation (the state machine needs it
  to; same open point as boss05), and whether the frame of the wrap is exactly 256 / 512 game frames.
- The exact heights at which the players' shots fly and how their segment tests choose between the head
  sphere and the body sphere (taken from logic_weapons.md, not rechecked here); so the windows in which the
  head can be hit are an estimate.
- What the two story screens 0x1C and 0x1D and result 2 of `hdAsCtlProc` show (the ending), and what demos
  2 and 3 look like for this boss.
- The meaning of hit description word 0 (2 for the balls, 0 for the flame) on the player side.
- Whether the face's morph really advances without a per-frame step call, and whether the `UVAnimPLG`
  materials of the boss model move.
- Whether the path models are really invisible (alpha 0 in vertex and material colors; the draw mode was
  not followed).
- How the white screen tint looks (blend mode of the fade layer), the looks of the ribbons, glows and flame
  sprites (textures `*0x3DFE6C`, `*0x3DFE80`), and of the animations beyond the node positions computed.
- Whether the tinted color or the white one is shown in the "on" half of the hit flash (read as in boss00).
- Why node table entries [3] and [4] (nodes 0x2B, 0x28) exist; the unread fields: stats speed, `+0x24`,
  `+0x28`, word `+0x10`; B `+0x64` = 20.0 of parts 0 and 1 (a contact damage that is never applied).
- Whether the wall at z = -300 (y -50..50) stops the players the way full-height walls do (the wall test
  was not re-read for a wall that starts below the floor).

## Proposed names

```
0017b4c0	Enemy53_hdAsBoss06Proc	boss: 3 parts, 2 path models; idle, 3 swipes (states 1, 8), flame (0xD, 9, 0xE)
0017acb0	Boss06FlameProc	128 puffs, one per frame while the flag is set; sphere hits, damage 50
00179e70	Boss06ST6Proc	one energy ball: sphere 128 at a path node, damage 100; six ribbons and a glow
0017c680	hdAsBoss06AnimEnd	1 -> 8 (anim 3); 0xD -> 9 (anim 5); 9 -> 0xE (anim 6); 8 / 0xC / 0xE -> 0 (anim 0)
0017c660	hdAsBoss06PathAnimEnd	clears the three ball-on flags of a group
```

---

Part of the [MiSTer Boomer Shooter Collection](../../../README.md).
This project was developed with the assistance of AI.
