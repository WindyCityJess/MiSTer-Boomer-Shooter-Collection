# Alien Syndrome (PS2): the stage 4 boss room (boss04)

How the fifth boss fight works, read from the decompiled listing (`data/ghidra/annotated`), the tables in
`AS.ELF` and the unpacked files. Same conventions as [logic_boss00.md](logic_boss00.md),
[logic_boss01.md](logic_boss01.md), [logic_boss02.md](logic_boss02.md) and [logic_boss03.md](logic_boss03.md),
which describe everything shared (enemy ids, placement and pool tables, parts / nodes / block B, the three
hit functions, `EW + 0x6C94 / 0x6C98 / 0x6C9C / 0x6CA0 / 0x6CA4`, sound ids = slots of `SE_BANK3.FBC`):
**[H]** the code or data shows it directly, **[M]** mechanics shown and meaning inferred, **[L]** a guess
that fits; `(0x......)` is the function a claim comes from. "dt" is about 1.0 per 1/60 s frame (times the
enemy time scale `EW + 0x6C90`). All speeds and timers are per 1/60 s frame; animation frames are on the
24-per-second timeline of the files. Everything marked [H] was read in the listing or dumped from the ELF /
files. The calls whose arguments matter (animation indexes, event frames, node table indexes of the fireball
task) were also checked in the raw MIPS code with the small disassembler of the boss03 work; the listing and
the MIPS agree everywhere here. Positions of skeleton nodes were computed from the `.anm` files with
`rwchar.py`'s posing code and multiplied by the model scale (1, 1, 0.7). Nothing here was verified by running
the game.

The fight is a "whack-a-mole": the floor has **12 holes**, 2 large and 10 small. The boss ("Boss04", a
worm-like head with two arms) rises from one of the two large holes, attacks once and sinks again; ten small
worms ("Boss04_zako") rise from the small holes, attack once and sink. Everything is run by **one task**,
`Enemy42_hdAsBoss04Proc` (0x174B30), which starts two helper tasks for the boss's two attacks:
`Boss04FlameProc` (0x1738E0, the flame breath) and `Boss04HFlameProc` (0x174140, six homing fireballs).
Nothing moves across the floor: boss and worms only change holes (the boss) or stay in their own hole (the
worms).

## What a port needs

### Numbers

| Item | Value |
|---|---|
| Boss | id 0x2D; hit sphere radius 256 at (hole x, world y of skeleton node 0x18, hole z): y about 185 when up, -326 when down; model scale (1, 1, 0.7) |
| Boss holes | 0: (-400, -300); 1: (400, 300); chosen at random (50 / 50) at every rise |
| Hit points | 100 (max 100), all difficulties; resistance 70 %: takes weapon damage * 0.3 (333 weapon damage in all); score 500000 |
| When it can be hit | only from the start of the rise to the end of the sinking animation (node flags `0x2 | 0x4 | 0x8` cleared at the rise, set again when the sinking animation ends) |
| Speed-up | at hit points <= 50 every timer and animation of the boss task runs at `dt * (1.5 - hp / 100)`: 1.0 at 50, 1.5 at 0 |
| Boss cycle (dt = 1) | hidden 240; rise 120; one of two attacks at random: flame breath 540 or fireballs 114; sink 144 |
| Flame breath | boss turns one full circle (eased, 360 frames, direction random) while one flame puff per frame leaves the mouth: damage 32, hit distance `67.5 + 0.4 * size * (1 - age)`, size 256..320 growing 1..2 per frame, life 128 frames, speed 20..24 falling by 0.2..0.4 per frame to 1; reach about 270..750 [M] |
| Fireballs | 6 at once, 50 frames into the animation: speed 18..20 falling by 0.2 per frame to 8..10, steering 0.03..0.04 toward the nearest player, life 240, damage 32, hit distance 91.5; walls ignored |
| Small worms | 10, id 0x2E, radius 64, hit points 30, resistance 0, score 200 each; each in its own hole; once killed it never comes back |
| Worm cycle (dt = 1) | hidden 120..180 (random each time); rise 80; then by distance to the nearest player: <= 320 head swipe (94 frames, damage 45), <= 640 shot (72 frames, one straight bullet, damage 30, speed 8, 60 frames), farther: waits 120; sink 100 |
| Holes as obstacles | players are pushed out of every hole all the time: distance >= 268 + player radius from the 2 large holes, 68 + player radius from the 10 small ones |
| Contact damage | none (no body-hit call in this fight) |
| Boss gauge | max `EW + 0x6CA0` = 100; current `EW + 0x6C9C` = boss hit points |
| Camera point | `EW + 0x6CA4` = (0, 0, 0), constant |
| Death | boss hit points <= 0: 500000 points, `EW + 0x6C98 = 1` in the same frame, everything released at once |
| Sounds (bank 3 slots) | 0x32 something rises, 0x3B fireballs, 0x2A fireball launch, 0x3E flame loop, 0x30 worm swipe, 0x31 worm shot, 0x38 worm killed, 0x49 hit |
| Music | track 11 = `BGM09.wav` during the fight (stage + 7); `JGL07.wav` before, `JGL03.wav` after, as in boss00 |

### Sequence

1. Boss phase as in boss00: `BOSSST04.FBC` is loaded, the pools are built, the one placement record (id 0x2D)
   starts the boss task. The task at once puts a fire effect into each of the 12 holes, then does nothing
   until the intro demo has set `EW + 0x6C94`; then it builds the boss and the ten worms (all posed
   underground, animations frozen) and starts the two helper tasks.
2. The players start at (-150, 0) and (-15, 0), between the two large holes. The worms come up first (120
   to 180 frames in, each on its own random timer); the boss comes up after 240 frames in one of the two
   large holes, facing the nearest player.
3. Each time it is up, the boss does one attack: either it breathes fire while turning a full circle on the
   spot (the players have to walk around the hole ahead of or behind the flame, or stay out of its reach of
   several hundred units), or it throws six homing fireballs. Then it sinks, stays down for 240 frames and
   rises again in a hole picked at random. It can only be shot while it is up.
4. The worms harass in the meantime: swipe at a player next to their hole, shoot at one within 640 units, or
   just look around. They can be killed for good (30 hit points).
5. Under 50 hit points the whole boss task (boss and worms) speeds up, to 1.5 times at the end.
6. Boss hit points at 0: score, `+0x6C98 = 1`, the task and its helpers end. `hdAsGameUpdate` then runs demo
   3 as for boss00.

## 1. Room set-up

### Tables [H]

- Placement table `0x2D3E50[4]` = `0x3A17B0`: one record, then the end marker 0x3C:

| Record | Id | Position | Rotation | Words 8-10 | Starts |
|---|---|---|---|---|---|
| `0x3A17B0` | 0x2D | (0, 0, 0) | 0, 0, 0 | 1.0, 1.0, 1.0 | `Enemy42_hdAsBoss04Proc` |

  The routine never reads the record: all positions come from the hole table `0x2D56F0`.
- Model pool table `0x2D3E10[4]` = `0x3A13E0` (16-byte records `{id, count, 0, 0}`, in model order; stage
  5's table starts right after the second record, at `0x3A1400`, with id 0x35):

| Model index | Id | Instances | Model (container order of `BOSSST04.FBC`) | Used as |
|---|---|---|---|---|
| 0 | 0x2D | 1 | `boss04A.fbc`: `boss04A.dff` (skinned, 30 bones), `boss04A_00..04.anm` | the boss |
| 1 | 0x2E | 10 | `boss04B.fbc`: `boss04B.dff` (skinned, 15 bones), `boss04B_00..05.anm` | the ten small worms |

Container order (fbc_list.py on `data/AS/DATA/AS/ENM/BOSSST04.FBC`): slot 0 `boss04Tex.rp2`, slot 1
`boss04A.fbc`, slot 2 `boss04B.fbc`; inside each only slot 0 `Model.fbc` and slot 1 `Anm.fbc` [H].

- Type table `0x3A26E0` (0x30-byte records) [H]: index 42 (id 0x2D) = `hdAsBoss04Proc` 0x174B30, word
  `+0x24` zero; index 43 (id 0x2E) is all zero: a model pool and the id of the task-less worm nodes. The two
  attack routines are not in the table; they are started with `TaskCreate` (names `"Boss04HFlameProc"` at
  `0x3A1830`, `"Boss04FlameProc"` at `0x3A1850`).

### Templates and stats [H]

Template = 0x8C bytes (only id and radius nonzero); stats = 0x38 bytes.

| Kind | Template / stats | Name | Id | Radius | Hit points | Max | Speed | `+0x24` | `+0x28` | Resistance % | Score | Word `+0x10` |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Boss | `0x2D5580` / `0x2D5510` | "Boss04" | 0x2D | 256 | 100 | 100 | 4 | 1.0 | 10.0 | 70 | 500000 | 0x3C |
| Worm | `0x2D560C` / `0x2D5548` | "Boss04_zako" | 0x2E | 64 | 30 | 30 | 4 | 1.0 | 10.0 | 0 | 200 | 0x1E |

Used: radius, hit points, max, resistance, score. The speed 4, `+0x24`, `+0x28` and word `+0x10` are not
read by these routines. Difficulty [H]: nothing varies; `0x18CEB0` is not called.

### The hole table `0x2D56F0` (12 positions, y = 0) [H]

| Index | Position (x, z) | Used by | Push-out radius |
|---|---|---|---|
| 0 | (-400, -300) | boss hole A; also the boss's start position | 268 |
| 1 | (400, 300) | boss hole B | 268 |
| 2 | (-700, -900) | worm 1 | 68 |
| 3 | (0, -900) | worm 2 | 68 |
| 4 | (800, -700) | worm 3 | 68 |
| 5 | (400, -400) | worm 4 | 68 |
| 6 | (1100, -100) | worm 5 | 68 |
| 7 | (-1100, 100) | worm 6 | 68 |
| 8 | (-400, 400) | worm 7 | 68 |
| 9 | (-800, 700) | worm 8 | 68 |
| 10 | (0, 900) | worm 9 | 68 |
| 11 | (700, 900) | worm 10 | 68 |

The drawn map (`as_map04b.rp2`) has matching pits: rims at radius 269..364 around the two boss points and
from radius 71 around the ten worm points, floor sunk to y = -49 around them [H, measured]. The collision
files have no pits (see section 7): the push-out below is what keeps players out.

### Skeleton node tables [H]

- `0x2D56A0` (boss model): [0] 0x18 (height of the hit sphere); [1] 0x13, [2] 0x14 (flame: direction from
  node 0x13 to node 0x14, origin node 0x14); [3] 2, [4] 9 (the two arm roots); [5..10] 4, 0xB, 6, 0xD, 8,
  0xF (fireball origins: nodes 4, 6, 8 on the arm rooted at node 2 and 0xB, 0xD, 0xF on the arm rooted at
  node 9).
- `0x2D56D0` (worm model): [0] 4 (height of the hit sphere); [1] 5 (bullet origin); [2] 0xA, [3] 0xB (not
  read); [4] 0xC (swipe base); [5] 0xD (not read); [6] 0xE (swipe tip).

### What the boss task builds (0x174B30) [H]

Before the wait for `EW + 0x6C94`: 12 effects `VFXND_FireLine` (kind 0xB, flag 0x10000, through `0x1425D0`),
one per hole at the hole position with y = -128: holes 0 and 1 with scale 1.5 and count 0x20, the others
scale 1.0 and count 0x10; direction (0, 512 * scale, 0); sizes 32, 16, 24, 8, 16 times the scale; 30, 60,
0.1; colors (255, 224, 224, 255) -> (255, 128, 32, 255). They burn for the whole fight (also during the intro
demo) and are told to end at the boss's death [M: fire glowing in the pits].

After `EW + 0x6C94` becomes nonzero: 11 parts of 0xBC bytes (layout as in boss00), each with an animation
event record at part `+0xB0` {type 0, done flag, frame}:

| Piece | Set-up |
|---|---|
| Boss (part 0) | the task's own node, template / stats above, pool id 0x2D; model shown, animation 1 (the rise, frozen at frame 0 = underground), animation-end callback `0x176560`; E position and model position = hole 0; model scale (1.0, 1.0, 0.7); node flags `|= 0x1 | 0x2 | 0x8`; B: color 255, size factor 1.5, B `+0x64` = 20.0 (not read here) |
| Worm i = 1..10 (parts 1..10) | new task-less node (`0x191720`), template / stats above, pool id 0x2E; model shown, animation 1 (frozen at frame 0 = underground), callback `0x176420`; E and model position = hole i + 1; node flags `|= 0x1 | 0x2 | 0x8`; B: color 255, size factor 1.0, B `+0x64` = 10.0 |

Per piece two floats {animation speed factor s, hidden timer}: s = 0 for all; timer = 240 for the boss and
`(2 + random 0..1) * 60` = 120..180 for each worm. Per worm a 0x38-byte record {wait timer, swipe tip,
swipe base, previous tip, previous base, trail effect}. Two hit descriptions: swipe = damage 45.0, worm
bullet = damage 30.0. Then the tasks `Boss04HFlameProc` (priority 0x7FFF, stack 0x400, parameter block
{command, boss node}) and `Boss04FlameProc` (stack 0x2800, parameter block {flame-on flag, boss node}).

Node flags (logic_enemies_stage0.md): `0x1` not an obstacle for other enemies, `0x2` not a missile target,
`0x4` cannot be hit, `0x8` takes no damage. The start value is `0x1 | 0x2 | 0x8` (flag `0x4` is first set
when a piece sinks for the first time); the hit sphere is then 145 (worm) or 326 (boss) under the floor.

### Animations [H] (rwchar.py anim; lengths in 24-per-second frames; played at 0.5 per game frame times dt')

| Model | Index: file | Frames | Game frames | Used for |
|---|---|---|---|---|
| boss | 0: `boss04A_00.anm` | 60 | 120 | idle, state 4 (lasts one frame, see below), looping |
| boss | 1: `boss04A_01.anm` | 60 | 120 | rise, state 0xC: from 326 under the floor (frame 0) through the floor (node 0x18 at y = 21 at frame 25) to an overshoot (frame 40) and the idle pose; event at frame 25 |
| boss | 2: `boss04A_02.anm` | 270 | 540 | flame breath, state 1; the flame window is frames 50..230 (game frames 100..460) |
| boss | 3: `boss04A_03.anm` | 57 | 114 | fireballs, state 8; arms spread by frame 25, the launch event |
| boss | 4: `boss04A_04.anm` | 72 | 144 | sink, state 0xD, mode once: back under the floor (node 0x18 at y = -72 at frame 60, -326 at the end); event at frame 60 |
| worm | 0: `boss04B_00.anm` | 39 | 78 | idle / waiting, state 4, looping |
| worm | 1: `boss04B_01.anm` | 40 | 80 | rise, state 0xC (node 4 from y = -145 to +113) |
| worm | 2: `boss04B_02.anm` | 47 | 94 | head swipe, state 1; damage from frame 20 on; the head sweeps left-back, front, then right |
| worm | 3: `boss04B_03.anm` | 36 | 72 | shot, state 8; bullet at frame 15 |
| worm | 4: `boss04B_04.anm` | 50 | 100 | sink, state 0xD, mode once; also played when the worm is killed (state 3) |
| worm | 5: `boss04B_05.anm` | 51 | 102 | not used by the code (the worm falls forward: a death animation left out) |

Animation speed [H]: the step written last each frame is `s * dt'` (`0x14C0D0`, layer 0) with s = the
piece's speed factor: 0 until the piece rises for the first time (so the start pose is held), 0.5 from then
on and never reset. (An earlier `0.5 * dt'` write in the same frame is overwritten before the animation is
advanced in the draw call `0x18EB10`.)

## 2. The boss (0x174B30)

### Position, yaw, model [H unless noted]

- Model position = the chosen hole (x, 0, z); it only changes at a rise. There is no movement code.
- Node position (hit sphere center) = (model x, world y of skeleton node 0x18, model z), written every frame;
  node rotation = model rotation. Node 0x18 is at y = 185 in the idle pose (179 during the flame, 198 at the
  fireball launch, -326 underground) [M, computed].
- Yaw (model `+0x1C`, degrees; 0 looks along +z): set by the rise and by the flame turn, below.
- The model is drawn with scale (1, 1, 0.7).
- Time step dt' [H]: `dt` while hit points > 50; else `dt * (1.5 - (0.5 / 50) * hp)`. It drives everything in
  the boss task: the boss's and the worms' timers, animations, flame turn. The two helper tasks use the plain
  dt, so flame puffs and fireballs do not speed up.

### Each frame [H]

1. Node state 0x13 (told to end): the clean-up of "Death" below.
2. If paused (`0x18CE40`): only steps 8-10.
3. dt' as above. Hits: boss `hdAsEnemyTakeHitsPart(node, node, B)`: return 2 = death, return 1 = the model
   flashes 3 times (`0x18E730(1.0, model, flash, 3)`); each worm `hdAsEnemyApplyHits(node, B)`: nonzero = the
   worm dies (section 3).
4. Boss state machine (table below).
5. The ten worms (section 3).
6. All 11 pieces: hit list freed, hit flash (`0x18E600`) and lockout timers (`hdAsEnemyTimers`) with the
   unscaled dt.
7. Hole push-out: `0x18F2E0(268, hole)` for holes 0 and 1 and `0x18F2E0(68, hole)` for holes 2..11: every
   active player nearer (3D) than `radius + P + 0x4C0` (the player's own radius) to the hole center is moved
   out to exactly that distance, y kept. This runs whatever is in or out of the hole, also for dead worms.
8. Tint `0x18CE60(hp, max)` (redder as hit points fall) on the boss model, white during the "off" half of its
   hit flash; the worms keep their B color (255, 255, 255, alpha). For all 11: node position and rotation
   from the model, animation step `s * dt'`, draw (`0x18EB10`; the animation only advances when the game is
   not paused).
9. Per worm: previous tip / base = tip / base; base = position of node 0xC; tip = base + 1.1 * (position of
   node 0xE - base).
10. `EW + 0x6CA0` = 100; `EW + 0x6C9C` = boss hit points; `EW + 0x6CA4` = (0, 0, 0) (copied from the zero
    vector at `0x39FD10`).

### Hit rules [H]

| Target | When | Rule |
|---|---|---|
| Boss sphere (radius 256) | states 0xC, 4, 1, 8, 0xD (node flags = `0x1`) | `hdAsEnemyTakeHitsPart` (0x18DA30): `hp -= damage * 0.3`, hit effect (size 1.5), per-player lockout, combo + 1, combo time + 30, sound 0x49; return 1: flash; return 2: death |
| Boss sphere | state 0 after the first sinking (flags `0x1 | 0x2 | 0x4 | 0x8`) | cannot be hit, shots pass, no missile lock; the sphere is 326 under the floor anyway |
| Boss sphere | state 0 before the first rise (flags `0x1 | 0x2 | 0x8`) | could stop a shot but takes no damage; sphere center at y = -326, top at -70 |
| Worm sphere (radius 64) | the same flag rule per worm | `hdAsEnemyApplyHits` (0x18DEC0): `hp -= damage` (resistance 0), 30 hit points; a kill gives 200 points, death effect in the id color (180, 160, 160, 255) (`0x191290`), kill sound 0x38 (`0x1911D0`), combo |

One sphere per piece, no weak point, no damage factor other than the resistance. The boss can be hit from
the first frame of the rise to the last frame of the sinking animation: 379 frames per cycle with the
fireball attack, 805 with the flame breath (at dt' = 1) [M, arithmetic]. Whether shots reach the sphere
while it is still mostly under the floor depends on the shot test (3D sphere against the shot's height); a
port can simply treat the boss as hittable while its head is above the floor [M].

### States [H]

Event = the one-shot animation event of the part (`0x18EB60`: fires once when the animation frame reaches the
value; the done flag is cleared when a state starts). "End" = animation-end callback `0x176560`.

| State | Animation | What happens | Ends |
|---|---|---|---|
| 0 hidden (start state) | whatever was last (frozen 1 at first, then the end of 4) | hidden timer -= dt' (starts at 240) | timer <= 0: timer = 240; hole = random 0 or 1; model position = that hole; s = 0.5; animation 1; node flags `&= ~(0x2 | 0x4 | 0x8)`; target = `hdAsEnemyNearestPlayer(model position)`; yaw = direction to it (`0x146680`: atan2(dx, dz) in degrees), or random 0..360 with no player; state 0xC |
| 0xC rise | 1 | event at frame 25 (game frame 50): sound record `0x2D54D0` (id 0x32), `ScreenFadeStart(60, (255, 255, 255, 192), (255, 255, 255, 0), 0)` (0x1435D0), burst `0x142460(1.0, model position, 1)` (below). Target replaced by the nearest player when dead or frozen (`0x18EC20`); with a target, yaw = direction to it, every frame | End (120 game frames): state 4, animation 0, mode loop |
| 4 choose | 0 | at once: r = random 0 or 1. r = 0: state 1, animation 2, start yaw = current yaw, turn progress = 0, turn rate = 1 / 360, turn direction = random 0 or 1. r = 1: state 8, animation 3, target = nearest player (not used afterwards) | the same frame |
| 1 flame breath | 2 | flame-on flag = 0; while the animation frame is > 50 and < 230: `ScreenFadeOn` (0x1435B0) and `ScreenFadeStart(60, (255, 255, 255, 192), (255, 255, 255, 0), 0)` every frame, `CameraShake(0.5 * dt', 0, 1.0, 1.0)`, pad vibration `0x18CD60(1.0, 1.0, 0x7F, 0, 0)` when dt' > 0; progress p += dt' / 360 (max 1); yaw = start + 180 + 180 * c with c = cos(pi * p), negated when the direction is 1; yaw wrapped to 0..360; flame-on flag = 1 | End (540 game frames): state 0xD, animation 4, mode once |
| 8 fireballs | 3 | event at frame 25 (game frame 50): fireball command = 1, sound record `0x2D54DC` (id 0x3B) | End (114 game frames): state 0xD, animation 4, mode once |
| 0xD sink | 4, once | event at frame 60 (game frame 120): burst `0x142460(1.0, model position, 1)` | End (144 game frames): state 0, node flags `|= 0x2 | 0x4 | 0x8` |

Notes:

- The attack choice is a fresh 50 / 50 roll every time, as is the hole; nothing depends on hit points except
  dt'. There is no pattern, counter or phase [H].
- Flame turn [H for the formula, M for the reading]: with direction 0 the yaw runs from start + 360 down to
  start, with direction 1 from start up to start + 360: one full turn, slow at both ends, fastest in the
  middle (`180 * pi / 360` = 1.57 degrees per frame). The window (180 animation frames = 360 game frames at
  0.5 per frame) and the turn (360 frames) use the same dt', so the turn is complete exactly when the flame
  stops, at any speed-up. The boss ends facing where it started: at the player it looked at when the rise
  ended.
- Game frames above are for dt' = 1; divide by dt' under 50 hit points (the hidden time falls to 160 frames
  at the end).
- Timeline of one cycle at dt' = 1 [M, arithmetic]: hidden 240, rise 120 (burst at 50), then either flame
  540 (burning 100..460) or fireballs 114 (launch at 50), sink 144 (burst at 120): 1045 or 619 frames.
- The burst `0x142460(size 1.0, position, shake 1)` [H]: effect `VFXND_Blood00` (kind 0xC): texture
  `*0x3DFE80`, 1, 0x20 sprites, at the position with y = 10, direction (0, 1, 0), values 512, 1, 4, 20, 0.1,
  1.0, 0.015, 120, color (255, 16, 16, 255); plus `CameraShake(0.5, 0, 30.0, 1.0)` and pad vibration
  `0x18CD60(30.0, 1.0, 0x40, 0, 0)` [M: a red splash out of the pit as the boss breaks through or dives].

### Flame breath (`Boss04FlameProc` 0x1738E0) [H]

Parameter block {flame-on flag, boss node}. The task owns a pool of 128 puffs (0x3C bytes each) and one quad
buffer (`0x1513D0(6, 0x202, 0x80, 1, ...)`, texture `*0x3DFE80`). Its dt is the plain enemy dt (0 handling
as in the other bosses: the loop sound is muted while the game is paused or dt <= 0).

- Loop sound: record `0x2D54E8` (id 0x3E, volume 0x15FE) is started while the flag is set (`0x18CF40` keeps
  one handle) and stopped when it is clear.
- Every frame: origin = world position of boss node 0x14; direction = normalize(n14 - n13 with the y
  difference doubled). In the flame window the unscaled n13 -> n14 direction is about (0, -0.65, 0.76) in
  boss space, so the flame leaves about (0, -0.86, 0.50): steeply down and forward, from about 320 above the
  floor and 140 in front of the hole center [M, computed].
- Spawn: a timer falls by dt; when it is <= 0 and the flag is set, the first free slot gets a puff and the
  timer is set to 1.0: **one puff per frame**. Puff: position = origin; direction as above; size = 256 +
  random 0..64; growth = 1 + random 0..1; speed = 20 + random 0..4; slowdown = 0.2 + random 0..0.2; spin
  angle random 0..360, spin rate random -2..2; age = 0; aging rate 1 / 128 (0x3C000000).
- Each puff, each frame, in this order: `position += direction * speed * dt`; `direction.y += 0.001 * dt`;
  if y <= 0.4 * size: y = 0.4 * size (it slides along the floor); **`hdAsPlayersHitBySphere(0.4 * size *
  (1 - age), position, description)`**; `size += growth * dt`; quad drawn (color (96 + 159 * age, 32 + 96 *
  age, 255 - 239 * age, 255 - 255 * age), side = size, rotated by the spin angle); `speed -= slowdown * dt`,
  not below 1.0; spin; `age += dt / 128`; at age >= 1 the slot is free.
- Hit description: {word 0 = 0, damage 32.0}. `hdAsPlayersHitBySphere` (0x18F020) hits players with
  invulnerability timer <= 0 and 3D distance < `67.5 + radius`: about 170..195 around a fresh puff, shrinking
  to 67.5 at the end of its 128 frames.
- Reach [M, arithmetic]: a puff is on the floor after about 10 frames; from then on it moves horizontally
  with about half its speed (the direction is not renormalized). It covers roughly 270 (speed 20, slowdown
  0.4) to 750 (speed 24, slowdown 0.2) units from the hole center before it stops and fades. With the boss
  turning at up to 1.57 degrees per frame the puffs form a spiral arm about 128 frames (up to 200 degrees)
  long behind the mouth.
- Puffs are not removed by the option attack, pass through walls, and cannot be shot.

### Fireballs (`Boss04HFlameProc` 0x174140) [H]

Parameter block {command, boss node}; the task clears the command every frame. Six slots of 0x44 bytes
(index = 2 * i + j, i = 0..2, j = 0..1). Its dt is the plain enemy dt (0 while paused).

- Command 1 (once, at the event of state 8): `hdAsSePlay(0x2A)`; every free slot is launched (a slot still
  flying from the last time is skipped):
  - position = world position of node `table[5 + 2i + j]` (4, 0xB, 6, 0xD, 8, 0xF); direction =
    normalize(position - position of node `table[3 + j]`), that is away from the root of its own arm (node 2
    for j = 0, node 9 for j = 1) (MIPS 0x1742FC, 0x174324). At animation 3 frame 25 the origins are 135..193
    to either side, 143..276 high and about 30..50 ahead of the hole center, and the directions fan out 43..59
    degrees to either side of the boss's facing, from 50 degrees upward (top pair) to slightly downward
    (bottom pair) [M, computed];
  - speed = 18 + random 0..2; lowest speed = 8 + random 0..2; steering = 0.03 + random 0..0.01; life 240;
  - target = `hdAsEnemyNearestPlayer(position)`; with no player the target point is (random -1500..1500,
    random 0..1024, random -640..640);
  - effects: `VFXND_TraceVEC3` ribbon (kind 8, flag 0x10000: texture `*0x3DFE74`, 1, 0x3C points, width 32,
    0, 0, 0.2, 0.75, 1.0) and `VFXND_DischargeSprite` (kind 9, flag 0x10000: texture `*0x3DFE80`, 1, 0x20
    sprites, 128, 160, 4, 8, 2, 4, 0, 4), both following the position, colors (255, 160, 16, 255) -> (16, 16,
    255, 0); and one `VfxRingBurst` (64, 224..256, 64, 32, 0.075..0.1, 0.1..0.15, 60, 1.0) along the
    direction.
- Each active fireball, each frame, in this order:
  1. `position += direction * speed * dt`; if y <= 32: y = 32.
  2. `speed -= 0.2 * dt`, not below its lowest speed.
  3. Target dropped when dead or frozen (`0x18EC20`); with a target, target point = the player's position
     (`P + 0x3FC`). A dropped target is not replaced: the ball keeps steering to the last point.
  4. `0x141EC0(steering * dt, direction, position, target point)` (Vec3SteerToward: direction =
     normalize(direction + steering * unit vector to the target)).
  5. life -= dt; ends at <= 0.
  6. Ends when an option attack is running (`0x18CDE0`).
  7. Ends when `hdAsPlayersHitBySphere(24.0, position, {word 0 = 0, damage 32.0})` hits: player within
     `67.5 + 24` = 91.5.
  8. The discharge effect's direction = -direction. On ending both effects are told to finish.
- No wall test: fireballs fly through walls and over holes. They cannot be shot. In 240 frames a ball covers
  about 2300 units (18..20 down to 8..10 in the first 50 frames) [M, arithmetic]; with steering 0.03..0.04 it
  turns slowly, so the wide fan first spreads and then curls in on the player.

### Death [H]

`hdAsEnemyTakeHitsPart` returns 2 (it has already added 500000 points to the player of the killing hit and
+ 1 to the kill count): `EW + 0x6C98 = 1`, `EW + 0x6C9C = 0`; node state 0x13; one yield (the two helper
tasks see state 0x13 on the boss node; the flame task stops its loop sound and frees its buffers, the
fireball task ends its effects); then for all 11 parts: swipe trail ended, hit list freed, part effects
released (`0x18E410`), node unlinked (`0x191690`), worm nodes freed, pool model returned (`0x191AC0`); then
`ScreenFadeOff` (0x143590), the 12 hole fires told to end, task end. No death animation or effect in this
code (the demo shows it), as for the other bosses. Flame puffs, fireballs and all worms vanish with it; worm
bullets already in flight are effects of their own and run on.

## 3. Helpers

### The ten small worms (parts 1..10 of 0x174B30, id 0x2E, no task) [H]

Each worm has: its hole (table index i + 1), speed factor s, hidden timer, wait timer, target player, one
animation event, and its two swipe points. All timers use dt'. Animation-end callback `0x176420`.

| State | Animation | What happens | Ends |
|---|---|---|---|
| 0 hidden (start state) | frozen 1 at first, later the end of 4 | hidden timer -= dt' (first value 120..180) | timer <= 0: timer = `(2 + random 0..1) * 60`; s = 0.5; animation 1; node flags `&= ~(0x2 | 0x4 | 0x8)`; target = `hdAsEnemyNearestPlayer(model position)`; yaw = direction to it, or random 0..360; sound record `0x2D54D0` (id 0x32); wait timer = 120; state 0xC |
| 0xC rise | 1 | target replaced by the nearest player when dead or frozen; with a target, yaw = direction to it, every frame | End (80 game frames): state 4, animation 0, mode loop |
| 4 choose / wait | 0 | target dropped when dead or frozen. With a target: d = 3D distance from the player position to the model position (`0x18EE30`); d <= 320: state 1, animation 2, swipe trail started; 320 < d <= 640: state 8, animation 3; d > 640: target = none. In all three cases the event flag is cleared. Without a target: wait timer -= dt' | wait timer <= 0: timer = 0, state 0xD, animation 4, mode once |
| 1 head swipe | 2 | event at frame 20: sound record `0x2D54F4` (id 0x30). While the animation frame is > 20: two line tests per frame, both with y forced to 135: `hdAsPlayersHitByLine(0, previous tip, tip, swipe description)` and `hdAsPlayersHitByLine(0, previous base, base, swipe description)` | End (94 game frames): trail ended, state 0xD, animation 4, mode once |
| 8 shot | 3 | event at frame 15 (game frame 30): sound record `0x2D5500` (id 0x31) and one bullet effect (below) | End (72 game frames): state 0xD, animation 4, mode once |
| 0xD sink | 4, once | nothing | End (100 game frames): state 0, node flags `|= 0x2 | 0x4 | 0x8` |
| 3 dying | 4, once, from frame 0 | set when `hdAsEnemyApplyHits` reports the kill: animation 4 (`0x14C990`), mode once, trail ended; burn fade `0x18E830(8 * dt', B)` | End (100 game frames): state 0x11 |
| 0x11 fading | - | alpha (B `+0x28`) -= `8 * dt'` (32 frames) | at 0: part effects released, model hidden (`0x14D250`), state 0x12 |
| 0x12 dead | - | skipped for good; the node stays, the hole still pushes players out | never |

Notes:

- A worm that finds its target within 640 attacks in the first frame of state 4; the yaw is the one from the
  last frame of the rise and is not updated afterwards, so swipe and shot go where the player was when the
  rise ended (30 game frames before the bullet leaves) [M, consequence].
- A worm whose target is farther than 640 (or missing) stays up for 120 frames without looking for a new
  target, then sinks. While up it can be shot.
- Head swipe geometry [H for the rule, M for the numbers]: base = node 0xC, tip = node 0xC + 1.1 * (node 0xE
  - node 0xC); the two tests sweep the paths of both points between the last two drawn frames.
  `hdAsPlayersHitByLine` (0x18EF00) with width 0 hits players with invulnerability timer <= 0 within
  `0.3 * 135` = 40.5 of the segment. In animation 2 the tip is up to about 240 from the hole center (frame
  30: node 0xE at (229, 56, -45) in worm space), so the swipe reaches about 280; it sweeps the worm's left
  and back (frames 10..20), front-left (25) and right side (30..40). Damage 45 ({word 0 = 0, damage 45.0}).
- Swipe trail (cosmetic): `VFXND_Blade` (kind 0x16, flag 0x10000): 1, 0x10, 0x20, pointers to tip and base
  and to dt', 0.2, colors (255, 128, 255, 255) -> (255, 0, 0, 0).
- Bullet [H]: `VFXND_EnmBullet_Straight` (kind 0x11, 0x134080, fields as in logic_enemies_stage1.md):
  texture `*0x3DFE80`, 1 bullet, 0x20 trail sprites, no homing target, description {word 0 = 0, damage
  30.0}; start = world position of worm node 5 with y = 135; direction = (0, 0, 1) turned by the worm's yaw;
  speed 8.0; spread 90 (unused); hit radius term 32 (player within `67.5 + 32` = 99.5); `+0x5C` = 1.0 (homing
  strength, unused without a target); trail sprite size 160..192, size change -0.2..-0.4 per frame, no
  drift; spin 1.0; end burst factor 0.5; **life 60 frames** (480 units); colors (255, 128, 16, 255) -> (255,
  16, 16, 0). It ends on a player, a wall, its life, or an option attack, as described there.
- Kill [H]: 200 points, kill sound 0x38, death effect color (180, 160, 160, 255), combo; the worm then sinks
  with animation 4, fades and stays dead. There is no respawn and no code that counts dead worms: killing
  them changes nothing for the boss.
- The worms give no contact damage and are not obstacles for anything but the hole push-out.

### Summary

| Piece | Routine | Model | Hit points | Can be shot | Damage to players | Count | Ends |
|---|---|---|---|---|---|---|---|
| Small worm | parts 1..10 of 0x174B30 | `boss04B` | 30 | while up | swipe 45, bullet 30 | 10 | killed (200 points) or with the boss |
| Worm bullet | `VFXND_EnmBullet_Straight` | sprites | - | no | 30 | 1 per shot | player, wall, option attack, 60 frames |
| Flame puff | `Boss04FlameProc` 0x1738E0 | quads | - | no | 32 | pool of 128, one per frame | 128 frames |
| Fireball | `Boss04HFlameProc` 0x174140 | ribbon effect | - | no | 32 | 6 | player, option attack, 240 frames |
| Hole fire | `VFXND_FireLine` | effect | - | no | - | 12 | with the boss |

## 4. Start and end of the fight

- The 12 hole fires are created as soon as the task starts; then the task yields in a loop until
  `EW + 0x6C94` is nonzero. No boss or worm model exists during the intro demo [H] (0x174B30). The game-side
  set-up (camera limits from `hdAsCameraSetBossLimits` 0x18BE90, flag `0x1000`, music) is as for boss00.
- First frame: everything underground and frozen. Worms rise after 120..180 frames, the boss after 240, in
  hole 0 or 1. The players start at (-150, 0) and (-15, 0) (logic_stage_player.md): 390 and 488 from hole 0,
  626 and 512 from hole 1, so outside both push-out circles; the nearest worm holes are 8 at (-400, 400) and
  5 at (400, -400).
- Gauge [H]: `+0x6CA0` = 100 for the whole fight; `+0x6C9C` = boss hit points, written every frame, 0 at the
  kill.
- Camera point `+0x6CA4` [H]: (0, 0, 0) every frame; the camera does not follow the boss between holes.
- End [H]: `+0x6C98 = 1` in the frame the hit points reach 0; no delay.

## 5. Delta-morph (.dma) and UV animation files

None. `BOSSST04.FBC` has only `Model.fbc` and `Anm.fbc` in its two character containers (no slot 3
`Dma.fbc`, no slot 4 `Uva.fbc`) [H, fbc_list.py], and none of the three routines calls the morph functions
(`0x18D570`, `0x14DE60`, `0x14C9A0`, `0x14C7C0`) [H]. A port needs neither RpDMorph nor UV animation here.

## 6. Sounds and music

Records `{id, volume, pitch}`, played through `0x18CF90` / `0x18CF40` [H]; files from fbc_list.py on
`data/AS/DATA/AS/SOUND/SE_BANK3.FBC`.

| Record | Id | Volume / pitch | Bank 3 file | Use |
|---|---|---|---|---|
| `0x2D54D0` | 0x32 (50) | 0x57F / 0x1000 | `SE021.vag` | boss breaks through the floor (rise, frame 25); each worm when it starts to rise |
| `0x2D54DC` | 0x3B (59) | 0xAFF / 0x1000 | `SE030.vag` | fireball attack, at the launch event |
| `0x2D54E8` | 0x3E (62) | 0x15FE / 0x1000 | `SE033.vag` | flame loop while the flame-on flag is set; volume 0x15FE each frame, 0 while paused or dt <= 0 |
| `0x2D54F4` | 0x30 (48) | 0xAFF / 0x1000 | `SE019.vag` | worm head swipe, frame 20 |
| `0x2D5500` | 0x31 (49) | 0x699 / 0x1000 | `SE020.vag` | worm shot |
| `hdAsSePlay(0x2A)` | 0x2A (42) | - | `SE012.vag` | fireballs launched (in the fireball task, together with 0x3B) |
| `0x1911D0(0x2E)` | 0x38 (56) | - | `SE027.vag` | worm killed |
| `hdAsSePlay(0x49)` | 0x49 (73) | - | `SE044.vag` | a shot damages the boss or a worm |

The three records at `0x2D5780..` (ids 0x34, 0x35, 0x1F) belong to the next routine (boss05).

Music (`0x15CF50`, table `0x3A0820`) [H as in boss00]: fight = track stage + 7 = 11 = `BGM09.wav`; 0x15
`JGL07.wav` on the way in; 0x14 `JGL03.wav` once `+0x6C98` is set.

## 7. Other things a port needs

- Effect kinds by name (table `0x2D3230`, 48-byte records) [H]: 8 `VFXND_TraceVEC3`, 9
  `VFXND_DischargeSprite` (0x13AC30), 0xB `VFXND_FireLine` (0x138A90), 0xC `VFXND_Blood00` (0x1383D0), 0x11
  `VFXND_EnmBullet_Straight`, 0x16 `VFXND_Blade` (0x139460); plus `VfxRingBurst` and the shared hit and death
  effects. The flame puffs are not an effect: the task fills its own quad buffer (`0x1513D0` .. `0x1505E0`).
- Camera shake and pad vibration [H]: every frame of the flame window (`CameraShake(0.5 * dt', 0, 1, 1)`,
  vibration (1.0, 1.0, 0x7F)); once at each burst (`CameraShake(0.5, 0, 30, 1)`, vibration (30.0, 1.0,
  0x40)): boss rise frame 25 and boss sink frame 60.
- Screen tint [H]: `ScreenFadeStart(60, (255, 255, 255, 192) -> (255, 255, 255, 0))` once at the boss's
  break-through, and restarted every frame of the flame window after `ScreenFadeOn`; so the screen holds the
  start value of the fade through the flame and fades over 60 frames after it [M]. Switched off at the
  boss's death. Whether the break-through flash shows before the first `ScreenFadeOn` is not known.
- Colors [H]: flame puffs (96, 32, 255) -> (255, 128, 16) with alpha 255 -> 0 (the quad buffer mode decides
  how that looks); fireballs (255, 160, 16) -> (16, 16, 255); worm bullet (255, 128, 16) -> (255, 16, 16);
  hole fires (255, 224, 224) -> (255, 128, 32); bursts (255, 16, 16); swipe trail (255, 128, 255).
- Models [H] (rwps2.py info): `boss04A.dff` 8 meshes, 4622 vertices, 2780 triangles in all (six 64-triangle
  pieces, one of 204, the body of 2192), 30 bones; `boss04B.dff` 4 meshes, 1471 vertices, 1034 triangles, 15
  bones. Textures in `boss04Tex.rp2`: `Boss5-1_Texture1`, `Boss5-1_Texture2`, `Boss5-2_Texture` (256 x 256
  each), `Boss5-2_Texture2`, `Boss5-2_Texture3` (32 x 32). The boss model is drawn with scale (1, 1, 0.7),
  the worms unscaled; both files are in world units (the boss is about 380 tall when up).
- Skeleton nodes used: boss 0x18 (sphere height), 0x13 and 0x14 (flame), 2, 9, 4, 6, 8, 0xB, 0xD, 0xF
  (fireballs); worm 4 (sphere height), 5 (bullet), 0xC and 0xE (swipe).
- Draw list: boss model and the ten worm models (a dead worm is hidden). No blob shadow call in this routine
  [H].
- Room [H] (`BSTAGE04.FBC`, only `MapModel.fbc`): `as_map04b.rp2` (drawn map, 4077 triangles),
  `as_map04bcoli.rp2` (walls, 268 triangles, x -1700..1700, z -1300..1300, y -800..1200) and
  `as_map04bcoli2.rp2` (floor, 6 triangles at y = 0: an octagon with corners (+-800, +-1200) and (+-1600,
  +-400)). No collision triangle lies inside the room: the 12 pits exist only in the drawn map (floor sunk
  to y = -49 around them) and in the push-out of step 7. Random target points (no player alive) use x
  +-1500, z +-640.
- Pits: players cannot fall in; they are pushed to `268 + radius` / `68 + radius` from the centers. The
  push-out keeps the player's y and uses the 3D distance, which equals the horizontal one while the player
  stands on the floor at the hole's height (the hole centers are at y = 0) [M].
- Heights: the worm swipe and bullet use y = 135, the players' center height [M]; flame puffs ride at
  `0.4 * size` (102 and up), fireballs not below 32.
- Difficulty: nothing in this fight varies with it. Time bonus and result as in boss00.
- The enemy time scale multiplies everything except the hit lockout and flash timers. Only the boss task
  applies the speed-up factor.

## Not determined

- Whether skeleton node matrices include the model scale (1, 1, 0.7) (assumed: node positions above are file
  values with z times 0.7).
- Whether player shots can reach the boss's or a worm's sphere while it is still under the floor at the
  start of the rise and the end of the sinking (the flags allow it; the sphere is then 145..326 below).
- Whether a dying worm (state 3, hit points 0, flags still `0x1`) can be hit again and give its 200 points
  twice: `hdAsEnemyApplyHits` has no "already dead" test of its own; the weapon side was not followed for
  this.
- Whether the animation-end callback also runs at each wrap of the looping idle (harmless: the callbacks do
  nothing in state 4).
- How the white screen tint of the flame window looks (blend mode of the fade layer) and whether the
  break-through flash is visible before the first `ScreenFadeOn`.
- Hit description word 0 (0 for everything here) and the unread fields: B `+0x64` (20.0 / 10.0), stats
  `+0x24`, `+0x28`, word `+0x10`, node table entries 0xA, 0xB, 0xD of the worm.
- The looks of all effects and of the flame quads; only parameters were read. Whether sound 0x3E loops by
  itself (VAG loop flag).
- What the boss's and worms' animations look like beyond the node positions computed; why worm animation 5
  (falling forward) is unused.
- How the option attack's zero time scale interacts with the flame (puffs are not removed by it).

## Proposed names

```
00174b30	Enemy42_hdAsBoss04Proc	whole fight: boss + 10 worms in 12 holes; starts the two tasks below
001738e0	Boss04FlameProc	flame breath: 128 puffs, one per frame while the flag is set, sphere hits of damage 32
00174140	Boss04HFlameProc	6 homing fireballs on command, sphere hits of damage 32
00176560	hdAsBoss04AnimEnd	boss: 8 / 1 -> 0xD (anim 4, once); 0xD -> 0 (flags |= 0xE); 0xC -> 4 (anim 0)
00176420	hdAsBoss04ZakoAnimEnd	worm: 3 -> 0x11; 8 / 1 -> 0xD (trail ended); 0xD -> 0; 0xC -> 4
0018f2e0	hdAsPlayersPushOutOfSphere	(radius, center) moves players out to radius + own radius
0018eb60	hdAsAnimEventOnce	({type, done, frame}, model) 1 once when the animation frame reaches the value
0018ee30	hdAsPlayerDistance	(player, point) 3D distance
00146680	YawToward	(offset, from, to) atan2(dx, dz) in degrees + offset
001425d0	VfxHoleFire	(scale, count, 0, position) VFXND_FireLine with fixed colors
00142460	VfxBloodBurst	(size, position, shake) VFXND_Blood00, optional camera shake + vibration
00141ec0	Vec3SteerToward	(rate, direction, position, target)
0014c360	ModelAnimFrame	(model, layer, 0) current frame on the 24-per-second timeline
0014c8c0	ModelAnimSetMode	(speed, model, mode) 0 loop, 0x10 once
0014c990	ModelAnimSetEx	(time, blend, model, index, blend flag)
001435b0	ScreenFadeOn
001435d0	ScreenFadeStart	(frames, color from, color to, 0)
0013ac30	VFXND_DischargeSprite	effect kind 9
00138a90	VFXND_FireLine	effect kind 0xB
001383d0	VFXND_Blood00	effect kind 0xC
00139460	VFXND_Blade	effect kind 0x16
```

---

Part of the [MiSTer Boomer Shooter Collection](../../../README.md).
This project was developed with the assistance of AI.
