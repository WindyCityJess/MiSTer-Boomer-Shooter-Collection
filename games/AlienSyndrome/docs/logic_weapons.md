# Alien Syndrome (PS2): weapons and options

Findings from reading the decompiled `AS.ELF` listing (`data/ghidra/annotated`) and dumping tables with
`build-tools/elf_table.py`. Nothing here was verified by running the game. This file extends the sections
"Weapons" and "Not determined" of [logic_stage_player.md](logic_stage_player.md) and uses the same conventions:

- **[H]** high (the code shows it directly), **[M]** medium (the code shows the mechanics, the meaning is
  inferred), **[L]** low (a guess that fits). `(0x......)` is the function a claim comes from.
- "P" is the player structure, "E" the common entity header, "slot" the 0x70-byte weapon slot, "dt" the frame
  scale. All speeds and timers are per 1/60 s and multiplied by dt unless a line says otherwise.
- "node" is an enemy list node (E at node `+0x14`, so node `+0x1C` = position, `+0x40` = radius, `+0x7C` = hit
  points, `+0x9C` = hit list).

## Summary

| # | Kind | Enemy test | Ends on | Hit kind | Lockout |
|---|---|---|---|---|---|
| 0 | fast straight shot, small random spread | line, nearest enemy | enemy, wall, life | 0 | 0 |
| 1 | piercing laser beam | line, every enemy touched | wall, life (not on enemies) | 1 | 12 |
| 2 | thrown grenade: gravity, bounces, timed explosion | none in flight; sphere 384 while exploding | timer only | 2 | 5 |
| 3 | slow fireball whose hit sphere grows | sphere 64 growing 1 per frame | enemy, wall, life | 3 | 0 |
| 4 | flame thrower: continuous stream of flame puffs | sphere per puff, 12.8 to about 64 | puff fades (32 frames) | 4 | 5 |
| 5 | homing missile, launched upward | line, nearest enemy | enemy, wall, floor, life | 5 | 0 |
| 6 | 8-shot fan over 90 degrees (timed prisoner weapon) | line, nearest enemy | enemy, wall, life | 6 | 0 |
| option attack | expanding blast around the player | distance < blast radius | 210 frames | -1 | 5 |

The kinds are [H] for the behavior and [M] for the names (laser, grenade, fireball, flame thrower, missile);
no weapon name string exists in the code read. "Hit kind" is word 0 of the hit description and equals the
weapon index [H]. "Lockout" is word 2 of the hit description, see the next section.

## How a hit is applied (shared by every weapon)

- Every weapon fills a 0x30-byte hit description and passes it to `0x190CF0` or `0x190F20`, which call
  `HitRecordAdd` for each enemy hit [H]. Words: 0 kind, 1 damage, 2 lockout, 3 shot speed, 4-6 position,
  7-9 vector, 10 attacker's E, 11 zero [H] (0x152EB0 and every weapon task).
- Damage is always `slot +0x58 * owner E +0x74` (the owner's damage multiplier) [H].
- `HitRecordAdd` returns 0 when all 32 pool records are in use; a shot that "ends on an enemy" tests that
  return value, so with a full pool the shot passes through without effect [H] (0x152EB0, 0x1A2030).
- The enemy side is one shared function, `0x18DEC0(node, enemy work)`, called by the enemy tasks (seen in
  0x1863D0) [H]. For each pending record:
  - kind 8: hit points -= 10000 (instant kill; no player weapon uses kind 8) [H].
  - The attacker's player index comes from attacker E `+4`. The enemy work holds one lockout timer per
    player at work `+0x34 + 4 * player`. A record is applied only when that timer is <= 0; then the timer is
    set to the record's lockout value (description word 2) [H]. The timers count down by dt in `0x18E480`
    [H]. So lockout = frames during which this enemy ignores every further hit from the same player
    (any weapon, the options and the option attack included) [M].
  - Applied damage = `damage - damage / 100 * node +0x90`, so node `+0x90` (E `+0x7C`) is a resistance in
    percent [M]. Nothing is subtracted when node flag `0x8` is set, but the lockout and the combo still
    count [H].
  - At hit points <= 0 the player gets the score in node `+0x94` (`hdAsPlayerAddScore`) [H].
  - With lockout 0, several records in the same frame all apply [H].
- Side finding, statistics block (P `+0x3B4`): word 0 is incremented per kill; `0x18D730(P, 1)` adds 1 to
  word 1 per applied hit and keeps its maximum in word 2 (it also awards a bonus at multiples of 5, not
  followed); word 3 is a timer, +5 per hit and +30 per kill, capped at 180, with its maximum in word 4.
  This confirms the "combo-like" guess in the other document [M] (0x18DEC0, 0x18D730).
- Enemy node flags seen: `0x4` cannot be hit (0x190CF0, 0x190F20); `0x2` not chosen as a missile target
  (0x1A3BE0); `0x8` takes no damage (0x18DEC0); the option attack skips enemies with any of `0x2C`
  (0x12B600) [H for the tests, meanings M].

## Common frame of every weapon task

All seven tasks have the same skeleton [H] (0x1A2030, 0x1A1070, 0x19FA20, 0x19E1A0, 0x19B650, 0x19A3F0,
0x199480):

1. Allocate `slot +0x0C` shot records (weapon 4 uses fixed counts) and the draw batches.
2. Loop until slot flag `0x4`: on flag `0x8` free every shot; dt = 0 while game flag `0x1` or `0x8` is set
   (so the shots freeze but are still drawn); fire delay -= dt; when the delay is <= 0 and flag `0x2`
   (trigger) is set and a record is free, start a shot and set the delay to `slot +0x5C`; update every
   shot; yield.
3. On exit free everything and set slot flag `0x10`.

Shared details:

- Weapons 0, 1, 2, 3 and 6 overwrite the slot's muzzle direction (`+0x2C`) at the moment of firing with
  (0, 0, -1) rotated about Y by the owner yaw (`slot +0x3C`). The direction read from the gun model is
  therefore not used; shots are horizontal [H]. Weapon 5 overwrites it with (0, 1, 0) [H]. Weapon 4 uses
  the whole owner rotation (`slot +0x38`) instead [H].
- Wall test: `0x15DCE0(result, from, to)`; the result holds the hit point at `+8` and the normal at
  `+0x14` [M] (0x19FA20, 0x19B650).
- Every task owns a muzzle flash (0xC0 bytes, started with `0x14B850`, faded by `0x1A3A60(dt, flash)`) [M];
  it is visual only.
- Effects made with `0x147A40(kind, 0)` are tasks from the table at `0x2D3230` (0x30 bytes per record:
  proc, name, stack argument) [H] (0x147A40, 0x1436C0). Kinds used here: 3 `VFXND_ScatterSprite`,
  4 `VFXND_TexAnim`, 7 `VFXND_Ring2`, 8 `VFXND_TraceVEC3`, 9 `VFXND_DischargeSprite`, 10 `VFXND_Bomb`,
  12 `VFXND_Blood00`. All are visual except kind 10.

## Slot parameter columns per weapon

Set by `0x1A3EE0`. "same" = same meaning as in weapon 0.

| # | `+0x0C` max shots | `+0x54` speed | `+0x58` damage | `+0x5C` delay | `+0x60` life |
|---|---|---|---|---|---|
| 1 | same (2) | same (64) | same (4.0) | same (12), **and** sent as the lockout | same (60); a beam stopped by a wall keeps its record until the life runs out |
| 2 | same (3) | **throw strength**: replaced by the fire magnitude 0..1 | same (1.0), per explosion hit | same (20) | **fuse**: 90 frames until the explosion |
| 3 | same (4) | same (24) | same (1.7) | same (10) | same (90) |
| 4 | **not read** | **not read** | same (1.0), per puff hit | **not a delay**: sent as the lockout (5) | **not read** |
| 5 | same (5) | same (16), each missile gets 90-100 % of it | same (0.75) | same (16) | same (180) |
| 6 | **volley size** (8), all fired at once | same (64) | same (2.0) | **not read** | same (16), **and** the time between volleys |

All [H] (each cell from the weapon's task; the "not read" cells from listing every slot offset the task
reads).

## Weapon 1: piercing laser (0x1A1070)

- Record 0x40 bytes [H]: word 0 state (0 free, 1 flying, 2 stopped by a wall); 1-3 head; 4-6 tail; 7-9
  direction; 10 speed; 11 maximum length 512; 12 width 32; 13 life.
- Start: head = tail = muzzle position with **y forced to 100**; direction from the owner yaw; sound
  `slot +0x10` (0x23) [H]. Two visual effects (kinds 3 and 7) at the muzzle; beam color (64, 160, 255)
  from `0x2D72F0` [H].
- Each frame: head += direction * speed * dt. The tail stays where it is until it is more than 512 behind
  the head, then it follows at 512 [H].
- Enemies: `0x190CF0(1, head, tail, hit)`: every enemy whose sphere touches the head-tail segment gets a
  record; the return value is ignored, so the beam never ends on an enemy [H]. The description carries
  lockout = `slot +0x5C` = 12 frames, so one enemy takes at most one hit per 12 frames from this player [H/M].
- Walls: line from the previous head to the new head; on a hit the state becomes 2 (hidden, sparks from
  `0x142B60` and `0x142D30`) [H]. In state 2 the life keeps counting and the record is freed only at 0, so
  with 2 records at most two beams can be fired per 60 frames [H].
- Life 60 frames; range 64 * 60 = 3840 [H].

## Weapon 2: grenade (0x19FA20)

- Record 0x4E4 bytes [H]: word 0 state (0 free, 1 flying, 2 exploding); 1 trail index 0-15; 2-4 position;
  5-7 velocity per frame; 8 throw strength; 9 timer; 10 gravity; 11 sprite batch; 0x48 trail batch; the rest
  is 4 + 16 visual particles of 0x3C bytes.
- The fire magnitude (P `+0x46C`, 0..1 from the fire stick, 1.0 for Circle/Cross) is copied into
  `slot +0x54` by the input code (0x196D40) [H]. Start: velocity = normalize(direction + (0, 0.75, 0)) *
  strength * 16, which is 12.8 * strength forward and 9.6 * strength upward per frame; gravity = -0.5 per
  frame; timer = `slot +0x60` = 90; sound `slot +0x10` (0x27) [H]. So the stick deflection sets how far the
  grenade is thrown [M].
- Each frame in flight [H]: position += velocity * dt; velocity.y += gravity * dt.
  - Floor: `0x15DBE0` with the old and the new position; on a hit with new y <= hit y: y = hit y + 1,
    velocity x and z *= random 0.4-0.5, velocity y *= -(random 0.25-0.35). The bounce sound
    `slot +0x14` (0x28) depends on a comparison of |velocity y| with 4.0 [M]. The listing also builds an
    unused point 10000 below the old position; the real end point of this line may be that one [L].
  - Walls: `0x15DCE0` from the old to the new position; on a hit the position becomes the hit point and the
    velocity is reflected about the wall normal (`0x1457E0`) and multiplied by 1.1; sound 0x28 [H].
  - **No enemy test in flight** [H]. There is no pit handling either [H].
- When the timer reaches 0: state 2, timer = 20, sound `slot +0x18` (0x29), camera shake
  (`0x148C00(0.5, 0, 10, 1, ...)` [M]), explosion effects [H].
- Exploding, each frame for 20 frames: `0x190F20(384.0, 0, position, hit)`: every enemy whose center is
  within 384 + its radius gets a record with damage 1.0 * multiplier, lockout 5.0, speed word 32.0 [H].
  With the lockout that is about 4 applied hits per enemy [M].

## Weapon 3: fireball (0x19E1A0)

- Record 0x3C bytes [H]: word 0 active; 1-3 head; 4-6 tail; 7-9 direction; 10 speed; 11 length 128;
  12 radius, starts 64; 13 life; 14 trail effect (kind 9, follows the head).
- Start: head = tail = muzzle position; direction from the owner yaw; sound `slot +0x10` (0x2A) [H].
  Color (255, 160, 32) [H].
- Each frame [H]: head += direction * speed * dt; the tail is put 128 behind the head with a random
  +/-20 % jitter per axis; radius += dt (64 at start, 154 after 90 frames).
- Enemies: `0x190F20(radius, 0, midpoint of head and tail, hit)`: every enemy whose center is within
  radius + its radius gets a record; if any record was added the shot ends [H]. Lockout 0.
- Walls: line from the previous head to the new head; a hit ends the shot (effect kind 3) [H].
- Life 90 frames; range 24 * 90 = 2160 [H]. 32 spark particles (0x44 bytes) are visual only [H].

## Weapon 4: flame thrower (0x19B650)

Not a shot weapon: a stream that is always computed while the task runs, plus short-lived flame puffs that
do the damage.

- Fixed sizes, not from the slot [H]: 4 curve control points, 16 stream segments (17 nodes), 32 puffs
  (0x58 bytes each), 32 sparks (0x44 bytes, visual), stream length 224.
- Stream [H unless noted]:
  - A local copy of the owner rotation chases `slot +0x38` by 0.15 * dt of the remaining angle per frame, so
    the flame lags behind a turn. It is reset to the owner rotation when the weapon is selected and when
    the trigger is pressed.
  - End point = muzzle + (0, 0, -L) rotated by that rotation, L = 224 * random 0.975-1.0.
  - 17 nodes are sampled from a 4-point curve (`0x1CEFD8`, `0x1CF3F8`, `0x1CE1C0`) built from the muzzle,
    the end point and the previous end point extrapolated by 20 times the frame-to-frame movement. The
    exact control points are not clear in the listing [L].
  - Each node's y is raised by `L * 0.1 * k[i]`, with `k[i] = (1 - f(i * 90 degrees / 17))^2` and f either
    sine or cosine (not determined) [M].
  - The nodes are then re-spaced so that every segment is exactly 224 / 16 = 14 long.
  - Walls: each segment is tested with `0x15DCE0`; on a hit the segment's end node is moved to the hit
    point + normal * 0.01 * segment index. Later nodes are not cut off [H].
  - Shown segments: 3 while the weapon is selected and idle (pilot flame [M]), +1 per frame while firing,
    up to 16; 0 when not selected. This is drawing only.
- Puffs [H]:
  - A tick counter makes one tick per 1/60 s. While the trigger is held, each tick starts one puff in a
    ring of 32: state 1 (riding the stream) at node 4, size 64 growing 16 per frame, color
    (255, 160, 96, 255) with alpha falling 255 / 32 per frame, so a puff lives 32 frames.
  - Riding: position = its node; node index +1 per tick. Past node 16, or when the trigger is released, it
    becomes free (state 2): it drifts along the stream direction at 2 +/- 1 per frame, slowing by 0.5 per
    frame.
  - Damage: while the puff's alpha is above 128 (about its first 16 frames),
    `0x190F20(size * 0.2, 0, position, hit)` every frame: radius 12.8 growing 3.2 per frame, plus the enemy
    radius; damage 1.0 * multiplier; lockout = `slot +0x5C` = 5 frames. A puff is not removed by a hit [H].
  - So an enemy standing in the flame takes 1.0 * multiplier about every 5 frames [M], and the reach is the
    stream from node 4 (56 units) to the tip (224 units) plus the puff radius [M].
- Sounds [H for the calls, M for the roles]: trigger pressed: `slot +0x10` (0x24) once and `slot +0x14`
  (0x25) as a loop (`0x18CFD0` keeps its handle); trigger released: loop stopped (`0x18CEF0`) and
  `slot +0x18` (0x26). The loop volume is set to 0 while paused (`0x1B5990`).
- While the trigger is not held the task adds a random +/-10 degrees to `slot +0x3C` each frame; the slot
  value is rewritten by `hdAsWeaponSetAim` every frame, so this only makes the idle flame flicker [M].

### Weapon 4's extra object

- The model block has one more object at `+0xA00`. `0x197AA0` shows it and sets player flag `0x10000` when
  weapon 4 is selected, and hides it when another weapon is selected [H].
- Each frame `0x195980` copies the matrix of body node **3000** to it (the node ID is the word at
  player-control work `+0x2C`, read through P `+0x484`; its initial value 3000 is at `0x3CE6C4`) and draws
  it [H].
- Nothing in the weapon 4 task or any other code read uses it, so it is visual only: a second model part
  carried on the body while the flame thrower is held, probably a fuel tank on the back [L].

## Weapon 5: homing missile (0x19A3F0)

- Record 0x74 bytes [H]: word 0 active; 1 target enemy node or 0; 2 trail effect (kind 8); 3-5 position
  (drawn and tested); 6-8 previous position; 9-11 trail point (position - direction * 8); 12-14 path
  position; 15-17 wobble offset; 18-20 wobble goal; 21-23 aim point used without a target; 24-26
  direction; 27 life; 28 speed.
- Target choice `0x1A3BE0(position, 2)`: the nearest enemy with hit points > 0 and node flag `0x2` clear,
  within 10000 [H].
- Start [H]: the slot direction is set to (0, 1, 0), so the missile leaves **straight up**; target chosen
  from the muzzle position; without a target the aim point is muzzle + (0, 1024, 0) + random
  (+/-128, 0..128, +/-128); speed = `slot +0x54` * random 0.9-1.0; life = `slot +0x60`; sound
  `slot +0x10` (0x2B).
- Each frame [H]:
  - If the target's hit points are <= 0, choose again from the missile position; with none, aim point =
    position + random (+/-1024, 0..1024, +/-1024).
  - path += direction * speed * dt; direction = normalize(direction + normalize(goal - path) * 0.15 * dt),
    goal = target center or the aim point.
  - Wobble: with 5 % chance per frame the wobble goal becomes random +/-(speed * 2 * dt) per axis; the
    offset moves 0.1 * dt of the way to it; position = path + offset.
  - Enemies: `0x190CF0(0, position, previous position, hit)`, nearest enemy only; a hit ends the missile.
    Lockout 0.
  - Walls: line from the previous position to the position; a hit ends it. y < 0 (floor) ends it. Life
    <= 0 ends it.
- On any end: sound `slot +0x14` (0x2C) and an explosion effect (kind 3). The explosion does **no** area
  damage [H].

## Weapon 6: fan shot, the timed prisoner weapon (0x199480)

- Record 0x38 bytes, the same layout as weapon 0 [H]: word 0 active; 1-3 head; 4-6 tail; 7-9 direction;
  10 speed; 11 length 64; 12 width 24; 13 life.
- A volley is fired only when the timer is <= 0, the trigger is held and **all** `slot +0x0C` = 8 records
  are free. All 8 start at once; the timer is then set to `slot +0x60` (16), not to the delay field [H].
- Shot i (0-7): direction = owner direction rotated about Y by `-45 + i * 90 / 7` degrees (a 90-degree fan,
  12.86 degrees apart); head = muzzle + direction * 64; life 16 [H]. Sound `slot +0x10` (0x1F) through
  `0x1B5A30(id, 0xAFF, 0x800)` [H].
- Each frame: the same as weapon 0: head += direction * speed * dt; `0x190CF0(0, head, tail, hit)` (nearest
  enemy) ends the shot; then `0x15DCE0` from the previous tail to the head ends it with sparks; life [H].
- Range 64 + 64 * 16 = 1088. Damage 2.0 * multiplier per shot, lockout 0 [H].
- How it is given and taken away (15 s timer, previous weapon restored) is in the other document; the timer
  display is effect kind 0x15 made by `0x1421D0` [M].

## The per-weapon table at 0x2D7190

- `0x197D00` copies the 7 words (2000, 2000, 2000, 2000, 2000, 3000, 2000) to player-control work `+0x10`
  and stores that address in P `+0x480` [H].
- The only reader is `0x195980`: `0x14D150(body model, table[current weapon])` [H]. `0x14D150` searches the
  body model's node list (model `+0x84`: count at `+4`, 16-byte entries at `+0x10` with the ID in word 0)
  for that ID and returns the matching 0x40-byte matrix; the matrix is copied to the weapon model object at
  `+0x30` [H].
- So the table is **the ID of the body node (bone) each weapon model is attached to** [H]: node 2000 for
  weapons 0-4 and 6, node 3000 for weapon 5. That 2000 is a hand and 3000 a shoulder or the back is a
  guess [L]. Weapon 4's extra object uses node 3000 as well (above).

## Options (HdAsOption_Proc, 0x198860)

### Structure (P `+0x35C`, 0x58 bytes)

| Offset | Meaning | Conf. |
|---|---|---|
| `0x04` | flags: `0x1` fire, `0x2` add one option, `0x4` attack request, `0x8` attack running, `0x10` end request, `0x20` hidden, `0x40` set the stock to 0, `0x80` snap both options to the player, `0x100` task ended | H |
| `0x08` | maximum number of options, 2 | H |
| `0x0C` | stock: options owned, 0-2 | H |
| `0x10` | the player's **current** weapon, written every frame by `0x1A3D10`; selects the formation | H |
| `0x14` | weapon index used for the options' own shots, fixed when the task is created | H |
| `0x18` | pointer to the two option model objects (model block `+0xB40`, `+0xC80`) | H |
| `0x1C` | owner position | H |
| `0x34` | owner rotation in degrees (`+0x38` yaw) | H |
| `0x40` | camera direction | M |
| `0x4C` | option task | H |
| `0x50`, `0x54` | owner's E; world handle | H |

Sources: 0x1A3D70, 0x1A3D10, 0x198860. The setter of flag `0x40` was not found. Flag `0x80` is set by
`0x194560` (boss room transition).

### Following the player

The task keeps a 0xA8-byte record per option on its stack: direction, side offset, position, rotation, a
complete weapon slot, and the model object [H].

- Side offset: (96, 0, 0) for option 0 and (-96, 0, 0) for option 1 [H].
- Each frame: goal = owner position + side offset rotated by the owner rotation; the option's y is set to
  100 and then position += (goal - position) * 0.2 * dt. Not done while game flag `0x1` is set [H]. So
  the options trail to the left and right of the player with a soft lag [M].
- Flag `0x2` (item type 7): the new option starts at the owner position and the stock goes up, at most 2
  [H]. Flag `0x80` puts both at the owner position [H].
- Only options with index < stock are shown; none while flag `0x20` is set [H].
- The stock starts at 0 for every stage (argument of `0x1A3D70` in 0x194EE0), and the code that saves and
  restores a player between stages does not touch the option structure [M].

### Formation by the player's current weapon

Option yaw relative to the player's facing yaw (option 0, option 1) [H] (switch on `+0x10`):

| Current weapon | Option 0 | Option 1 |
|---|---|---|
| 0, 6 | +0 | +0 |
| 1 | orbit, see below | orbit |
| 2 | +135 | -135 |
| 3 | +45 | -45 |
| 4 | +90 | -90 |
| 5 | +180 | +180 |

- The option's weapon slot gets yaw + 180 (below), so the shots leave at the table value + 180 degrees
  from the player's own shot direction: **backward** with weapons 0 and 6, forward diagonals with weapon
  2, rear diagonals with weapon 3, sideways with weapon 4, forward with weapon 5 [H for the angles, M for
  the wording, which depends on the rotation convention].
- Weapon 1: the side offsets are rotated by a spin angle instead of the owner rotation; the angle grows
  4.1 degrees * dt per frame (one turn in about 88 frames), so the options orbit the player at radius 96.
  Option 0's yaw is spin + 180, which makes its shots tangent to the orbit. The listing does not show
  option 1's yaw being written in this case (it would keep its last value); this may be a decompiler
  omission and should be checked in the disassembly [M]. With any other weapon the spin angle returns to
  0 by 20 % per frame [H].
- Difficulty 3 forces `+0x10` to 0 (the weapon 0 formation) [H].

### How options fire

- They do **not** use the player's weapon. When the task starts it creates one weapon task per option
  from table `0x2D71C0` with the index in `+0x14`, calls `0x1A3EE0` for it, and then overrides [H]:
  maximum shots 1, damage 2.0, delay 30, life 30, first sound 0x2D.
- `+0x14` is the player's weapon at the moment the player task starts (0x194EE0). P `+0x44` is 0 then
  (0x197D00) and is not restored from the saved data, so it is always 0: **options always fire weapon 0
  shots** (`hdAsWeapon00_Proc`: speed 48, straight, nearest enemy, ends on enemy or wall) [H for the code
  path, M for "always"].
- So each option has one shot alive at a time, one shot per 30 frames, range 128 + 48 * 30 = 1568, damage
  2.0 * the owner's multiplier (weapon 0 itself does 0.6) [H].
- Option flag `0x1` is set by the input code while the player fires and cleared when he stops, changes
  weapon, or is frozen (0x196D40, 0x197AA0, 0x195CB0, 0x194AC0) [H]. While it is set, every option with
  index < stock gets trigger flag `0x2` in its slot plus: muzzle position = option position, rotation =
  option rotation with yaw + 180, camera direction [H]. Otherwise the trigger flag is cleared.
- The owner E in the option slots is the player's, so score, combo and the per-player lockout count for
  that player [H].
- The option slots never receive flag `0x8`: option shots in flight are not removed by `0x194560` [H].

### The R1 option attack

Request (0x196D40) [H]: R1 newly pressed, difficulty not 3, stock > 0, attack not running, fire input not
disabled. The input code then sets option flag `0x4`, counts the use (`0x198740(stats, 1)`), sets player
flag `0x80000`, gives **both** players flags `0x20 | 0x40 | 0x200` with speed and fire magnitude 0 and
their pending hits freed, sets the enemy time scale (`enemy work +0x6C90`) to 0, and sends UI request 3.

Start (0x198860) [H]: on flag `0x4` with `0x8` clear, the request is dropped if the stock is < 1;
otherwise **stock - 1** (one option is used up per attack), flag `0x8`, sound 0x2E, and effect kind 10
(`VFXND_Bomb`, 0x12B600) is created with its owner = the player's E and its center = the player's
position (x, z).

The blast (0x12B600) [H unless noted]:

- It counts frames by task runs (+1.0 per frame, **not** scaled by dt) and has three phases:
  - 0, frames 1-45: charge-up visuals only.
  - 1, frames 46-195 (150 frames): blast radius starts at 128 and grows by a step that itself grows 0.15
    per frame (radius = 128 + 0.075 * n * (n - 1) after n frames), capped at 1600, which it reaches after
    about 141 frames. Camera shake every frame.
  - 2, frames 196-209: fade out. At frame 210 the task sets effect work `+0x10` = 1 and ends.
- In phase 1, every frame, every enemy that is in use, has hit points > 0, has none of the node flags
  `0x2C`, and whose center is closer to the blast center than the radius (the enemy radius is not added)
  gets a hit record: kind -1, damage = **2.0 * the owner's multiplier** (1.5 * during a boss fight, game
  flag `0x1000`; chosen once when the effect starts), lockout 5.0, position = the enemy's position,
  vector = unit vector from the center to the enemy, attacker = the owner's E.
- With the 5-frame lockout an enemy inside the blast for all 150 frames takes about 30 hits: about 60 *
  multiplier in total (45 * in a boss fight) [M]. Enemies are frozen (time scale 0) but still process
  their hits; whether every enemy routine does so while frozen was not checked.
- Walls do not block the blast [H].

End [H]: when the effect reports finished, the option task clears flag `0x8`. The input code then clears
player flag `0x80000`, removes `0x20 | 0x40 | 0x200` from both players, sets the enemy time scale back to
1.0, sends UI request 2, and gives each active player 120 frames of blinking invulnerability.

## Corrections to logic_stage_player.md

- Option structure: `+0x14` is not "the player's weapon index" in the sense of the current weapon. The
  current weapon is `+0x10` (formation only); `+0x14` is fixed at creation and is always 0.
- `0x194560` (`hdAsPlayerClearShots`): only the current weapon's slot gets flag `0x8`, and the option gets
  flag `0x80`, which moves the options to the player; it does not drop the options' shots.
- "attaches the weapon model to a hand bone": the node is per weapon (table `0x2D7190`); weapon 5 uses
  node 3000, the others node 2000.
- Weapon table: the columns do not all keep their weapon 0 meaning (see "Slot parameter columns").
  Weapon 4 reads none of max shots, speed and life; weapon 6 does not read its delay.
- Slot `+0x2C` "muzzle direction": the value from the gun model is replaced by the weapon tasks at the
  moment of firing.
- Hit record `+0x0C` is the weapon index (-1 for the option attack, 8 = instant kill) and `+0x14` is the
  per-player lockout in frames.
- Enemy node flags: besides `0x4`, bits `0x2`, `0x8` and `0x20` have meanings (above).

## Not determined

- The exact control points and the height profile of the flame thrower's stream curve.
- Whether option 1's yaw is really left unchanged in the weapon 1 orbit.
- The end point of the grenade's floor test line, and the exact condition of its bounce sound.
- Who sets option flag `0x40`, and whether a death or a continue changes the option stock.
- The bonus that `0x18D730` awards at combo multiples of 5.
- What body nodes 2000 and 3000 are, and what the weapon 4 extra object looks like.
- Whether every enemy routine applies hits while the enemy time scale is 0.

## Proposed names

```
0012b600	VFXND_Bomb	effect kind 10 (name from table 0x2D3230): the option attack blast
00147a40	VfxCreate	(kind, arg) start an effect task from the current effect table, returns its work
001478d0	VfxIsAlive	(work) nonzero while the effect task exists
00147850	VfxSetTable	(table, set) register an effect table
00147870	VfxSelectTable	(set)
001a3a60	hdAsWeaponFlashUpdate	(dt, flash) fade the muzzle flash
001a3be0	hdAsEnemyNearestForMissile	(pos, flag mask) nearest live enemy without the masked node flags
001a3de0	hdAsOptionClear	clear the 0x58-byte option structure
001a40b0	hdAsWeaponSlotClear	clear a 0x70-byte weapon slot
0018dec0	hdAsEnemyApplyHits	(node, enemy work) common enemy damage: lockout, resistance, score, combo
0018e480	hdAsEnemyTimers	(dt, enemy work) count down the per-player hit lockouts and effect timers
0018d730	hdAsPlayerComboAdd	(P, n) hit combo counter and its maximum
0014d150	ModelNodeMatrixById	(model, node id) matrix of a body node, 0 if absent
001457e0	Vec3Reflect	(out, in, normal) reflected and normalized
00261848	Vec3Normalize	(out, in)
00261910	Vec3Length	(v)
00261ad0	Vec3Transform	(out, in, count, matrix)
00146b50	MatrixFromEulerDeg	(x, y, z, out)
0011f898	Rand	integer random number
001460c0	QuadFromSegment	(width a, width b, out 4 points, view dir, p0, p1) camera-facing strip
0018cfd0	SeLoopStart	(handle, id) play once and keep the handle
0018cef0	SeLoopStop	(handle)
001b5990	SeSetVolume	(handle, volume)
001b5a30	SePlayEx	(id, volume, pitch?)
00148c00	CameraShake	(strength, ?, time?, ?, world, ?)
001421d0	hdAsWeapon6TimerEffect	(time, player) effect kind 0x15 shown while weapon 6 is active
00142d30	VfxWallSparks	spark burst where a shot hits a wall
00142b60	VfxRingBurst	ring effect used by the laser, the grenade and the blast
```

---

Part of the [MiSTer Boomer Shooter Collection](../../../README.md).

This project was developed with the assistance of AI.
