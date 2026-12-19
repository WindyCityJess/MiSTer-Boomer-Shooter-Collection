# Alien Syndrome (PS2): the stage 1 boss room (boss01)

How the second boss fight works, read from the decompiled listing (`data/ghidra/annotated`), the tables in
`AS.ELF` and the unpacked files. Same conventions as [logic_boss00.md](logic_boss00.md), which describes
everything shared (enemy ids, placement and pool tables, parts / nodes / block B, the three hit functions,
`EW + 0x6C94 / 0x6C98 / 0x6C9C / 0x6CA0 / 0x6CA4`, sound ids = slots of `SE_BANK3.FBC`): **[H]** the code or
data shows it directly, **[M]** mechanics shown and meaning inferred, **[L]** a guess that fits; `(0x......)`
is the function a claim comes from. "dt" is about 1.0 per 1/60 s frame (times the enemy time scale). All
speeds and timers are per 1/60 s frame; animation frames are on the 24-per-second timeline of the files.
Everything marked [H] was read in the listing or dumped from the ELF / files; one branch order was checked in
the raw MIPS code (noted where). Nothing here was verified by running the game.

The fight has **two forms**. Form A ("Boss01A") is one task, `Enemy13_boss01_proc` (0x167F10), that owns six
rigidly attached parts (ids 0x10-0x15, five of them task-less nodes). When form A runs out of hit points it
starts form B, `Enemy20_boss01_2_proc` (0x165F20, "Boss01B"), and releases its parasite as a homing helper,
`hdAsBoss01ParaProc` (0x165540). Form A's cannon launches kamikaze helpers, `Enemy19_boss01_Zako_proc`
(0x167560). Killing form B sets `EW + 0x6C98`.

## What a port needs

### Numbers

| Item | Value |
|---|---|
| Form A | 6 parts moving as one body: base (id 0x10, radius 300), head (0x11, 160), parasite (0x12, 80), cannon (0x13, 128), eyelid (0x14, 100), eye (0x15, 100); starts at the placement position (0, 0, 0), yaw 0 |
| Form A hit points | 100, all difficulties, kept in the base node; no resistance |
| Damage taken, form A | shots on base, head or parasite: weapon damage * 0.1; shots on the eye while the lid is open: weapon damage * 1.0; cannon and eyelid cannot be hit; eye with the lid closed absorbs shots without damage |
| Eyelid cycle | closed 120 frames, opening 15, open 120, closing 15 (270 in all); the eye takes damage during the 150 frames from the start of opening to the end of closing |
| Form A movement | floats: cycles of 3 glides of 60 frames (305.6 units each, speed `8 * sin`) toward a random point in x, z -800..800; no clamp, no wall test |
| Mortar (head) | after each 180-frame glide cycle: turn at the nearest player, fire at game frame 40 of a 120-frame morph; lobbed shell lands on the player's position of the firing frame after about 90 frames; blast distance 323.5 from the player's center, damage 32 |
| Parasite shot | every 308 frames (180 wait + 128 animation) when a player is on its side: 3 slow homing bullets (speed 8, fan -67.5 / 0 / +67.5 degrees, life 300 frames, hit distance 99.5, damage 32) at animation frame 24 (game frame 48) |
| Cannon | first launch started 180 frames into the fight, then one per 240 frames (180-frame animation at 1 frame per game frame + 60): a Zako leaves at game frame 85 of the animation; needs a free Zako model (pool of 10) |
| Zako (id 0x16, "Boss01_Zako") | hit points 3 (0.001 in difficulty 3), radius 80, lobbed at speed 12, then walks at the nearest player at speed 4; explodes on touch: damage 25; 200 points when shot |
| Contact damage, form A | 10 from each of the six part spheres (test distance `13.5 + 0.9 * radius`), only while form A has hit points |
| Form A death | no score; squashes flat over 180 frames with a `VFXND_Death00` every 6 frames, fades 32 frames; form B and the free parasite start in the same frame |
| Free parasite (id 0x12, "Boss01Ac para") | hit points 10, radius 80, 200 points; homing; speed 4 for 120 frames (cannot be damaged), then ignites and accelerates by 1 per frame to 16; contact damage 20; lives until shot or until form B dies |
| Form B (id in node 0x11, pool id 0x17, "Boss01B") | hit points 100, resistance 30 % (takes weapon damage * 0.7), radius 300, sphere center = position + (0, 256, 0); score 200000 |
| Form B speed-up | its dt is multiplied by `2 - hp / max` (1.0 at full, 2.0 at 0): animation, movement, turning |
| Form B emerge | 120-frame animation = 240 game frames; cannot be hit, contact damage active |
| Form B movement | 3 glides of 30 frames (152.8 units each) toward a random point in x, z -1024..1024, then an attack on a random living player chosen by distance: under 600 close swipe, 600..1050 long attack, 1050 or more dash + close swipe |
| Form B attacks | 40 damage from 8 bone-to-bone segments tested against the player sphere (radius 135) on every frame of the two attack animations (close: 42 frames = 84 game frames; long: 100 frames = 200 game frames) |
| Contact damage, form B | 40, test distance 283.5 from the sphere center |
| Boss gauge | max `EW + 0x6CA0` = 200 = form A 100 + form B 100; current `EW + 0x6C9C` = remaining of both |
| Death | killing hit on form B: 200000 points, `EW + 0x6C98 = 1` in the same frame, Zakos / form A / parasite told to end |
| Sounds (bank 3 slots) | 0x33 float loop, 0x3B mortar fired and dash, 0x3D mortar impact, 0x31 parasite shot, 0x2F Zako launched, 0x3F form A dying (loop), 0x2B parasite ignites, 0x30 close swipe, 0x32 long attack, 0x49 hit, 0x37 Zako killed |
| Music | track 8 = `BGM08.wav` during the fight (stage + 7); `JGL07.wav` before, `JGL03.wav` after, as in boss00 |

### Sequence

1. Boss phase as in boss00: `BOSSST01.FBC` is loaded, the pools are built, the one placement record (id 0x10)
   starts the boss task. The task does nothing at all until the intro demo has set `EW + 0x6C94`; only then it
   creates its parts and shows the models.
2. **Form A.** The body glides around the middle of the room. Four things run on independent timers: the head
   mortar (tied to the glide cycle), the parasite's triple shot, the cannon's Zakos, and the eyelid. The player
   has to shoot the eye while the lid is open (full damage) or chip at the body (10 %).
3. Form A at 0 hit points: gauge set to 100; form B is created at the same spot (emerge animation, 240
   frames, invulnerable); the parasite detaches and hunts the players; form A squashes and fades (about 212
   frames) while its nodes still stop shots.
4. **Form B.** Glide, turn, attack, repeat; faster as it loses hit points (twice as fast near 0).
5. Killing hit on form B: score, `+0x6C98 = 1`, everything ends; `hdAsGameUpdate` then runs demo 3 as for
   boss00.

## 1. Room set-up

### Tables [H]

- Placement table `0x2D3E50[1]` = `0x3A1510`: one record, id 0x10, position (0, 0, 0), rotation 0, words 8-10
  = 1.0; then the end marker 0x3C. The boss's start position and rotation are whatever the spawner put into
  its node from this record [M]; the routine reads them from the node (0x167F10).
- Model pool table `0x2D3E10[1]` = `0x3A12B0` (16-byte records `{id, count, 0, 0}`, in model order; stage 2's
  table follows at `0x3A1330`):

| Model index | Id | Instances | Model (container order of `BOSSST01.FBC`) | Used as |
|---|---|---|---|---|
| 0 | 0x10 | 1 | `boss01Aa.fbc`: `boss01Aa.dff`, `.anm`, `.dma`, `.uva` | form A base (body) |
| 1 | 0x11 | 1 | `boss01Ab.fbc`: `boss01Ab.dff`, `.anm`, `.dma`, `.uva` | form A head (mortar) |
| 2 | 0x12 | 2 | `boss01Ac.fbc`: `boss01Ac.dff`, 3 animations | parasite: one instance on form A, the second for the freed parasite |
| 3 | 0x13 | 1 | `boss01Ad.fbc`: `boss01Ad.dff`, 1 animation, `.uva` | form A cannon |
| 4 | 0x14 | 1 | `boss01Ae.fbc`: `boss01Ae.dff`, `boss01Ae_00.anm`, `boss01Ae_00.dma`, `.uva` | eyelid ("mabuta") |
| 5 | 0x15 | 1 | `boss01Af.fbc`: `boss01Af.dff`, 1 animation | eye |
| 6 | 0x16 | 10 | `boss01A_tama.fbc`: `boss01A_tama.dff`, 1 animation | Zako |
| 7 | 0x17 | 1 | `boss01Ba.fbc`: `boss01B.dff`, `boss01B_00..06.anm` | form B |

Container order (fbc_list.py on `data/AS/DATA/AS/ENM/BOSSST01.FBC`): slot 0 `boss01Tex.rp2`, then slots 1-8 in
the order of the table; inside each: slot 0 `Model.fbc`, 1 `Anm.fbc`, 3 `Dma.fbc`, 4 `Uva.fbc` [H]. That model
handles follow container order is as for boss00 (0x193210) [M].

- Type table `0x3A26E0` [H]: index 13 (id 0x10) = `boss01 proc` 0x167F10; indexes 14-18 (ids 0x11-0x15) are
  zero (task-less parts); index 19 (id 0x16) = `boss01 Zako proc` 0x167560; index 20 (id 0x17) = `boss01 2
  proc` 0x165F20. `hdAsBoss01ParaProc` is not in the table; it is started with `TaskCreate` directly.

### Templates and stats [H]

Templates `0x2D4410 + 0x8C * n`, stats `0x2D4250 + 0x38 * n`, n = 0..7.

| n | Template / stats | Name | Template id | Radius | Hit points | Max | Speed | Resistance % | Score | Word `+0x10` |
|---|---|---|---|---|---|---|---|---|---|---|
| 0 | `0x2D4410` / `0x2D4250` | "Boss01AA base" | 0x10 | 300 | 100 | 100 | 1 | 0 | 0 | 0xA |
| 1 | `0x2D449C` / `0x2D4288` | "Boss01Ab head" | 0x11 | 160 | 100 | 100 | 1 | 0 | 0 | 0xA |
| 2 | `0x2D4528` / `0x2D42C0` | "Boss01Ac para" | 0x12 | 80 | 10 | 10 | 4 | 0 | 200 | 0xA |
| 3 | `0x2D45B4` / `0x2D42F8` | "Boss01Ad cannon" | 0x13 | 128 | 100 | 100 | 2 | 0 | 0 | 0xA |
| 4 | `0x2D4640` / `0x2D4330` | "Boss01Ae mabuta" | 0x14 | 100 | 100 | 100 | 1 | 0 | 0 | 0xA |
| 5 | `0x2D46CC` / `0x2D4368` | "Boss01Af eye" | 0x15 | 100 | 100 | 100 | 1 | 0 | 0 | 0xA |
| 6 | `0x2D4758` / `0x2D43A0` | "Boss01_Zako" | 0x16 | 80 | 3 | 100 | 4 | 0 | 200 | 3 |
| 7 | `0x2D47E4` / `0x2D43D8` | "Boss01B" | **0x11** | 300 | 100 | 100 | 2 | 30 | 200000 | 0xA |

The form B template carries id 0x11, not 0x17: its task type and model pool are 0x17 (`0x1917C0(0x17, ...)`),
but the node id copied from the template is 0x11, so the id-based helpers (`0x18D0C0`, color `0x191290`, kill
sound `0x1911D0`) see it as 0x11 [H]. Only the base's hit points are used for form A; the other parts' 100
just keep their nodes "alive" for the contact and shot tests. Speeds of parts 0, 1, 3, 4, 5 and of form B are
not read.

Difficulty [H]: nothing in these tables varies. `0x18CEB0` (hit points 0.001 in difficulty 3) is called only
by the Zako routine.

### What the form A task builds (0x167F10) [H]

After `EW + 0x6C94` becomes nonzero: gauge max `EW + 0x6CA0` = `*0x2D4268 + *0x2D43F0` = 100 + 100 = 200, and
`EW + 0x6C9C` = the same. An array of 6 parts of 0xBC bytes (layout as in boss00); part 0 uses the task's own
node, parts 1-5 get new task-less nodes (`0x191720`). For part i: pool instance of id `0x10 + i`
(`0x191B20`), model shown with animation 0 looping (`0x18D5C0`), template i and stats i copied, node id =
`0x10 + i`, block B: color 255, size factor 1.5, contact description damage 10.0. Animation-end callback
`0x16A6E0` on the models of parts 2, 3, 5.

| Part | Node flags | Extra set-up |
|---|---|---|
| 0 base | 0 | delta-morph on, looping (`0x18D570`) |
| 1 head | 0 | delta-morph on, mode once, morph callback `0x16A6E0`; its speed variable starts at 0 |
| 2 parasite | 0; part flag 2 (keeps its own rotation) | - |
| 3 cannon | `0x2 | 0x4` (no missile target, cannot be hit) | animation speed variable starts at 0 (frozen at time 0) |
| 4 eyelid | `0x2 | 0x4` | delta-morph on, looping, morph callback `0x16A6E0`; speed variable 0 |
| 5 eye | `0x8` (takes no damage) | - |

Other start values: hit description for all three projectiles = damage 32.0; head event {layer 2 (morph),
frame 20}; parasite timer 180, event {layer 0, frame 24}; cannon timer 180, event {layer 0, frame 85}; eyelid
timer 120; loop sound handle -1.

### Animations [H] (rwchar.py anim; lengths in 24-per-second frames)

| Model | Index: file | Frames | Used for |
|---|---|---|---|
| base | 0: `boss01Aa.anm` | 48 (1 node, 2 keys) | looping at 0.5 per game frame; no visible motion |
| head | 0: `boss01Ab.anm` | 48 (1 node, 2 keys) | advanced only during the mortar morph |
| parasite | 0: `boss01Ac_00.anm` | 48 | idle on form A, looping at 0.5 |
| parasite | 1: `boss01Ac_01.anm` | 64 | shot (event at 24); 128 game frames |
| parasite | 2: `boss01Ac_02.anm` | 20 | flying free (0x165540), looping at 0.5 |
| cannon | 0: `boss01Ad_00.anm` | 180 | launch, played once at 1.0 per game frame (event at 85) |
| eyelid | 0: `boss01Ae_00.anm` | 192 (1 node, 3 keys) | never advanced (only its morph layer is) |
| eye | 0: `boss01Af_00.anm` | 1 | pose |
| Zako | 0: `boss01A_tama.anm` | 15 | looping at 0.5, random start phase |
| form B | 0: `boss01B_00.anm` | 64 | set at creation, replaced at once; not played |
| form B | 1: `boss01B_01.anm` | 48 | float / idle loop (states 0, 0xC) |
| form B | 2: `boss01B_02.anm` | 42 | close swipe (state 1); sound at frame 2 |
| form B | 3: `boss01B_03.anm` | 82 | not used by this code |
| form B | 4: `boss01B_04.anm` | 100 | long attack (state 8); sound at frame 38 |
| form B | 5: `boss01B_05.anm` | 20 | dash wind-up (state 0xD), once; event at 19.5 |
| form B | 6: `boss01B_06.anm` | 120 | emerge (state 7) |

## 2. Form A (0x167F10)

### Body and parts [H]

The boss has one position `pos` (starts at the node position) and the base's rotation. Every frame the base
model matrix is built directly: rotation (Euler degrees), then scale (the model's scale vector, 1 until the
death squash), then translation `pos`. Each other part's matrix = its own rotation, translated by its offset,
then multiplied by the base matrix (a child of the base); the parasite (part flag 2) instead keeps its own
world rotation and only takes its position = offset transformed by the base matrix.

| Part | Offset from the base (table `0x2D487C`) | Sphere center in the part's own space (table `0x2D48C0`) | Radius | Own rotation |
|---|---|---|---|---|
| 0 base | - | (0, 128, 32) | 300 | the boss's yaw |
| 1 head | (0, 0, 0) | (0, 256, 0) | 160 | none (0) |
| 2 parasite | (102, 272.7, 191.5) | (0, 64, 0) | 80 | own yaw, toward a player |
| 3 cannon | (0, 0, 0) | (0, 128, 256) | 128 | none |
| 4 eyelid | (0, 0, 0) | (0, 84.9, 335.3) | 100 | none |
| 5 eye | (0, 64.9, 315.3) | (0, 0, 0) | 100 | random look, x and y within -30..30 degrees |

Each node's position (`+0x1C`, the hit sphere center) is the sphere center transformed by that part's matrix;
each node's forward vector is (0, 0, 1) rotated by it. The eye therefore sits on the front (+z) face, with its
center about 290 units from the base sphere's center, so it sticks about 90 units out of the body sphere [M,
arithmetic]. `EW + 0x6CA4` (camera point) = the base node's position (the base sphere center, no extra
height).

### Each frame [H unless noted]

1. Base node state 0x13 (told to end) or 0x12: stop the loop sound, unlink the six nodes, free the five
   part nodes, return the six models, end.
2. If paused (`0x18CE40`): only the tint, draw, shadow, camera point and hit list clean-up.
3. Base animation and morph: `0.5 * dt` (layers 0 and 2). Target dropped when dead or frozen.
4. By base state: 0 = alive (movement, hits), 3 = dying, 0x11 = fading. States 1, 2, 8 are tested and skipped;
   nothing sets them.
5. Matrices and node positions as above (in every state).
6. Head morph, parasite, cannon, eyelid, eye (below), in every state; the attacks need form A hit points > 0.
7. Lockout timers of all six B blocks and the hit flash with the unscaled dt. One flash state (the base's) is
   shared by all six models.
8. If form A hit points > 0: `hdAsEnemyBodyHitPlayers(node, damage 10)` for all six nodes.
9. Tint `0x18CE60(hp, max)` (redder as hit points fall) on all six models, white while the flash is in its
   "off" half; draw; one blob shadow per part with its radius at the model position; hit lists freed.

### Hits (state 0) [H]

- For parts 0-4: `sum += hdAsEnemySumHits(node, B)` (0x18DCC0: per-player lockout, hit effect, combo + 1,
  combo time + 5, no sound). Cannon and eyelid have node flag `0x4`, so in practice only base, head and
  parasite collect shots. Then `hp -= sum * 0.1` and the gauge `-= sum * 0.1`.
- If `hp > 0` and the eye node's flag `0x8` is clear (lid not closed):
  `hdAsEnemyTakeHitsPart(eye node, base node, eye B)` (0x18DA30): the eye's hit records are subtracted from
  the **base's** hit points at full value (the eye's resistance is 0), with hit effect, combo + 1, combo time
  + 30 and sound 0x49. Return 1: all six models flash (`0x18E730(1.0, model, flash, 3)`). Return 2 or
  `hp <= 0`: death (below). The gauge is reduced by the same amount.
- While the eye has flag `0x8` its records are simply dropped: the eye sphere stops shots and nothing happens.
- When `hp <= 0`: `hp = 0` and the gauge is set to `*0x2D43F0` = 100 (form B's hit points).
- `hdAsEnemyTakeHitsPart` adds the base's score (0) on the kill and + 1 to the player's kill count.

### Movement and the head mortar (state 0) [H]

A small machine `mode` (0 at start):

| Mode | What happens | Ends |
|---|---|---|
| 0 glide | loop sound 0x33 restarted if stopped. If the rate is 0: phase = 0, rate = 0.05235988 (3 degrees), target = (random -800..800, 0, random -800..800), `dir = normalize(pos - target)`. Else: `phase += rate * dt`; `pos += dir * (-8 * sin(phase) * dt)`. When `phase >= pi`: phase = 0, count + 1. | count reaches 3: count = 0, rate = 0, and if `hdAsEnemyNearestPlayer(base position)` finds a player: remember its position, mode 1, loop sound stopped. With no player a new glide cycle starts. |
| 1 aim | boss yaw += `0.05 * dt` of the angle difference to the remembered position | difference under 1 degree [M: `0x1002B0` read as "less than"]: mode 2, wait = 180, head state 1, head morph reset to time 0, head speed 0.5 |
| 2 fire | wait -= dt (the head morph plays, below) | wait <= 0: mode 3, target yaw = random -90..90 degrees (absolute) |
| 3 turn away | boss yaw += `0.025 * dt` of the difference to the target yaw | under 1 degree: mode 0 |

One glide is 60 frames and `8 * 2 / 0.05236` = 305.6 units along the direction fixed when the target was
picked; a cycle is always 3 glides = 916.7 units toward (and usually past) the random point. The code also has
a branch "passed the target -> pick a new one", but the phase is cleared before it is tested, so it never
runs (checked in the MIPS code at 0x168764 / 0x169B18) [H]. There is no clamp and no wall test: the boss can
in theory reach about 800 + 917 on either axis, beyond the walls [M, arithmetic]. The boss never turns while
gliding; its yaw only changes in modes 1 and 3, so it mostly faces +z within 90 degrees, toward the players'
start side.

Head (part 1), state 1: both its layers advance by `0.5 * dt`. `boss01Ab.dma` is 60 frames (0 -> 1 in 30,
1 -> 0 in 30), so the morph takes 120 game frames. Once, when the morph time reaches frame 20 (game frame
40): sound 0x3B and effect kind 0x10 (`VFXND_EnmBullet_Parabola`, 0x134FC0):

| Field | Value | Meaning |
|---|---|---|
| `+0x10`, `+0x14` | `*0x3DFE80`, `*0x3DFE84` | textures |
| `+0x18`, `+0x1C` | 1, 0x30 | counts for the trail effect |
| `+0x20` | description, damage 32.0 | |
| `+0x90` | (0, 326, 201) transformed by the head's matrix | start (the muzzle on top of the head) |
| `+0x9C` | position of the nearest player (to the head sphere) in that frame; (0, 0, 0) if none | landing point |
| `+0xA8` | (0, -1, 0) | trail drift direction |
| `+0x50..+0x6C` | 256, 320, 1, 2, 2, 8, 0.1, 1.0 | trail sprite parameters (`VFXND_DischargeSprite`) |
| `+0x70` | 20.0 | initial upward speed |
| `+0x74` | 0.5 | gravity per frame |
| `+0x78` | 256.0 | blast radius term |
| `+0x7C` | 1.5 | size factor of the launch and impact bursts |
| `+0xC0` / `+0xD0` | (192, 255, 64, 128) / (192, 255, 64, 0) | colors |

The effect simulates the vertical motion first (`y += vy; vy -= 0.5` from the start height until it comes
back down to the target height) to count the frames n, then moves horizontally by `(target - start) / n` per
frame, so the shell lands exactly on the remembered point; with a start height near 326 and a target near
player height that is about 90 frames [M, arithmetic]. A square shadow / marker is drawn on the floor (y = 1)
under the shell. On landing: `hdAsPlayersHitBySphere(256, point, description)` once (players with
invulnerability timer <= 0 nearer than `0.5 * 135 + 256` = 323.5: 32 damage), `hdAsSePlay(0x3D)`, a
`VFXND_ScatterSprite` burst. It does not home, cannot be shot, and ends at once while an option attack runs
(`0x18CDE0`) [H] (0x134FC0).

At the end of the morph the callback sets head state 0 and head speed 0.

### Parasite (part 2) [H]

- State 0 (animation 0): with no target, take the nearest player. With a target: `c = dot(normalize(1, 0, 1)
  rotated by the base matrix, normalize(player - parasite model position))`; if `c > 0` its yaw eases toward
  the player by `0.05 * dt` of the difference. Timer -= dt; at <= 0 the timer is set to 180, and if there is
  a target, `c > 0.2` and form A hit points > 0: state 1, blend (time 4.0) to animation 1.
- State 1: once, when the animation reaches frame 24 (and a target exists): sound 0x31 and effect kind 0x11
  (`VFXND_EnmBullet_Straight`, 0x134080, described in logic_enemies_stage1.md) with: 3 bullets, 16 trail
  sprites each, homing target = that player, damage 32, start = position of skeleton node 5 of the parasite
  model, direction = normalize(player - parasite node position) (3D, so it points down at the player), speed
  8.0, spread 135 degrees (the three bullets leave at yaw -67.5, 0, +67.5 from that direction), radius term
  32 (hit distance `67.5 + 32` = 99.5), homing strength 0.01 (each frame `dir = normalize(dir + 0.01 * dt *
  unit vector to the target)`, about 0.57 degrees per frame at most), trail size 96..128 shrinking by
  0.2..0.4, life 300 frames, colors (192, 255, 64, 128) -> (192, 255, 64, 0). Then the target is cleared.
  The bullets end on walls, players, at y <= 0, after 300 frames, or when an option attack runs.
- Animation end (callback): state 0, blend to animation 0. One shot cycle = 180 + 128 = 308 frames at best.

The diagonal test means the parasite, which sits on the boss's front right (+x, +z), only tracks and shoots
players on that side.

### Cannon (part 3) [H]

- State 0: timer -= dt (start 180). When timer <= 0 **and** form A hit points > 0 **and** `hdAsPlayerNearest`
  finds a player **and** a Zako model is free (`0x191A50(0x16)`; the timer is set to 60 just before this last
  test): state 6, blend to animation 0 from its start, mode once, speed 1.0. While a condition fails it is
  retried every frame.
- State 6: once, at animation frame 85 (= game frame 85, the cannon is the one part animated at 1.0): create
  a Zako with `0x1917C0(0x16, template 0x2D4758, stats 0x2D43A0, animation 0, once)`, node state 7, position =
  skeleton node 5 of the cannon model, rotation = the boss's, velocity = normalize(0, 0.5, 1) rotated by the
  base matrix times 12 (10.73 forward, 5.37 up), speed field 12, model scale 1; sound 0x2F.
- Animation end (callback, after 180 game frames): state 0, speed 0. So one Zako per 240 frames, the first
  265 frames after the fight starts, up to the pool of 10 alive at once.

### Eyelid (part 4) and eye (part 5) [H]

The lid is driven only by its delta-morph (`boss01Ae_00.dma`: weight 1 -> 0 in 15 frames, 0 -> 1 in 15
frames), advanced at 1.0 frames per game frame times a speed variable:

| Lid state | What happens | Ends |
|---|---|---|
| 0 closed | eye node flag `0x8` set every frame; timer -= dt (120 at start) | timer <= 0: state 2, step 0, flag `0x8` cleared, speed 1.0 |
| 2, step 0 opening | morph runs | morph time > half its length (15 game frames): speed 0, timer = 120, step 1 |
| 2, step 1 open | timer -= dt | timer <= 0: speed 1.0, timer = 120, step 2 |
| 2, step 2 closing | morph runs | morph end (callback, 15 game frames): state 0, speed 0, morph time 0 |

The morph weight is 1 at time 0, so the closed lid is the morph target and the open lid is the base shape
[M]. The eye is vulnerable for 15 + 120 + 15 = 150 frames out of every 270. The cycle keeps running while form
A is dying.

Eye: every `10 + random 0..60` frames (every frame once form A has no hit points) it picks a new look
rotation x, y = random -30..30 degrees; its rotation moves half of the remaining difference per frame (no
dt). Cosmetic.

### Death of form A [H]

In the frame `hp` reaches 0 (10 % hits or an eye hit):

- base state 3; gauge = 100;
- form B: `0x1917C0(0x17, template 0x2D47E4, stats 0x2D43D8, animation 0, once)` (task
  `Enemy20_boss01_2_proc`), its model hidden for now, node state 7, node and model position = form A's
  position (the base matrix translation), rotation = the boss's;
- loop sound stopped, loop sound 0x3F started;
- a new task-less node gets copies of the parasite part's template and stats (hit points 10) and
  `hdAsBoss01ParaProc` is started with it; the parasite part's model is hidden.

State 3: every 6 frames a `VFXND_Death00` (kind 0xE; sizes scaled by 1.5, color (255, 0, 0, 192) from
`0x191670`) at the position of a random part (base, head, cannon, eyelid or eye). The code chooses between
kinds 0xE, 0xF and 0xC with `(int)(rand % 1000 * 0.001)`, which is always 0, so only kind 0xE appears [H].
The base model's scale changes by `0.005 * dt` per frame: x and z grow, y shrinks; when y <= 0.1 (180
frames): state 0x11 and the 0x3F sound stops. State 0x11: alpha -= `8 * dt`; at 0 state 0x12 and the task
ends. During these about 212 frames no hits are processed and no contact damage is given, but the six nodes
still exist with their own 100 hit points, so shots stop on them (except the two flag-4 parts) [M]. No score
is given for form A (score field 0).

## 3. Form B, "Boss01B" (0x165F20)

### Set-up [H]

Uses the node and pool instance (id 0x17) its creator prepared. Block B: color 255, size 1.5; contact
description damage 40.0; attack description damage 40.0. Model shown, animation 6, loop mode with
animation-end callback `0x1674C0`. Two `VFXND_TraceVEC3` (kind 8) ribbons and two `VFXND_DischargeSprite`
(kind 9) glows, color (96, 32, 255), follow two points: skeleton nodes 0x14 and 0x19 offset by (+48, 0, 0)
and (-48, 0, 0) in node space (the first frame uses nodes 0x16 and 0x1B). Loop sound 0x33 started. `pos` =
the model position; each frame model position = `pos`, node position = `pos + (0, 256, 0)`, model rotation =
node rotation, `EW + 0x6CA4` = node position, shadow with the radius (300), tint by hit points.

### Each frame [H]

1. Node state 0x13: clean-up and end without touching `+0x6C98`. (State 0x12 would set `+0x6C98 = 1` first;
   nothing reaches it.)
2. `dt' = dt * (2 - hp / max)`. Animation step `0.5 * dt'` (layers 0 and 2).
3. In states 0, 0xC, 0xD, 1, 8: `hdAsEnemyTakeHitsPart(node, node, B)`: damage * 0.7 (resistance 30), hit
   effect, combo, sound 0x49; the gauge falls by the same amount. Return 1: flash 3 times. Return 2: death
   (below). In state 7 (emerging) hits are ignored.
4. State machine (below).
5. In states 1 and 8, every frame: for each of 8 segments between two skeleton nodes,
   `hdAsPlayersHitByLineNoTimer(a, b, damage 40)` (0x18D480): every active living player without P flag
   `0x200` whose sphere (radius 135 around its center) the segment touches gets a 40-damage record; no
   invulnerability test on this side.
6. `hdAsEnemyBodyHitPlayers(node, damage 40)` in every state, also while emerging.

Segment node pairs (table `0x2D4918`) [H]: (21, 24), (30, 33), (4, 6), (7, 9), (26, 29), (34, 37), (10, 12),
(13, 15); the pair before them in the table, (20, 25), is the two ribbon points. Which limbs these are was
not worked out [L: eight limb segments].

### States [H]

| State | Animation | What happens | Ends |
|---|---|---|---|
| 7 emerge | 6 (120 frames = 240 game frames at full hit points) | nothing; not hittable | animation end (callback): state 0, blend (4.0) to animation 1 |
| 0 glide | 1, looping | loop sound restarted. Step A: phase = 0, rate = 0.10471976 (6 degrees), target = (random -1024..1024, 0, random -1024..1024), `dir = normalize(pos - target)`. Step B: `phase += rate * dt'`; `pos += dir * (-8 * sin(phase) * dt')`; at `phase >= pi`: phase = 0, count + 1 | count reaches 3: count = 0, back to step A, and `0x18D620` picks a random living player; if there is one, the attack is chosen (below), state 0xC, loop sound stopped |
| 0xC turn | 1 | yaw += `0.1 * dt'` of the difference to the aim point | under 1 degree: the chosen state starts with its animation (5 once for 0xD plus sound 0x3B; 4 for 8; 2 for 1) |
| 1 close swipe | 2 (42 frames = 84 game frames) | sound 0x30 at frame 2; segment hits every frame | animation end: state 0, blend to animation 1 |
| 8 long attack | 4 (100 frames = 200 game frames) | sound 0x32 at frame 38; segment hits every frame | animation end: state 0, blend to animation 1 |
| 0xD dash | 5, once (20 frames = 40 game frames) | once at frame 19.5: a white screen flash (`0x1435B0`, then `0x1435D0(180, (255, 255, 255, 192), (255, 255, 255, 0), 0)`: fades out over 180 frames). While frame >= 19.5: `pos += (aim - pos) * 0.05 * dt'` | when that step is shorter than 5 units (about 100 units from the aim point): state 1, animation 2 |
| 3, 0x11 | - | handled (callback 3 -> 0x11; 0x11 fades) but nothing sets state 3 | - |

One glide is 30 dt' frames and 152.8 units; three glides = 458 units along the direction fixed at the pick.
As for form A, the "passed the target" branch is dead code, and there is no clamp or wall test (reach about
1024 + 458 in theory) [H / M]. The yaw only changes in state 0xC.

Attack choice, with `d` = 3D distance from the node position to the chosen player's center and radius = 300
[H]:

- `d < 2 * radius` (600): next = 1 (close swipe), aim point = the player's position;
- `600 <= d < 3.5 * radius` (1050): next = 8 (long attack), aim point = the player's position;
- `d >= 1050`: next = 0xD (dash), aim point = the player's position + `(radius + player radius)` = 435 units
  toward the boss (horizontal).

All timings shrink with dt' (twice as fast near 0 hit points).

### Death [H]

On return 2 from `hdAsEnemyTakeHitsPart` (which has already added 200000 points to the player of the killing
hit and + 1 to the kill count): `EW + 0x6C98 = 1`, `EW + 0x6C9C = 0`; the four attached effects are stopped;
`0x18D0C0(0x16)`, `0x18D0C0(0x10)`, `0x18D0C0(0x12)` set state 0x13 on every Zako, on form A's base (if it is
still fading) and on the freed parasite; the screen fade is switched off (`0x143590`); loop sound stopped;
node and model released; task ends. No death animation or effect in this code (the demo shows it), as for
boss00.

## 4. Helpers

### Zako (id 0x16, `Enemy19_boss01_Zako_proc` 0x167560) [H]

Start: `0x18CEB0` (difficulty 3: hit points 0.001); B size 1.25; model shown, animation 0 looping, advanced
by a random 0.5..1.5 frames; contact description damage 25.0; a `VFXND_Blood00` (kind 0xC) streak along the
launch velocity in the id's color (96, 16, 160).

Each frame: model scale += `0.02 * dt` on all axes until 2.0 (50 frames); animation `0.5 * dt`;
`hdAsEnemyApplyHits` (a kill ends it: 200 points, death effect, kill sound 0x37, combo).

| State | Behavior |
|---|---|
| 7 flying | `p += velocity * dt`; velocity y -= `0.5 * dt`; at y <= 64: y = 64, velocity * (0.25, -0.25, 0.25), target = nearest player, state 0, speed = 4.0, floor splat `0x1417A0` (size 256..320) |
| 0 walking | no target: take the nearest player and stand still this frame; else yaw eases by `0.1 * dt` of the difference and `p += forward * 4.0 * dt`; target dropped when dead or frozen |

Then, in both states: `hdAsEnemyBodyHitPlayers(node, damage 25)` (test distance `13.5 + 72` = 85.5); if it
touched a player the Zako **ends** (kamikaze, no score). Otherwise a wall test with `hdAsStageLineHitWalls`
(on a hit the position becomes the hit point) and `0x18F480` (pushed out of other living enemies without
flag `0x1` to `0.8 * (r1 + r2)`, so also out of the boss's parts and other Zakos). Node y is forced to 100;
the model is drawn at the real height (64 on the floor). At its end, however it ends: a `VFXND_ScatterSprite`
burst (kind 3, 16 sprites, color (255, 0, 0, 192)), node and model released. Zakos are only launched while
form A lives; those alive carry over into form B's phase and are removed when form B dies.

### Free parasite (`hdAsBoss01ParaProc` 0x165540) [H]

Start: takes the second pool instance of id 0x12, model shown with animation 2; B size 1.0; contact
description damage 20.0; forward = (0, 0, 1) turned by its yaw; yaw set at once toward the nearest player;
fuse = 120.

Each frame: animation `0.5 * dt`; target = nearest player (re-taken when lost; with none it steers at
(0, 0, 0)); yaw = angle to the target (`0x18EDC0` with factor dt, so it snaps); steering
`dir = normalize(dir + 0.03 * dt * unit vector to the target)` (`0x141EC0`); `p += dir * speed * dt` with
speed = the node's speed field (4.0 from the stats); `hdAsEnemyBodyHitPlayers(node, damage 20)` (test
distance 85.5; it does not end on contact); wall push as a sphere of `1.2 * radius` = 96 (`0x18D020`); y
forced to 100.

- Fuse running (first 120 frames): hits are not processed (shots stop on it, no damage).
- Fuse at 0, once: a `VFXND_DischargeSprite` flame attached to it, a ring burst (`VfxRingBurst`, colors
  (255, 32, 255)), sound 0x2B.
- After that: `hdAsEnemyApplyHits` (10 hit points, 200 points; no kill sound for id 0x12); if not killed,
  speed += 1.0 per frame (no dt) up to 16.0. Killed: three `VFXND_Blood00` streaks, effects stopped, node
  freed, model returned.

At speed 16 with 0.03 steering its turning circle is about 530 units, so it sweeps past the player rather
than sticking to it [M, arithmetic]. It ends only when shot or when form B's death sets its state to 0x13.

### Callbacks [H]

- `0x16A6E0` (form A parts; acts only in node states 1, 2, 6, 7, 8), by node id: 0x11 -> state 0, head speed
  0; 0x12 -> state 0 and blend to animation 0 (not from states 6, 8); 0x13 -> state 0, cannon speed 0; 0x14
  -> state 0, lid speed 0, morph time 0; 0x10 nothing; others -> state 0, blend to animation 0.
- `0x1674C0` (form B): states 1, 2, 6, 7, 8 -> state 0 and blend (4.0) to animation 1, loop; state 3 -> 0x11.

## 5. Start and end of the fight

- The boss task yields in a loop until `EW + 0x6C94` is nonzero, before it does anything; no boss model or
  node exists during the intro demo [H] (0x167F10). The game-side set-up (camera limits, flag `0x1000`,
  music) is as for boss00.
- Gauge [H]: `+0x6CA0` = 200 for the whole fight; `+0x6C9C` = 200 at start, falls with form A's hit points
  to 100, is set to exactly 100 when form A dies, falls with form B's hit points, and is set to 0 at the
  kill.
- Camera point `+0x6CA4` [H]: form A's base sphere center while form A's task lives (also while it is
  dying), and form B's node position (`pos + (0, 256, 0)`) from form B's first frame; while both tasks run
  the later writer in task order wins [M].
- End [H]: `+0x6C98 = 1` in the frame of the killing hit on form B; no delay.

## 6. Delta-morph (.dma) files

| File | Frames (same layout as in boss00) | Use |
|---|---|---|
| `boss01Aa.dma` | {0 -> 1, 0.6667 s}, {1 -> 0, 0.6667 s} | base: looping at `0.5 * dt`, a 64-game-frame pulse; cosmetic |
| `boss01Ab.dma` | {0 -> 1, 1.25 s}, {1 -> 0, 1.25 s} | head: played once per mortar shot at 0.5 (120 game frames); **the shot is timed on it** (frame 20 of 60) and its end frees the head |
| `boss01Ae_00.dma` | {1 -> 0, 0.625 s}, {0 -> 1, 0.625 s} | eyelid: opening (first half) and closing (second half) at 1.0; **the vulnerability window is timed on it** |

A port can skip the morph geometry but must keep the three timelines: mortar fires 40 game frames after the
aim is complete and the head is busy for 120; the lid opens in 15 game frames and closes in 15. Without
RpDMorph the lid can be shown / hidden or scaled, and the head and base pulses dropped. The morph targets
are in the `DMorphPLG` chunks of `boss01Aa.dff`, `boss01Ab.dff` and `boss01Ae.dff` (not decoded). The `.uva`
files (UV animation dictionaries of the base, head, cannon and eyelid) are not driven by the boss code;
whether the model code plays them by itself was not followed.

## 7. Sounds and music

Records `{id, volume 0xAFF, pitch 0x1000}` at `0x2D41D0 + 12 * n` [H]; files from fbc_list.py on
`SE_BANK3.FBC`.

| Record | Id | Bank 3 file | Use |
|---|---|---|---|
| `0x2D41D0` | 0x33 (51) | `SE022.vag` | loop while form A glides (mode 0) and while form B glides (state 0); stopped for each attack and at death |
| `0x2D41DC` | 0x2F (47) | `SE018.vag` | Zako launched |
| `0x2D41E8` | 0x31 (49) | `SE020.vag` | parasite's triple shot |
| `0x2D41F4` | 0x3B (59) | `SE030.vag` | mortar fired |
| `0x2D4200` | 0x3D (61) | `SE032.vag` | record not used by these routines; id 0x3D is played by the mortar effect on impact (`hdAsSePlay(0x3D)`, 0x134FC0) |
| `0x2D420C` | 0x3F (63) | `SE034.vag` | loop while form A squashes |
| `0x2D4218` | 0x30 (48) | `SE019.vag` | form B close swipe, frame 2 |
| `0x2D4224` | 0x32 (50) | `SE021.vag` | form B long attack, frame 38 |
| `0x2D4230` | 0x3B (59) | `SE030.vag` | form B dash starts |
| `0x2D423C` | 0x2B (43) | `SE013.vag` | free parasite ignites |
| `hdAsSePlay(0x49)` | 0x49 (73) | `SE044.vag` | eye hit, form B hit, helper hit |
| `0x1911D0` | 0x37 (55) | `SE026.vag` | Zako killed (id 0x16 only) |

Music (`0x15CF50`, table `0x3A0820`) [H]: fight = track stage + 7 = 8 = `BGM08.wav`; 0x15 `JGL07.wav` on the
way in; 0x14 `JGL03.wav` once `+0x6C98` is set.

## 8. Other things a port needs

- Effect kinds by name (table `0x2D3230`) [H]: 3 `VFXND_ScatterSprite`, 8 `VFXND_TraceVEC3`, 9
  `VFXND_DischargeSprite`, 0xC `VFXND_Blood00`, 0xE `VFXND_Death00` (0xF `VFXND_Death01` is coded but never
  chosen), 0x10 `VFXND_EnmBullet_Parabola`, 0x11 `VFXND_EnmBullet_Straight`; plus `VfxRingBurst`, the floor
  splat `0x1417A0`, and the shared hit / death effects.
- No camera shake and no pad vibration anywhere in this fight; the only screen effect is the white flash of
  form B's dash [H].
- Effect colors (`0x191290`) [H]: ids 0x10, 0x11, 0x13, 0x14, 0x15, 0x17 (255, 0, 0, 255); 0x12
  (0, 128, 96, 160); 0x16 (96, 16, 160, 255).
- Models [H] (rwchar.py / rwps2.py): `boss01Aa.dff` 1393 vertices, 2536 triangles, rigid + morph;
  `boss01Ab.dff` 430 / 761, rigid + morph; `boss01Ac.dff` 533 / 800, 23 bones; `boss01Ad.dff` 79 / 120, 10
  bones; `boss01Ae.dff` 51 / 60, rigid + morph; `boss01Af.dff` 114 / 224, rigid; `boss01A_tama.dff` 87 /
  136, 10 bones; `boss01B.dff` 1223 / 1568, 39 bones. Textures in `boss01Tex.rp2`: `boss1A_01, 02, 03, 05,
  06`, `boss1B_00, 03`, `B01_tama`.
- Skeleton nodes used as origins: parasite 5 (shot), cannon 5 (Zako), form B 20 and 25 (ribbons) and the 16
  nodes of the segment table.
- Room [H] (`BSTAGE01.FBC`, only `MapModel.fbc`): `as_map01b.rp2` (2 sections, 4 textures),
  `as_map01bcoli.bsp` (walls, 48 triangles, x -1528.8..1528.8, z -1851.5..1851.5, y up to 1598.6) and
  `as_map01bcoli2.bsp` (floor, 6 triangles, x -1457.7..1457.7, z -1800.9..1800.9, y = -1.35). Players start
  at (-150, 1000) (player 1 at +135 x), 1000 units in front of the boss.
- Difficulty: nothing but the Zako's one-hit rule in difficulty 3. Time bonus and result as in boss00.
- The enemy time scale multiplies everything except the hit lockout and flash timers; the freed parasite's
  acceleration (+1 per frame) ignores dt.

## Not determined

- The comparison helper `0x1002B0` ("under 1 degree") is read as "less than", as in boss00.
- Whether the spawner copies the placement position into the boss's node (assumed; the record is all zeros
  anyway) and whether pool models are hidden until `0x18D5C0` shows them.
- World positions of the skeleton nodes (they come from the animations), which limbs form B's eight segments
  are, and what form B's two attack animations look like.
- The second argument of the Zako's wall test (`hdAsStageLineHitWalls`): the listing does not show where the
  segment start is written; assumed to be the previous position.
- The exact mortar flight time (depends on the player center height) and the looks of all effects; only
  parameters were read.
- What plays the `.uva` files and what `boss01B_03.anm`, `boss01B_00.anm` and `boss01Ae_00.anm` are for (the
  demos were not searched).
- Model flag `0x10` at model `+0x08` set by the free parasite, and stats word `+0x10` (0xA, 3).
- Whether sound 0x33 and 0x3F loop by themselves (VAG loop flags).
- How visible the "boss leaves the room" case is in play (no clamp on either form).

## Proposed names

```
00167f10	Enemy13_boss01_proc	form A: base + head + para + cannon + eyelid + eye (ids 0x10-0x15)
00165f20	Enemy20_boss01_2_proc	form B "Boss01B" (pool id 0x17, node id 0x11)
00167560	Enemy19_boss01_Zako_proc	cannon helper: lobbed, walks, explodes on touch (id 0x16)
00165540	hdAsBoss01ParaProc	freed parasite: homing, ignites after 120 frames (id 0x12)
0016a6e0	hdAsBoss01PartAnimEnd	form A parts: back to state 0 by node id, clears the part's speed variable
001674c0	hdAsBoss01BAnimEnd	form B: 1/2/6/7/8 -> 0 (anim 1), 3 -> 0x11
00134fc0	VFXND_EnmBullet_Parabola	effect kind 0x10: lobbed shell, sphere hit on landing, sound 0x3D
0018d0c0	hdAsEnemyEndById	(id) state 0x13 on every node with that id
00186dc0	hdAsEnemyEnd	(node) state 0x13
00191b20	hdAsEnemyPoolTake	(id) free model instance of that id or 0
00191a50	hdAsEnemyPoolFree	(id) free instance count of that id's pool
00191720	hdAsEnemyNodeNew	task-less node appended to the enemy list
0018eb60	hdAsAnimEventOnce	({layer, done, frame}, model) 1 once when the layer's frame is reached
0018edc0	hdAsEnemyTurnTo	(factor, point, E) ease yaw toward a point
00141ec0	Vec3SteerToward	(k, dir, from, to) dir = normalize(dir + k * unit(to - from))
0018f480	hdAsEnemyPushOutOfEnemies	(node) 0.8 * (r1 + r2), 3D
0018ee30	hdAsPlayerDistance	(player, point)
0014c360	ModelGetAnimFrame	(model, layer, index) current time in 24-per-second frames
0014c990	ModelAnimBlendTo	(start, blend time, model, index, ?)
0014c8c0	ModelAnimSetMode	(x, model, 0 loop / 0x10 once)
0014c8f0	ModelAnimSetModeCb	(x, model, mode, callback, arg)
0014cb50	ModelAnimSet	(time, model, index)
0014c7b0	ModelAnimSetCallback	(model, callback, arg)
001435d0	ScreenFadeStart	(frames, rgba from, rgba to, ?)
001435b0	ScreenFadeOn
00143590	ScreenFadeOff
```

---

Part of the [MiSTer Boomer Shooter Collection](../../../README.md).
This project was developed with the assistance of AI.
