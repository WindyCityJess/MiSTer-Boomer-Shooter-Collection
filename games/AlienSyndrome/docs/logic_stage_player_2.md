# Alien Syndrome (PS2): stage and player, second pass

Follow-up to [logic_stage_player.md](logic_stage_player.md): its "Not determined" list (stage and player
parts), the camera task, and a spot check of its numbers. Same sources (the decompiled listing in
`data/ghidra/annotated`, tables dumped with `build-tools/elf_table.py`, the unpacked stage files) and the same
conventions: **[H]** the code or data shows it directly, **[M]** mechanics shown and meaning inferred, **[L]** a
guess that fits; `(0x......)` is the function a claim comes from; "dt" is `(60.0 / *0x3DA098) * *0x3DA0A0`.
Nothing here was verified by running the game.

Offsets used below: player-control work `W = *0x3E016C`; player `n` is `P = W + 0xA0 + n * 0x48C`, so
`W + 0xA4` = P flags, `W + 0x49C` = position, `W + 0x4C0` = radius, `W + 0x4E0` = invulnerability timer,
`W + 0x4FC` = hit points, `W + 0x51C` = hit list (`P + 0x47C`), `W + 0x454` = statistics word 0.

## Open questions resolved

### 1. Stage file group 3 = enemy patrol paths (RenderWare splines)

- Group 3 of `StageNN.fbc` is the nested container `Path.fbc`; its entries are `NNNN.spl`, RenderWare spline
  chunks (chunk type `0x0C`, version stamp `0x1400FFFF`) [H] (file listing with `fbc_list.py`). Group order in
  the file is MapModel, Item, Prisoner, Path, Door, which matches indexes 0-4 in `0x15E640` [H].
- Counts: stage 0 = 57, stage 1 = 64, stage 2 = 64, stage 3 = none, stage 4 = 21, stage 5 = 34. `STAGE03.FBC`
  still has five slots: slot 3 is empty (pointer 0, which `0x15E640` skips) and `Door.fbc` stays at index 4.
  Boss room files have only MapModel [H]. Stage 2's `Path.fbc` is byte-identical to stage 1's [H].
- `.spl` layout as seen in the files [H]: 12-byte chunk header, 32 bytes of name (all zero), `u32` point
  count, `u32` type (2 = closed loop in every file), then `count` points of three floats. Every point has
  y = 1.0. Point counts range from 4 to 34; 0000.spl of stage 0 is a 6-point back-and-forth line at
  z = -906.76 from x = -1997.6 to -1277.6.
- Loader `0x15E640`: for each entry it reads the chunk (`0x151B60`) and calls `0x1485C0(0, record, spline)`,
  which fills the 0x18-byte record [H]:

  | Offset | Meaning |
  |---|---|
  | `0x00` | spline object |
  | `0x04` | speed in units per frame (0 at load; the enemy stores its own speed here) |
  | `0x08` | float position along the path, 0..1 |
  | `0x0C` | float step per control point: `1 / n` for a closed spline, `1 / (n - 1)` for an open one (`n` from `0x1CF298`, the spline's control point count) |
  | `0x10` | length of the first segment (point 1 - point 0) |
  | `0x14` | length of the closing segment (point 0 - last point) |

  It then writes every control point back through `0x1CF3F8` (the function with the "control point out of
  range" message), which rebuilds the spline [M].
- `0x148450(dt, outPos, record)` advances a record and returns the new position [H]:
  `t += dt * step / (segmentLength / speed)`, using the first segment's length for every segment except the
  last one of a closed path, which uses the closing length (so segments are assumed to be equally long). When
  `t > 1` it wraps to 0 and the function returns true. The position comes from `0x1CE1C0(t, spline, 10, out, 0)`
  [M: RenderWare's spline position function].
- Readers of stage work word 6 (`*0x3E0168 + 0x18`), all of them [H]: `Enemy00_slime0_proc` (0x1863D0),
  `Enemy09_human0_proc` (0x1835C0), `Enemy38_SpitterA_proc` (0x17F6B0), `Enemy44_hdAsTwistAProc` (0x189E80).
  Each of these is one task that owns a whole group of walkers: it loops over a fixed count of 57 / 64 / 21 / 34
  (exactly the path counts of stages 0 / 1 / 4 / 5), creates one enemy per path, copies the enemy's speed
  (`node + 0x84` = E `+0x70`) into the record's `+4`, and places the enemy at the path's first control point.
  While an enemy is in its walk state it calls `0x148450` every frame and steers to the returned point
  (`0x18EDC0`) [H for the calls, M for "steers"].
- No function reads stage 2's paths (no reader with a count of 64 other than human0, and `0x3E0168` is not
  referenced by the Frog routines) [M]. Stage work word 5 (the count) is only written, never read [H].

### 2. Doors: no state test, but the collision follows the animated leaves

- `0x15DCE0` (line) and `0x15DE50` (sphere) loop over all `word 0xB` door slots and call
  `0x14A630(query, slot + 0x10, 1, 0)` on each. Neither reads the slot's type or state word, so no door is
  skipped by state [H].
- `0x14A630` in mode 1 walks the model object's atomic list (`object + 0x80`, zero ended) and calls `0x234850`
  on each atomic. `0x234850` takes the atomic's frame matrix (`0x268290(atomic + 4)`), inverts it
  (`0x25D520`), transforms the line or sphere into the atomic's local space, and tests the atomic's geometry
  triangles [H for the calls; M for reading them as RenderWare's frame LTM / collision calls].
- A door file (`Door.fbc/as_mapNN_d1.rp2`) is a clump with a 3-frame hierarchy with bone IDs, **two rigid
  atomics** (no skin data in the geometry) and one animation [H] (`rw_dump.py`). Rigid atomics can only move on
  screen through their frames, and the collision test uses those same frame matrices.
- Conclusion: an open door stops blocking because its two leaves have moved away with the animation, not
  because the code skips it [M]. A port must test players and shots against the door leaves at their current
  animated position; while a door is half open the leaves still block where they are.
- Map walls use mode 0 (`0x234C18` on the collision world `as_mapNNcoli`), doors mode 1 [H].

### 3. How enemies hit players

There is no single counterpart of `0x190CF0`. Six small helpers add a hit record to a player's list, and one
enemy does it inline. All loop over both players and require the active flag (`0x3DFE3C + 4n`) and hit points
> 0 [H]. The caller builds the 0x30-byte description; the helpers only choose the targets.

| Function | Parameters | Extra player test | Geometry test | Callers |
|---|---|---|---|---|
| `0x18F170` | (enemy node, desc) | P invulnerability timer <= 0 | runs only if the enemy's hit points (`node + 0x7C`) > 0; 3D distance between centers < `0.1 * player radius + 0.9 * enemy radius` (`node + 0x40`) | 25: the body-contact test of nearly every regular enemy and boss |
| `0x18F020` | (float radius, pos, desc) | timer <= 0 | distance from `pos` < `0.5 * player radius + radius` | 11: enemy shots and flames (slime2 ball, Frog Eye, TwistBullet, Boss03 spark bomb, Boss04 flames, Boss05 vomit, Boss06 flame, ...) |
| `0x18EF00` | (float radius, a, b, desc) | timer <= 0 | segment a-b against a sphere at the player of radius `0.3 * player radius + radius` (`0x1459D0`) | 4: Boss03 wide laser and SMG, Boss03, Boss04 |
| `0x18EC70` | (enemy node, params) | none | cone: distance <= `params[0]` and dot(horizontal unit vector to the player, enemy forward `node + 0x34`) > `params[1]`; the description is `params + 2` | 4: slime1, human1, Crow, TwistC |
| `0x18D350` | (float radius, pos, desc) | P flag `0x200` clear (timer not tested) | distance < `radius` (player radius not added) | boss00 only |
| `0x18D480` | (a, b, desc) | P flag `0x200` clear | segment a-b against the player's sphere (full radius) | boss01_2 only |
| inline in `0x177210` (Boss05Zako) | - | nearest player from `0x191080` | distance < enemy radius | - |

- `0x18F170`, `0x18F020` and `0x18EF00` return 1 when at least one player was hit; shots use that to end
  themselves [H].
- `0x191080(pos)` is the enemies' "nearest player": active, flag `0x4000` (frozen) clear, hit points > 0;
  returns P or 0 [H]. (The players' own `0x193B30` is a different function.)
- Example of a description: slime0 keeps it at its per-enemy block `+0x68`, with word 1 (damage) = 10.0, and
  passes it to `0x18F170` every frame while alive [H] (0x1863D0).
- Player side (unchanged from the first pass, re-read): `0x1968F0` looks only at the **first** record of the
  list, requires the E timer <= 0, subtracts the record's damage (`+0x10`) as is, and the whole list is freed
  at the end of `0x195CB0`. So at most one hit counts per frame, and there is no damage scaling on the player
  side [H].
- Seen on the way, enemy side (`0x18DEC0`, 23 callers; variants `0x18DA30`, `0x18DCC0`) [H]: damage taken =
  `damage - damage / 100 * (node + 0x90)` (a resistance in percent); node flag `0x8` = takes no damage; each
  enemy keeps a per-player timer (hit block `+0x34 + 4 * player`) loaded from the record's `+0x14`, and
  ignores that player's hits while it runs; hits from a player who is dead with fewer than 2 lives are
  dropped; a kill adds the enemy's score (`node + 0x94`) through `0x1937F0`.

### 4. Statistics words 0-4: kill count and hit combo

Statistics block at `P + 0x3B4` [H]:

| Word | P offset | Meaning |
|---|---|---|
| 0 | `0x3B4` | enemies killed; +1 in `0x18DEC0` / `0x18DA30` when the enemy's hit points reach 0 |
| 1 | `0x3B8` | hit combo: +1 for every shot of this player that an enemy accepts (`0x18D730(P, 1)`) |
| 2 | `0x3BC` | highest combo reached |
| 3 | `0x3C0` | float, combo time left in frames |
| 4 | `0x3C4` | float, highest value the combo time has had since the combo started |

- Timer: each accepted hit adds `(60 / rate) * 5` frames (`0x18DEC0`, `0x18DCC0`) or `(60 / rate) * 30`
  (`0x18DA30`); a kill in `0x18DEC0` adds another 30; the cap is `(60 / rate) * 180` [H].
- `0x195CB0` counts the timer down by dt every frame; at <= 0 the combo is stored into word 2 if larger, and
  words 1, 3 and 4 are cleared. The same reset happens when the player is hurt, respawns, is hidden
  (`0x1946F0`) or leaves through the exit (`0x1948C0`) [H].
- Score, `0x18D730` [H]: after adding to the combo, with `c` = combo:
  - `c < 100`: only when `c` is a multiple of 5: `q = c / 5`, `tens = q / 10`,
    points = `100 * 10^tens * (tens + q % 10)`. That is 100, 200, ... 900 for c = 5..45, then 1,000 at 50,
    2,000 at 55, ... 10,000 at 95.
  - `c >= 100`: 20,000 at every multiple of 10, plus 100,000 at every multiple of 100, plus 1,000,000 at
    every multiple of 1,000.
  The points go through `0x1937F0` (score and stage score).
- Readers: the in-game UI copies word 1 and word 4 per player every frame (`0x1A91E0`, widget fields `+0xB0`,
  `+0xB4`) [H; that this is the combo counter and its gauge is M]. The result screen (`0x1AF1D0`) shows kills
  and the highest combo and computes: kills * 100, highest combo * 100, prisoners * 200 (+30,000 with 16 or
  more), and a time bonus of 300 per whole second of `0x3A6370[difficulty] * 60 - elapsed frames` [H]. How the
  total is added to the score was not followed.

### 5. Type-100 points are map terminals; UI request 6 opens the stage map

- `0x1B7180(6)` looks up the child widget with id `0x1E` of the in-game UI root; if the root is in state 2
  and that child is idle (state byte `+0x58` = 0), it starts the child (`0x155940(child, 1)`, `0x1558E0`) [H].
- Widget `0x1E` (definition 30 in table `0x2D99B0`, descriptor `0x2DDF00`, state functions `0x1ABA00` init,
  `0x1AB880` open, `0x1AB330` run, `0x1AB720` close) is the stage map [H for what the code does]:
  - init loads a per-stage picture (`0x156340(stage + 0x12)`) and sets the scale to 1.5;
  - open sets the display time to 240 frames;
  - run counts the time down by dt and closes at 0. While open it places two player markers (players that are
    active or have left through the exit) and up to 16 prisoner markers: one for every item slot whose type is
    9-14 and whose flags word is 0 (not rescued yet); rescued ones are hidden.
  - marker position = `mapSize * (world - origin) / worldSize + mapOffset + 40` on each axis, world x and z,
    from table `0x2DDE40` (0x20 bytes per stage: origin x, origin z, world width, world depth, map offset x,
    map offset y, map width, map height):

    | Stage | origin x, z | world w, d | offset x, y | map w, h |
    |---|---|---|---|---|
    | 0 | 0, -500 | 3600, 3600 | 0, 1 | 39, 38 |
    | 1 | 0, 0 | 3600, 3700 | 0, 0 | 39, 39 |
    | 2 | 0, 50 | 4500, 4500 | 0, 0 | 38, 38 |
    | 3 | 0, 0 | 3500, 3400 | 0, 1 | 39, 37 |
    | 4 | 0, 0 | 3600, 3700 | 0, 1 | 38, 37 |
    | 5 | 100, 0 | 3600, 3700 | 0, 0 | 39, 38 |

    There is no entry for stage 6 [H].
- So a type-100 placement record is a map terminal: standing within radius + 64 of it shows the stage map
  with the remaining prisoners for 240 frames, and it reopens as long as a player stays there [H for the
  mechanics, M for the name]. Marker `i` belongs to item slot `i`, so the map relies on the prisoners being
  the first records of the placement table [M, tables not checked for this].
- Other requests of `0x1B7180` [H]: 1 = `0x1AE0B0(60.0, 1, 0, 1)`, which starts the widget with id `0x25`
  (sent by the player task `0x194EE0` when its stage start intro animation ends; what it shows was not
  read), 2 / 3 = set
  / clear UI flag bit 0 (stage timer running), 4 = show the root widget and clear UI flag `0x100`, 5 = close
  the root widget and set `0x100`.

### 6. Fire angle and the latched camera yaw

What `0x196D40` and `0x1976B0` do each frame [H]:

1. `raw` = fire stick angle, or, when Circle or Cross is held, the facing yaw `P + 0x40C` as it was left by
   the previous frame (an absolute world angle), with magnitude 1.
2. If there is no fire input, or `raw` differs from the previous frame's `raw` (`P + 0x20`), the latch
   `P + 0x10` is reloaded with the camera yaw (`camera + 0x38`).
3. Fire angle `P + 0x18` = `raw + latch`.
4. In `0x195CB0`, when firing without Cross, facing = fire angle.

So with a button the code does add the camera yaw to an angle that already is a world angle. With a camera yaw
of Y it would fire Y degrees off the facing (Cross), or turn the player by Y every frame (Circle, because the
new facing changes `raw`, which reloads the latch). It has no effect in the game as shipped: the camera yaw is
always 0. The camera's rotation starts at (300, 0, 0), its only other goal is a trigger zone's
`extra[1..3]`, and every id-1 zone in the tables has (325, 0, 0) [H] (0x18C1D0, tables `0x2E4B40[0..5]`).
The same holds for the move angle: "camera relative" movement is plain world-axis movement. A port can drop
the latch, or keep it only for the sticks.

### 7. 0x2A14C0 = end step of a real-time demo script

- It has no direct caller. Its address appears in 14 data tables (`0x3CA774`, `0x3CADB4`, ...), always in a
  0x20-byte script record of the form `{ 2, 0, 0, 0x2A18F0, 0x2A1720, 0x2A14C0, 0, 0 }` (start, run, end
  functions of one step) [H]. Its parameter's `+0xC` is the hdAsRDemoProc work, whose `+0x1470` is the demo
  number set by `0x15BBC0(n)`: 1 = stage intro, 2 = boss intro, 3 = boss defeated [H] (0x143C60, 0x144A90).
- What it does [H]: start a 30-frame fade (`0x1435D0`). For demo 2: set `enemy work + 0x6C94 = 1`
  (`0x18D140`; the bosses wait for this flag, and it makes the boss a camera subject), hide the demo's own
  model, call `0x1947D0` for both players (active again, flag `0x20000` cleared), hide both players
  (`0x1946F0`), reset the game camera (`0x18BEE0`) and start a fade on sound slot 1 (`0x15D000`). For any other
  demo: set camera flag `0x20`. Then it waits for the fade task to reach state 6, and for demo 2 also for the
  sound slot, and sets the fade state to 3.
- The players are shown again by `0x144A90` after the fade in, as the first pass says [H].

## Camera

hdAsCameraProc (0x18C1D0) keeps its work on its stack and publishes it in `0x3E0164`. It waits until the
player-control work exists, and does nothing while game flag `0x1`, `0x8` or `0x400` (time over) is set [H].

### Work area

| Offset | Meaning | Start value |
|---|---|---|
| `0x00` | flags, see below | 0 |
| `0x04` | distance from target to eye | 1750 |
| `0x08`, `0x0C` | minimum, maximum distance | 1500, 2500 |
| `0x10` | unit vector from the target to the eye | - |
| `0x1C` | the same with y = 0, normalized | - |
| `0x28` | eye position | - |
| `0x34` | rotation in degrees: pitch, yaw (`0x38`, the value the players read), roll | 300, 0, 0 (`0x3A26D0`) |
| `0x40` | target (look-at point) | 0, 0, 0 |
| `0x4C`, `0x50`, `0x54` | smoothing factors: target, rotation, distance | 0.2, 0.02, 0.1 |
| `0xA0` | camera object `0x3D9F70` (viewport at `+0x18`) | - |

All [H] (0x18BEE0, 0x18C060). `0x18BE90`, called by `0x144A90` when the boss fight is set up, changes the
limits to 1800 / 5000 and the factors to 1.0, 1.0, 0.4 [H].

Flags [H unless noted]: `0x10` the boss is a subject this frame; `0x20` hold at the reset pose (set by
`0x2A14C0`, never cleared by the camera task); `0x100` inside a zone; `0x1000` zone override, no distance
clamp; `0x2000` leaving a zone; `0x4000` no writer found; `0x8000` restore the default factors 0.2 / 0.02 /
0.1; `0x80000000` terminate (`0x18BFF0`).

### Each frame

1. **Subjects.** Count = active players, plus 1 if `enemy work + 0x6C94` is set; the boss's point is
   `enemy work + 0x6CA4` (each boss routine writes its position there) [H].
2. **One subject** [H]: goal = that player's x and z with **y = the player's radius (135)**; with no player,
   the boss point; with neither, the old target. A timer counts up by dt; once it is over 300 frames the
   distance error is `1750 - distance`, before that 0.
3. **Two or more subjects** [H]: each subject is projected to the screen (`0x1463C0`) and tested against the
   screen shrunk by 128 pixels left/right and 96 top/bottom (`0x148A20(-128, -96, ...)`). The goal is the
   point where the ray through the **average screen position** (unprojected at depth 100,000 by `0x146330`)
   meets the plane y = 0 (`0x145720`). Distance error = the sum of how far (in pixels) each subject is outside
   that box, so the camera pulls back when someone nears the edge. While all are inside, the timer runs; over
   90 frames the error is -20 (slow zoom in). If any is outside, the timer restarts. With flag `0x2000` the
   error is `minimum + 100 - distance`.
4. **Zone.** `0x15D9B0(1)`: if a trigger box with id 1 matches (mode 3: all active players inside), flags
   `0x1100` are set, the distance error becomes `extra[0] - distance` and the rotation goal `extra[1..3]`
   (1500 and pitch 325 in every such record). Otherwise: if `0x100` was set, clear `0x100 | 0x1000` and set
   `0x2000`; and, unless the boss is a subject, the rotation goal is the default (300, 0, 0) [H].
5. **Easing**, per frame and not scaled by dt [H]: `target += (goal - target) * 0.2`;
   `rotation += (rotation goal - rotation) * 0.02`; `distance += error * 0.1`.
6. **Clamp** [H]: skipped while `0x1000` is set. With neither `0x2000` nor `0x4000`: clamp the distance to
   minimum..maximum. With one of them: once the distance is strictly inside the limits, clear both (and set
   `0x8000` if `0x4000` was set).
7. `0x18C060`: wrap the three angles to 0..360; direction = (0, 0, 1) rotated by yaw about the y axis and by
   pitch about the x axis; `eye = target + direction * distance`. Then `0x1496E0(camera, eye, target)` and
   `0x1496C0(roll, camera)` [H]. With pitch 300 and yaw 0 the eye is above the target and on its +z side,
   looking toward -z (the players' angle 0) [M: the sign is taken from the only sensible result; about 1516 up
   and 875 back at distance 1750, about 860 up and 1229 back in a zone at pitch 325 and distance 1500].
8. With flag `0x20`: distance 2500, target, eye and direction zeroed, rotation = default, every frame [H].

The camera does not use the average position in the player-control work (`W + 4`); that point is only used
for the 750-unit leash [H].

### Id-1 zones in the tables

Only stages 0 and 3 have them [H] (`0x2E4B40[stage]`, 48-byte records; y range -100..1000 in all):

| Stage | x range | z range | extra |
|---|---|---|---|
| 0 | -450..450 | -2550..-1480 | 1500, 325, 0, 0 |
| 0 | -3500..-2900 | -2550..-1480 | 1500, 325, 0, 0 |
| 0 | 2900..3500 | -2550..-1480 | 1500, 325, 0, 0 |
| 3 | -270..270 | -1440..1617 | 1500, 325, 0, 0 |

So `extra` = { distance, pitch, yaw, roll } [H], and inside such a box the camera moves in to 1500 and tilts
from 300 to 325 degrees. The exit records (ids 4 and 5) of stage 3 also carry 1500, 325, which nothing reads.

## Spot check of the first pass

| # | Claim in the first pass | Result |
|---|---|---|
| 1 | Time limits `0x3A6370` = 240, 180, 150, 180 s; time = value * 60 (0x1B8280) | confirmed |
| 2 | Boss room bonus `0x3A6380` = 60, 45, 30, 45 s, when flag `0x4000` and stage < 6 (0x1B7FC0) | confirmed |
| 3 | Quota `0x3A6390` = 10, 10, 12, 16 (0x1A7FE0); flag `0x40` when both counts together reach it (0x15FE10) | confirmed |
| 4 | Start points, stages 0-6 and boss rooms 0-6 (0x193E10) | confirmed, all 14 |
| 5 | Player 1 starts 135 units to +x (0x193C70) | confirmed |
| 6 | Walk 3.0 / run 7.0 per frame, walk below magnitude 0.5; D-pad magnitude 3.0, angles 0 / 90 / 180 / 270 (0x196D40, 0x1977D0) | confirmed |
| 7 | Stick dead zone 55 (0x1977D0, 0x1976B0) | confirmed |
| 8 | Leash 750 from the average position, off while flag `0x1000` (0x195CB0) | confirmed |
| 9 | Radius 135.0 (0x197D00) | confirmed |
| 10 | Pickup distance radius + 64, x and z only; on-screen margin 64 (0x15F630) | confirmed |
| 11 | Door distance radius + 150, x and z only, sound 0x43 (0x15F1E0) | confirmed; a detail: a door only reacts while `0x193B30` finds a player, so with nobody in play an open door stays open |
| 12 | Bonus table `0x2D3D00` = 10000, 5000, 5000, 3000 x4, 1000 x2, 500 x4, 100 x3; index stepped backward with wrap, `(seconds % 10) + prisoners rescued` times; extra life rule; 500 points (0x15FE10) | confirmed |
| 13 | Hit points 100 / 85 / 70 / 1 and damage multiplier 1.2 / 1.0 / 0.8 / 1.0 by difficulty (0x198620) | confirmed |
| 14 | Invulnerability 120 frames after a hit, respawn and join (0x195CB0, 0x194EE0, 0x193FE0) | confirmed |
| 15 | Respawn after a fall: last good position, input locked 60 frames (0x194EE0) | confirmed |
| 16 | Fall: vertical speed starts at 0.8, gravity 5.0 per frame | confirmed (0.8 in 0x195CB0, the 5.0 is in 0x195980) |
| 17 | Prisoner score: chain * 100 up to 10, then `(chain % 10 + 1) * 1000` (0x15FE10) | confirmed |
| 18 | Prisoner type 11 adds 30 seconds; type 13 weapon 6 for 15 s; type 14 shield 15 s | confirmed, with a detail: the code adds `frame rate * 30` (or 15), which is 30 s only at 60 frames per second; type 13 adds to the time left, type 14 sets it |
| 19 | Items 0-7 give 200 points, sounds `0x16 + type` (0x15FE10) | confirmed |
| 20 | Table `0x2D7190` = 2000 x5, 3000, 2000 | confirmed |
| 21 | Continue: score = score % 10 + 1, at most 9 (0x198740) | confirmed |
| 22 | Hurt / death voice from `0x2D71B0`: character * 2 / character * 2 + 1 (0x1968F0) | confirmed |
| 23 | Trigger modes 1-8 (0x15D9B0) | confirmed; triggers are also ignored while flag `0x1000` (boss fight) is set, not only `0x8000` and `0x100000` |
| 24 | Stage file group order and work words (0x15E640) | confirmed |

Statements of the first pass that are wrong or need a change:

1. "The camera follows this point" (the average position in the player-control work) [M]: wrong. The camera
   builds its own target (one subject: that player; several: the ground point under their average screen
   position, with the boss included in boss rooms). The average is used only for the leash.
2. Camera work `+0x10` "view direction": it is the unit vector from the target to the eye, the opposite of
   the view direction (0x18C060).
3. Group 3 "lights or animated textures" [L]: wrong, it is the enemy path splines.
4. Statistics words 1-4 "a running counter, its maximum, and its timer" [L]: right in kind; the exact layout
   is in section 4, and word 0 (not listed there) is the kill count.
5. "Circle or Cross fires along the current facing": true only because the camera yaw is always 0 (section 6).
   Likewise "the angle is relative to the camera" has no visible effect.
6. Type 100 "that this is a map terminal is a guess" [L]: confirmed.
7. "The function enemies use to hit players was not followed": there are six, see section 3.

No [H] number checked was found wrong.

## Still not determined

- What the UI widget `0x25` started by request 1 shows.
- Whether door frames really are updated by the animation each frame (`0x14CC00`) was inferred from the file
  structure, not traced through the animation code.
- Who sets camera flag `0x4000`, and which demos besides the boss intro use the script step with `0x2A14C0`.
- The viewport size used by the camera's screen test (the 128 / 96 pixel margins are relative to it).
- The sign convention of the rotation helper `0x25DE30` (the eye position in camera step 7 is [M]).
- How the result screen's bonus total is added to the score, and the rank table at `0x2DF59C`.
- The meaning of description word 2 beyond "per-player hit timer for the enemy", and of words 0 and 11.
- Each enemy's own damage numbers (only slime0's contact damage of 10 was read).

## Proposed names

```
001485c0	hdAsPathInit	(user, record, spline) fill a 0x18-byte path record of stage group 3
00148450	hdAsPathAdvance	(dt, out pos, record) move along the path at record speed; true on wrap
001cf298	SplineGetNumCtrlPoints	(spline)
001cf3f8	SplineSetCtrlPoint	(spline, index, point) "control point out of range"
001ce1c0	SplineFindPosition	(t, spline, 10, out pos, 0)
0014a630	CollQueryTest	(query, world or model object, mode 0 world/1 object atomics, clear)
0014a7f0	CollQuerySetType	(query, type 1 line/3 sphere)
0014a6f0	CollQuerySetShape	(query, shape)
00234850	AtomicCollisionTest	(atomic, shape, callback, query) uses the atomic's frame matrix
0018f170	hdAsEnemyBodyHitPlayers	(enemy node, desc) contact: 0.1 * player radius + 0.9 * enemy radius
0018f020	hdAsPlayersHitBySphere	(radius, pos, desc) 0.5 * player radius + radius
0018ef00	hdAsPlayersHitByLine	(radius, a, b, desc) 0.3 * player radius + radius
0018ec70	hdAsPlayersHitByCone	(enemy node, params: range, min cosine, desc)
0018d350	hdAsPlayersHitBySphereNoTimer	(radius, pos, desc) boss00
0018d480	hdAsPlayersHitByLineNoTimer	(a, b, desc) boss01_2
00191080	hdAsEnemyNearestPlayer	(pos) active, not frozen, alive; returns P or 0
0018dec0	hdAsEnemyTakeHits	(enemy node, hit block) apply pending hit records; 1 when killed
0018da30	hdAsEnemyTakeHitsPart	(node, hp owner, hit block) variant, combo time +30 per hit
0018dcc0	hdAsEnemySumHits	(node, hit block) variant, returns the damage sum
0018d730	hdAsPlayerComboAdd	(P, n) hit combo and its score
001459d0	SegmentHitsSphere	(radius, a, b, center)
00261910	Vec3Length	(v)
00261940	Vec2Length	(v)
0018bee0	hdAsCameraReset	distance 1750, limits 1500/2500, rotation (300,0,0), factors 0.2/0.02/0.1
0018be90	hdAsCameraSetBossLimits	limits 1800/5000, factors 1.0/1.0/0.4
0018bff0	hdAsCameraEnd	set terminate and wait
0018c060	hdAsCameraUpdateEye	wrap angles, eye = target + direction * distance
0018cc90	hdAsCameraWorkInit	clear flags, reset, attach camera object 0x3D9F70
0018d140	hdAsEnemySetBossDemoDone	enemy work +0x6C94 = 1
001463c0	WorldToScreen	(out, pos, matrix, viewport)
00146330	ScreenToWorld	(depth, out, screen pos, matrix, viewport)
00148a20	ScreenInsideMargin	(margin x, margin y, screen pos, viewport, out overshoot)
00145720	RayHitPlaneY	(height, out, from, to)
0015bbc0	hdAsRDemoStart	(n) 1 stage intro, 2 boss intro, 3 boss defeated; waits until it runs
002a14c0	hdAsRDemoStepEnd	script step end: fade; after the boss intro re-enter players, reset camera
002a18f0	hdAsRDemoStepStart	script step start (same table records)
002a1720	hdAsRDemoStepRun	script step run (same table records)
0015d000	hdAsSoundFade	(rate, slot, from, to)
00155810	UiFindChild	(widget, id)
001aba00	hdAsUiMapInit	stage map widget 0x1E: load picture stage + 0x12
001ab880	hdAsUiMapOpen	open, display time 240 frames
001ab330	hdAsUiMapRun	player and prisoner markers from table 0x2DDE40
001ab720	hdAsUiMapClose	close
001a91e0	hdAsUiStatusUpdate	copies lives, hit points, score, combo per player into the UI
001af1d0	hdAsUiResultInit	result screen: time, prisoner, kill and combo bonuses
```

---

Part of the [MiSTer Boomer Shooter Collection](../../../README.md).

This project was developed with the assistance of AI.
