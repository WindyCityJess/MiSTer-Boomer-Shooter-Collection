# Alien Syndrome (PS2) visual effects

How the effect system of `AS.ELF` (SLUS-21009) works and what the effects a player sees all the time do,
read from the exported listing (`data/ghidra/annotated`) and, where Ghidra dropped call arguments, from the
raw MIPS code. Background that is not repeated here: [GAME_LOGIC.md](GAME_LOGIC.md),
[logic_weapons.md](logic_weapons.md), [logic_enemies_stage0.md](logic_enemies_stage0.md), the boss documents
`logic_boss00.md` .. `logic_boss06.md` and [logic_demos.md](logic_demos.md) (they list the parameters each
boss passes to the effect kinds described here).

Marks: **[H]** read directly in the listing, **[M]** read but partly interpreted, **[L]** inferred. The
address after a claim is the function it was read from. Nothing here was checked against the running game.
All rates are per 1/60 s frame. `dt` is `(60 / *0x3DA098) * *0x3DA0A0` (frame-rate factor times the time
scale; 1.0 in normal play). `rnd` is a new random number in 0..1 (`Rand() % 1000 * 0.001`), `rnd11` one in
-1..1 (`Rand() % 2000 - 1000` times 0.001). `a..b` in a table means `a + (b - a) * rnd`.

## 1. The effect system

### 1.1 Textures

`hdAsResource` (0x153180) loads `tex\TexAll.fbc` and reads its two texture dictionaries with `0x1527B0`,
which walks the dictionary's texture list (`0x26EFE0`) and stores each texture pointer in turn (callback
`0x1529F0`): the first dictionary (`Tex.txd`) into the slots from `0x3DFE60`, the second (`TexAnm.txd`) into
the slots from `0x3DFF64` [H]. The list is walked from its head and RenderWare puts every texture it reads at
the head, so the slots are in the **reverse of the file order** [M]. This fits every use found: the two
slots at `0x3DFE8C` are the pair chosen at random for flesh chunks, `0x3DFE80` is the floor splat, `0x3DFE70`
is used only by muzzle flash quads, `0x3DFE60` by the shot quads.

| Slot | Index | Texture | Size | What it is | Main users |
|---|---|---|---|---|---|
| `0x3DFE60` | 0 | `shot00` | 64x128 | white vertical capsule with a soft edge (alpha) | shot quads of weapons 0, 1, 6; wall spark streaks; `VFXND_Flash3D` rays; boss beams |
| `0x3DFE64` | 1 | `sphere00` | 64x64 | soft round glow | player hit burst, laser muzzle burst, grenade body, enemy bullets, status effects |
| `0x3DFE68` | 2 | `sphere01` | 64x64 | ball with a hard core | missile body and its end burst, boss03 balls |
| `0x3DFE6C` | 3 | `smoke00` | 64x64 | white smoke puff, alpha up to 146 | smoke: grenade trail and throw puff, missile launch puff, dust bursts |
| `0x3DFE70` | 4 | `muzzle00` | 32x64 | flame tongue | muzzle flash quads of weapons 0 and 6 |
| `0x3DFE74` | 5 | `wave00` | 128x32 | arc | weapon 3 shot quad; boss04 ribbon |
| `0x3DFE78` | 6 | `flame00` | 32x8 | white strip with soft ends | weapon 4 stream, missile trail ribbon, `VFXND_Explode` rings |
| `0x3DFE7C` | 7 | `thunder00` | 32x8 | lightning strip | laser muzzle ring |
| `0x3DFE80` | 8 | `blood00` | 64x64 | gray splat (colored by the vertex color) | hit and death blood, floor decals, fire sprites |
| `0x3DFE84` | 9 | `blood01` | 64x64 | gray drops | enemy bursts, boss blobs |
| `0x3DFE88` | 10 | `nowroading` | 512x64 | the loading text | not an effect |
| `0x3DFE8C` | 11 | `mince00` | 32x32 | flesh chunk | `VFXND_Mince` (one of 11 / 12 at random) |
| `0x3DFE90` | 12 | `mince01` | 32x32 | flesh chunk | `VFXND_Mince` |
| `0x3DFF64 + 4 * i` | 0..15 | `exp0_00` .. `exp0_15` | 64x64 | explosion frames | `VFXND_TexAnim`; `0x3DFF6C` (`exp0_02`) is the weapon 4 puff sprite |

All textures are white or gray with alpha; the color always comes from the vertex color.

### 1.2 Creating an effect

- `VfxCreate(kind, flags)` (0x147A40) [H]: takes the record `table[kind]` of the current effect table
  (`0x3DA788[*0x3DA7A8]`, set with `VfxSetTable` 0x147850; the only table is `0x2D3230`), allocates a 0xF0
  byte block, clears it (`0x147750`), starts a task with `TaskCreate(record.proc, 0x7FFF, 0x8000,
  record.stack, record.name)`, links the block into the list at `0x3DA780` and returns the **work area**
  (block + 0x10). The caller fills the work area in the same frame; the task reads it when it first runs.
- Record layout (0x30 bytes) [H]: `+0x00` routine, `+0x04` name (32 bytes), `+0x24` a size word (0x400 to
  0x8000) passed as the task argument.
- `VfxIsAlive(work)` (0x1478D0) returns nonzero while the effect's task exists [H].
- Work area, common fields [H] (every routine reads them the same way):

| Offset | Meaning |
|---|---|
| `+0x00` | pointer back to the block |
| `+0x04` | control word: the `flags` argument. Every routine ends at once when `(w & 0x10001) == 1` and stands still (still drawn) while `(w & 0x20002) == 2`. So bit 0 = stop, bit 1 = pause, and the caller's `0x10000` / `0x20000` make the effect ignore them [H]. Effects owned by an enemy or a shot are created with `0x10000` and are ended by their owner through `+0x10` |
| `+0x10 .. +0x2C` | integers and pointers: textures, blend mode, counts, a position pointer to follow, and for the long-lived kinds a state word at `+0x10` (0 run, 1 stop emitting and end when empty, 2 end now) |
| `+0x4C` | optional pointer to a dt value (kinds 8, 9, 0x1B); 0 = the global dt |
| `+0x50 .. +0x8C` | float parameters (meaning per kind) |
| `+0x90` | position (3 floats) |
| `+0x9C` | direction or velocity (3 floats) |
| `+0xC0` | color A: r, g, b, a as floats 0..255 |
| `+0xD0` | color B |

### 1.3 The kind table `0x2D3230`

31 records, kinds 0..0x1E [H] (dumped with `build-tools/elf_table.py`).

| Kind | Name | Routine | Size word | What it draws (details in the sections named) |
|---|---|---|---|---|
| 0 | `VFXND_Spark` | 0x140430 | 0x1000 | burst of camera-facing streak quads (2.1) |
| 1 | `VFXND_SparkLine` | 0x13FB70 | 0x1000 | the same as lines, with gravity and a floor [M] |
| 2 | `VFXND_Fragment` | 0x13EC70 | 0x1000 | burst of tumbling triangles (debris) [M] |
| 3 | `VFXND_ScatterSprite` | 0x13E280 | 0x1000 | burst of sprites (1.5) |
| 4 | `VFXND_TexAnim` | 0x13DBB0 | 0x400 | sprites playing a texture sequence (2.6) |
| 5 | `VFXND_Flash3D` | 0x13D290 | 0x1000 | star of rays from a point (3) |
| 6 | `VFXND_Ring` | 0x13CC30 | 0x400 | flat expanding ring (3) |
| 7 | `VFXND_Ring2` | 0x13C3E0 | 0x400 | expanding band (cylinder wall) (3) |
| 8 | `VFXND_TraceVEC3` | 0x13B460 | 0 | ribbon following a point (3) |
| 9 | `VFXND_DischargeSprite` | 0x13AC30 | 0x1000 | stream of sprites from a moving point (3) |
| 10 | `VFXND_Bomb` | 0x12B600 | 0x8000 | the option attack (logic_weapons.md) |
| 11 | `VFXND_FireLine` | 0x138A90 | 0x1000 | rising flame lines (2.1, weapon 4 hit) |
| 12 | `VFXND_Blood00` | 0x1383D0 | 0x1000 | jet of sprites that leaves floor decals (2.1) |
| 13 | `VFXND_DamageFlame` | 0x137B40 | 0x1000 | fire sprites on a burning enemy (2.1) |
| 14 | `VFXND_Death00` | 0x136B30 | 0xC00 | blood fountain: squirts and drops (2.2) |
| 15 | `VFXND_Death01` | 0x135F00 | 0x1000 | blood trails from a body (2.2) |
| 16 | `VFXND_EnmBullet_Parabola` | 0x134FC0 | 0x400 | lobbed shell (3) |
| 17 | `VFXND_EnmBullet_Straight` | 0x134080 | 0x1000 | straight enemy shot (3) |
| 18 | `VFXND_EquipeWeapon` | 0x131830 | 0x1000 | weapon change (2.5) |
| 19 | `VFXND_Forward` | 0x133240 | 0x1000 | prisoner rescue (2.5) |
| 20 | `VFXND_Cure` | 0x1305E0 | 0x1800 | healing item (2.5) |
| 21 | `VFXND_SergeantMode` | 0x12FB60 | 0x1800 | weapon 6 timer aura (2.5) |
| 22 | `VFXND_Blade` | 0x139460 | 0x1800 | boss04 swipe trail |
| 23 | `VFXND_TimeBomb` | 0x12ADB0 | 0x400 | the time-out blast (3) |
| 24 | `VFXND_Explode` | 0x129DF0 | 0x400 | big composite explosion (3) |
| 25 | `VFXND_InvMode` | 0x12E950 | 0x2000 | invincibility ribbons (2.5) |
| 26 | `VFXND_PlayerAura` | 0x132A30 | 0x1000 | glow sprites on a player, child of kinds 20, 21, 25 |
| 27 | `VFXND_Charge` | 0x13A570 | 0x1000 | streaks drawn into a point (3) |
| 28 | `VFXND_Boss06Death` | 0x129380 | 0x1000 | boss death sequence (3) |
| 29 | `VFXND_Mince` | 0x1284C0 | 0xC00 | flesh chunks with blood trails (2.2) |
| 30 | `VFXND_Slaver` | 0x127860 | 0xC00 | boss05 drool strand |

Wrapper functions that fill the work area:

| Address | Proposed name | Arguments (float registers first, then integers, then stack) |
|---|---|---|
| 0x142990 | `VfxScatterBurst` | f: size min, size max, growth min, growth max, speed min, speed max, minimum speed, slow-down; i: texture index, blend, count, position*, direction*, color*; stack: rotation speed, spread, start spread, gravity, floor y, life min, life max, scale. The scale multiplies the sizes, growths, speeds, slow-down and start spread [H] |
| 0x142B60 | `VfxRingBurst` | f: radius from, radius to, width from, width to (all times f8 = scale), radius rate, width rate, life; i: texture index (negative = none), blend, segments, position*, axis*, color A*, color B* [H] |
| 0x142D30 | `VfxWallSparks` | f: length min, max, half width min, max, speed min, max, spread, gravity; i: 1 = `VFXND_Spark` (0 = `VFXND_SparkLine`), texture index, blend, count, position*, direction*, color A*, color B*; stack: floor y, life min, life max, scale [H] |
| 0x142460 | `VfxBloodBurst` | (size, position*, shake): `VFXND_Blood00`, 32 sprites of `blood00`, additive (logic_boss04.md) |
| 0x1425D0 / 0x142710 | `VfxHoleFire` / `VfxDamageFlame` | kinds 0xB / 0xD with fixed colors (2.1) |
| 0x142030, 0x142130, 0x1421D0, 0x1422A0, 0x142360 | | kinds 0x13, 0x19, 0x15, 0x14, 0x12 (2.5) |
| 0x141FA0, 0x141FF0, 0x142400 | | kinds 0x18, 0x17, 0x1C (3) |

### 1.4 How things are drawn

Every effect fills one or more **quad buffers** made by `0x1513D0(type, flags, count, blend, camera)` and
hands them to the camera each frame with `0x1505E0`; the camera draws them in `0x1493D0` -> `0x1501E0` [H].

- Types [H] (0x1513D0, 0x151850): 0 = lines (2 vertices), 2 = triangles, 5 = points, 6 = **sprites**
  (4 vertices, 2 triangles, built by `0x150C50`), 7 = **free quads** (4 vertices set one by one with
  `0x1509E0` position, `0x150910` uv, `0x150700` color).
- Sprite (`0x150C50(rotation, buffer, index, position*, color*, (width, height))`) [H]: a camera-facing
  square: corners at +/- width / 2 and +/- height / 2 around the position, rotated by `rotation` degrees
  about the view axis, then turned by the camera's rotation. So **the size parameter is the full edge
  length in world units**, uv 0..1 over the whole texture, one color for all four corners.
- Streak quads (`0x141BA0(w0, w1, out, p0, p1)` and `QuadFromSegment` 0x1460C0) [H]: the four corners are
  `p0 +/- side * w0` and `p1 +/- side * w1` with `side = normalize(cross(normalize(p0 - camera position),
  normalize(p1 - p0)))`: a strip from p0 to p1 turned toward the camera. **w is the half width.**
- Colors are floats 0..255 per channel, cut to bytes; alpha 255 is full [H] (0x150700).
- Blend mode (4th argument of `0x1513D0`, set by `0x150070`) [H]: **0 = source alpha, 1 - source alpha
  (normal); 1 = source alpha, one (additive)**; 2 = (1 - destination color, 1 - source alpha) and 3 =
  (1 - destination color, 1 - destination alpha) are not used by the effects in this document.
- Flags [H] (0x1513D0, 0x1505E0, 0x1501E0): `0x1` = screen-space buffer (fades, blur); `0x2` = world space;
  `0x10` = drawn in the last pass; `0x20` = drawn before the world; `0x100` (set after creation) =
  two-sided, otherwise culling is on; `0x200` on sprite buffers = sorted by distance from the camera before
  drawing (`0x1516A0` compare); `0x1000` = the texture word is a raster, not a texture.
- Passes and depth [H for the render state calls, M for the names of the states]: pass 0 (flag `0x20`)
  before the world with depth test off and depth write off; then the world; pass 1 (the default, nearly
  all effects) with **depth test on and depth write on**; pass 2 (flag `0x10`) with depth test off and depth
  write off. Shading is Gouraud, vertex alpha on, texture addressing mode 3 unless the effect changes it
  (`VFXND_Death00` sets 1 to scroll its texture).
- There is no lighting on effect quads. The "flash" of a weapon is a real dynamic light (2.3).

### 1.5 `VFXND_ScatterSprite` (kind 3) in full [H] (0x13E280)

The workhorse; most bursts in the game are this routine with different numbers.

| Field | Meaning |
|---|---|
| `+0x10`, `+0x14`, `+0x18` | texture, blend mode, sprite count |
| `+0x50`, `+0x54` | size min, max |
| `+0x58`, `+0x5C` | size growth per frame min, max (negative shrinks; size is held at 0) |
| `+0x60`, `+0x64` | speed min, max |
| `+0x68` | speed loss per frame (**not** times dt) |
| `+0x6C` | lowest speed |
| `+0x70` | rotation speed range R: each sprite turns `R * rnd11` degrees per frame |
| `+0x74` | direction spread S |
| `+0x78` | gravity G |
| `+0x7C` | floor height (-10000 = none) |
| `+0x80` | start spread P |
| `+0x84`, `+0x88` | life min, max in frames |
| `+0x90`, `+0x9C` | center, base direction |
| `+0xC0` | color; its alpha is the start alpha |

Start, per sprite: `d = normalize(direction + S * (rnd11, rnd11, rnd11))`; `position = center + d * P *
(rnd, rnd, rnd)` (one random factor per axis); size, growth and speed drawn from their ranges; rotation
`360 * rnd`; alpha = color alpha; alpha step = `-alpha / life`. The buffer is a sorted sprite buffer
(`0x1513D0(6, 0x202, count, blend)`).

Each frame, per living sprite, in this order: draw with the old size (rgb = color A, alpha = its alpha);
`size += growth * dt`; if `y <= floor`: `y = floor`, `d.y *= -(0.25 + 0.25 * rnd)`, `d.x *= 0.5 + 0.25 *
rnd`, `d.z *= 0.5 + 0.25 * rnd`; `position += d * speed * dt`; `d.y -= G * dt`; `speed = max(speed - loss,
lowest)`; `rotation += turn * dt`; `alpha += step * dt`; dead at alpha <= 0. The effect ends when all are
dead. Note that gravity bends the **unit direction**, so the fall speed is `G * speed` per frame, per frame.

## 2. The effects a player sees all the time

### 2.1 A shot hits a wall; a shot hits an enemy

**Wall** (weapons 0 and 6) [H] (0x1A2030 at 0x1A2F44, 0x199480 at 0x199A7C; stack arguments from the raw
code): `VfxWallSparks(32, 48, 16, 24, 8, 32, 0.5, 0.05, 1, 0, 1, 8, hit point, wall normal, shot color, shot
color, floor 0, life 10, 10, scale 1.0)`, a `VFXND_Spark` (0x140430):

| Property | Value |
|---|---|
| Count, texture, blend | 8 streak quads, `shot00`, additive, two-sided |
| Direction | `normalize(wall normal + 0.5 * (rnd11, rnd11, rnd11))` |
| Length | 32..48: the head starts at `hit point + d * length`, the tail is kept `length` behind the head toward where it came from |
| Half width | 16..24 (so 32..48 wide) |
| Speed | 8..32 per frame along d; `d.y -= 0.05 * dt` per frame |
| Floor | y = 0: bounce as in 1.5 |
| Color | shot color at both ends: weapon 0 (255, 192, 144) from `0x2D72E0`, weapon 6 (255, 192, 128) from `0x2D7310` |
| Alpha, life | 255 falling by 25.5 per frame: 10 frames |

Weapon 1 (laser) on a wall [H] (0x1A1070): the same sparks with 16 streaks in the beam color (64, 160, 255),
plus `VfxRingBurst(64, 256, 64, 16, 0.1..0.15, 0.1..0.15, 20, 1.0, no texture, additive, 32 segments, hit
point, wall normal, (64, 160, 255, 255), (255, 255, 255, 0))`. Weapons 3 and 5 end in a `VFXND_ScatterSprite`
wherever they end (2.4).

**Enemy**: `hdAsEnemyApplyHits` (0x18DEC0) calls the hit effect `0x18FB80(s, node, hit record, enemy work)`
for every hit that does damage; `s` is the enemy's size factor (enemy work `+0x2C`, 1.0 for ordinary
enemies), the position is the hit record's point (`+0x1C`), the kind is the hit record's weapon kind
(`+0x0C`) [H]. Node id 0x21 gets no hit or death effect. The blood color is fixed: **(255, 0, 0, 192)** [H].

Weapon kinds 0, 6 and 7 (the ordinary shot) [H] (0x18FB80): one of two effects, 50 % each, **and always one
floor decal**.

| | Variant A: `VFXND_ScatterSprite` | Variant B: `VFXND_Blood00` |
|---|---|---|
| Texture, blend, count | `blood00`, normal, 6 sprites | `blood00`, normal, 6 sprites |
| Start | hit point, direction (0, 1, 0), spread 1.0 | hit point, direction `normalize(rnd11, 0.5 - 0.75 * rnd, rnd11)`, then per sprite + spread `(0.1..0.2) * s` |
| Size | `(256..320) * s`, growing `(2..4) * s` per frame | `128 * s`, growing `1 * s` per frame |
| Speed | `(16..32) * s`, no loss, lowest `1 * s` | sprite i of 6: `v0 + i * (v1 - v0) / 6` with `v0 = (4..8) * s`, `v1 = (24..32) * s` (a stretched jet) |
| Rotation | start `360 * rnd`, `4 * s * rnd11` per frame | start `360 * rnd`, `4 * rnd11` per frame |
| Gravity | 0.075 on d.y, no floor | 0.05 on d.y; a sprite that reaches y <= 0 leaves a decal (half size = its size * 2, its rotation, its current alpha) and disappears |
| Alpha, life | 192 to 0 over 10 frames | 192 to 0 over 30 frames |

`VFXND_Blood00` fields [H] (0x1383D0): `+0x50` size, `+0x54` growth, `+0x58` / `+0x5C` speed of the first /
last sprite, `+0x60` spread, `+0x64` rotation speed range, `+0x68` gravity, `+0x6C` life. It moves like 1.5
without speed loss, bounce or start spread, in an unsorted sprite buffer.

The decal of a weapon 0 hit: center = hit point + a random horizontal direction * `128 * s * rnd`, y = 0,
half size `(128..256) * s`, rotation `360 * rnd`, color (255, 0, 0, 192).

**Floor decals** (`0x1417A0(half size, rotation, position*, normal*, color*)`, drawn by `hdAsBloodProc`
0x1415A0, set up by `0x141AA0(0x80)` from `hdAsMainProc`) [H]:

- one two-sided quad buffer of **128** decals, texture `blood00`, **normal blend**, used as a ring: a new
  decal overwrites the oldest;
- a decal is a flat square with corners at (+/- half size, 0, +/- half size), rotated about Y by the
  rotation [M: the angle argument is dropped in the listing], turned to the given normal (always (0, 1, 0))
  and moved to the position; uv 0..1;
- its alpha falls by **1.0 per frame** (no dt; not while game flag `0x1` or `0x8` is set), and it is removed
  at 0. A decal that starts at 192 lasts 192 frames, 3.2 s;
- it lies exactly at the floor height in the depth-tested pass. A port needs a small lift or a depth offset
  to avoid z-fighting [L].

Other weapon kinds [H] (0x18FB80):

| Kind | Effect on a hit |
|---|---|
| 1 (laser) | `VFXND_ScatterSprite`: `sphere00`, additive, 16 sprites, no base direction (spread 1.0 = all directions), size `(96..128) * s` shrinking `(2..4) * s`, speed `(8..16) * s` losing `1 * s` down to `1 * s`, turn 4, life 20..30, color (32, 128, 255, 255). Plus `VFXND_Flash3D`: `shot00`, additive, 6 rays, color white to (32, 128, 255, 0), 12 frames |
| 2 (grenade) | only a decal: offset up to `256 * s`, half size `(256..384) * s` |
| 3 (fireball) | `VFXND_ScatterSprite`: `blood00`, **additive**, 8 sprites, all directions, size `(256..480) * s` growing `(2..4) * s`, speed `(24..32) * s` losing `4 * s` down to `2 * s`, turn 4, life 10..20, color (255, 96, 16, 255). Plus `VFXND_FireLine`: 8 lines, 20..30 frames, from the enemy position up to 512 * s above it, colors (255, 224, 224, 255) to (255, 128, 32, 255) |
| 4 (flame) | only if the enemy is not burning yet (enemy work `+0x48` == 0): a `VFXND_TexAnim` (2.6), a `VFXND_DamageFlame` kept in `+0x48` (`0x142710`: 32 sprites of `blood00`, additive, following the enemy, sizes `(320..512) * s`, colors (255, 160, 64, 192) to (255, 0, 0, 0)) and a `VFXND_FireLine` kept in `+0x4C` (`0x1425D0`: 16 lines, 512 * s high); burn timer `+0x40` = 180 frames |
| 5 (missile) | variant A above with 4 sprites, plus a decal of half size `(360..488) * s` |

### 2.2 An ordinary enemy dies

On the killing hit `hdAsEnemyApplyHits` first runs the hit effect above, then the death effect `0x18F630(s,
node, hit record, enemy work)` [H]. It picks one of three by the weapon kind of the killing hit:

| Weapon kind | Choice |
|---|---|
| 0, 1, 6, 7 | `int(rnd * 3)`: 0, 1 or 2, a third each |
| 2, 5 | always 2 |
| 3, 4 | none (the body burns and fades) |
| any, if node `+0x74` > 0 | none |

For 0 and 1 the enemy work timer `+0x44` is set to 60 (if it is not running): the effect runs on the body
for 60 frames while the death animation plays, then the enemy code stops it. For 2 the model is hidden at
once (`0x14D250`).

**Choice 2: `VFXND_Mince`** (0x1284C0) [H], the "burst into pieces" death. Parameters from 0x18F630:
position = node position; chunk texture = `mince00` or `mince01` at random; blood texture `blood00`; normal
blend; 6 chunks; 8 trail sprites per chunk; color A = the enemy's color (table in `0x191290`, see
logic_enemies_stage0.md), color B = (255, 0, 0, 192); floor 0.

1. At the start, one `VFXND_ScatterSprite` (blood cloud): `blood00`, normal, 16 sprites, direction (0, 1, 0),
   spread 0.5, start spread `320 * s`, size `(320..480) * s` growing `(2..4) * s`, speed `(4..8) * s`, no
   loss, turn 1, gravity 0.05, floor 0, life 30..40, color B.
2. At the start, one floor decal under the enemy: half size `(320..480) * s`, rotation `360 * rnd`, color B
   (192 frames).
3. Six chunks (sprites, `mince` texture, color A with its alpha, never fading):
   direction `normalize(rnd11, 0.5 + 0.5 * rnd, rnd11)`; start = position + direction * (128..160) per
   axis; speed `(8..32) * s`; size `(32..80) * s`; rotation `360 * rnd` turning `16 * rnd11` per frame.
   Each frame: `position += d * speed * dt`, `d.y -= 0.05 * dt`. When `y <= floor + size / 2`: y is set
   there, the turn speed is multiplied by 0.5..0.75, **a decal is left** (half size = chunk size * 2,
   rotation = the chunk's, color B), `d.x` and `d.z *= 0.5..0.75`, `d.y *= -(0.25..0.5)`; after the 4th
   bounce the chunk stops (it stays drawn where it is).
4. Blood trail: every 4 frames each flying chunk drops one sprite at its position: `blood00`, color B,
   size `(96..128) * s * 1.5`, rotation `360 * rnd`, alpha 192 falling by 6 per frame (32 frames), sinking
   0.5 per frame.
5. The effect, and with it the chunks, ends when every chunk has stopped and every trail sprite is gone.

**Choice 0: `VFXND_Death00`** (0x136B30) [H], a blood fountain that follows the body (pointer to the node
position). Created with flag `0x10000`; texture `blood00` for both parts, normal blend, color (255, 0, 0,
192). Each whole frame every free slot starts with a 20 % chance.

- 8 squirts (two-sided streak quads from the body outward, texture repeating and scrolling along the
  streak): direction `normalize(rnd11, rnd, rnd11)`, length `(320..640) * s` jittered by 0.8..1.0 every
  frame, half width `(64..128) * s` shrinking to 0 over 30..60 frames; alpha 192 at the body end, 0 at the
  far end.
- 16 drops (sprites): direction `normalize(rnd11, 1, rnd11)`, size `(128..320) * s`, speed `(16..32) * s`,
  `d.y -= 0.05 * dt`, fixed rotation, alpha 192 to 0 over 20..30 frames; a drop that reaches y <= 0 leaves
  a decal (half size = size * 1.5) and is free again.
- The enemy sets work `+0x10` = 1 to stop it; it ends when all slots are empty.

**Choice 1: `VFXND_Death01`** (0x135F00) [M], blood trails from the body: 4 emitters with 8 sprites each
(`blood00`, normal blend, color (255, 0, 0, 192)); each emitter is thrown from the body (speed `(24..48) *
s`, gravity 0.05, spread 0.1), leaves a sprite every 2 frames (size `(64..96) * s` and up to `64 * s` more,
growing 10..20 % of that per frame) and puts a decal of half size 256 where it lands. Fields: `+0x1C`
emitters, `+0x20` sprites per emitter, `+0x24` pointer to the node, `+0x50..0x64` sizes, growth, speeds,
`+0x68` spread, `+0x6C` gravity, `+0x70` interval.

So the floor decals of a kill come from: the hit effect (one per hit), the `Mince` start and every chunk
bounce (up to 1 + 24), the `Death00` drops, the `Death01` landings. All share the 128-decal ring.

### 2.3 Muzzle flash

Every weapon task owns a **dynamic point light** (0xC0 bytes; added to the world with `0x14B850`, faded by
`hdAsWeaponFlashUpdate` 0x1A3A60, removed with `0x14B780`) [H for the fields, M that it is a light]:
position `+0x84`, phase `+0x90` (1 down to 0), phase step `+0x94`, radius from / to `+0x98` / `+0x9C`, color
from / to `+0xA0` / `+0xB0`; value = `to + (from - to) * phase`.

| Weapon | Light | Quads |
|---|---|---|
| 0 | radius 320, color (255, 64, 0), phase step 1.0: one frame | 5 `muzzle00` quads, below |
| 1 (laser) | radius 320, color about (0, 160, 255) [M], phase step 1 / fire delay (12 frames) | none; a 16-sprite `sphere00` burst (size 96..128 shrinking 2..4, speed 8..16 losing 1, life 30..40, beam color) and a `VFXND_Ring2` of `thunder00` (additive, 32 segments, around the shot direction, radius 64..72 growing toward 128..256, half height 75 % of the radius shrinking to 25 %) |
| 2 (grenade) | none found | a smoke puff (2.7) |
| 3, 4, 5 | a light each (colors not read) | weapon 5 also a smoke puff (2.7) |
| 6 | radius 320, color (255, 192, ...) [M] | 3 `muzzle00` quads, alpha 128 falling by 32 per frame (4 frames), color (255, 224, 192) |

Weapon 0's quads [H] (0x1A2030): buffer `0x1513D0(7, 2, 5, additive)`, two-sided, texture `muzzle00`, streak
quads as in 1.4. With `m` = muzzle position and `f` = shot direction:

- 4 side tongues, i = 0..3: from `m + f * 16` to that point + `side_i * L`, L = 64..80, half width 16 +/- 2;
  `side_i` = `normalize(0, 1, 0.25)` rotated by `45 + 90 * i` degrees about the Z axis and then into the
  frame whose axes are (cross(f, up), up, f): four tongues leaning forward in an X shape [M for the exact
  frame].
- 1 forward tongue: from `m` to `m + f * L`, L = 96..112, half width 24 +/- 4.
- All: color (255, 224, 192), alpha 255 falling by 85 per frame, so 3 visible frames. The quads stay where
  they were made; they do not follow the gun.
- Weapon 0 also ejects a shell case per shot [H]: a 16-long line (line buffer, normal blend, color (255,
  224, 128, 255)) from `m - f * 42`, speed 4..8 in the direction f turned by -(135..160.5) degrees about Y
  with y = 0.5, falling by 0.075 per frame, tumbling, bouncing on y = 0 (sound on the first bounce) and
  removed after the 6th bounce.

### 2.4 The shots' own look

| Weapon | Drawing [H unless marked] |
|---|---|
| 0 | one streak quad per shot, `shot00`, additive, two-sided: head to tail, length 128, half width 24, color (255, 192, 144, 255), no fade (0x1A2030) |
| 1 laser | one streak quad, `shot00`, additive: head to tail, up to 512 long, half width 32; vertex colors: one end (224, 224, 255, 255), the other the beam color (64, 160, 255) [M for which end] (0x1A1070) |
| 2 grenade | 4 sprites of `sphere00`, additive, all at the grenade: color (32, 64, 255), alpha 128..256 and size 32..48 chosen anew every frame (a flickering blue ball); plus a 16-sprite `smoke00` trail (2.7) (0x19FA20) |
| 3 fireball | one streak quad of `wave00`, additive, from tail to head with jittering widths (about the shot radius, 64 growing 1 per frame), orange (255, 160, 32); 32 line sparks; a `VFXND_DischargeSprite` trail following the head: `blood00`, additive, 16 sprites, size 128..256 shrinking 1..2 per frame, speed 2..8 losing 0.1, turn 4, color (255, 160, 32, 255) to (255, 0, 0, 0) (0x19E1A0). End: `VFXND_ScatterSprite` `blood00`, additive, 8 sprites, size 256..480 growing 2..4, speed 24..32 losing 4 down to 4, gravity -0.1 (rises), life 10..20, color (255, 96, 16, 255) |
| 4 flame | stream: streak quads of `flame00`, additive, along the 16 segments; puffs: sprites of `exp0_02`, additive, size 64 growing 16 per frame, color (255, 160, 96), alpha 255 falling 255 / 32 per frame; 32 line sparks (0x19B650; numbers from logic_weapons.md) |
| 5 missile | one sprite of `sphere01`, additive, per missile: size 48..80, alpha 192..256, rotation +/-10 degrees, all chosen anew every frame; trail `VFXND_TraceVEC3`: `flame00`, normal blend, 20 points, width 8 growing to 32, color (255, 255, 255, 255) to (64, 64, 64, 0) (0x19A3F0). End: `VFXND_ScatterSprite` `sphere01`, additive, 16 sprites, start spread 32, size 256..320 shrinking 10 per frame, speed 2..4, life 20..30, color (255, 192, 128, 255) |
| 6 fan | as weapon 0 with length 64, half width 24, color (255, 192, 128, 255) (0x199480) |

### 2.5 Item pickup, prisoner rescue, player hit, player death

- **Player hit** (`hdAsPlayerHitEffect` 0x196A10, from `hdAsPlayerTakeHit` 0x1968F0) [H]: one
  `VFXND_ScatterSprite`: `sphere00`, additive, 16 sprites at the hit position, all directions (base
  direction 0, spread 1.0), size 96..128 shrinking 4..8 per frame, speed 16..24 losing 2 per frame down to
  4, turn 4, no gravity, life 30..40, color **(255, 32, 32, 255)**. Plus pad vibration `0x142FA0(8.0, dt,
  player, 0x7F, 0x7F)`. Then the 120 frames of blinking (logic_stage_player.md).
- **Player death** [M]: no effect of its own was found. The same hit burst plays (the hit effect is started
  before the result is known), then the death animation.
- **Prisoner rescue** (`0x142030(position)` from `hdAsItemPrisCtlProc`) [H for the numbers, L for the look]:
  `VFXND_Forward` at the prisoner's position: textures `sphere00` and `shot00`, additive, 2 large quads and
  32 streaks, floats 256, 48, 64, 32, 48, 16, 32, 128, 256, 10, 20, 16, 60, 30 at `+0x50..0x84`, both colors
  (64, 128, 255, 255): a blue transport beam of rising streaks that fades over about 30..60 frames.
- **Weapon change or weapon pickup** (`0x142360(player)` from `hdAsPlayerSetWeapon` 0x197AA0) [H numbers, M
  look]: `VFXND_EquipeWeapon`: line buffers, additive, 64 lines and 5 strands of 8 segments on the player,
  lengths 32..256 and 32..128, colors (128, 192, 255, 255) and (32, 192, 255, 255): a short blue line burst.
- **Healing item** (item 0xC, `0x1422A0(player)` from `hdAsItemPickup` 0x15FE10; not on the highest
  difficulty) [H numbers, M look]: `VFXND_Cure`: 6 line strands of 16 segments spiraling around the player,
  `sphere00` glow (`VFXND_PlayerAura`), radius 48..64, life 20..40, colors (128, 255, 128, 255) to (64, 255,
  128, 0): green.
- **Invincibility item** (`0x142130(time, player)`) [H numbers, M look]: `VFXND_InvMode`: 6 ribbons of 8
  segments circling the player for the time given, drawn in the last pass (no depth test), `sphere00`,
  additive, colors (255, 128, 0, 255) to (255, 128, 0, 0): orange.
- **Weapon 6 timer** (`hdAsWeapon6TimerEffect` 0x1421D0) [H numbers, M look]: `VFXND_SergeantMode`: 32
  streak quads of `sphere00` on the player, additive, floats 10, 16, 16, 32, 128, 256, 10, 20, color (255,
  16, 16, 255): red, for the time given.
- Other items: no effect call was found in `hdAsItemPickup`; only the sound and the popup text [M].

### 2.6 The explosion: `VFXND_TexAnim` (kind 4) [H] (0x13DBB0)

| Field | Meaning |
|---|---|
| `+0x10` | pointer to an array of textures (always `0x3DFF64`, the `exp0` frames) |
| `+0x14`, `+0x18`, `+0x1C` | blend mode, number of frames, number of sprites |
| `+0x20` | 1 = random start rotation, 0 = none |
| `+0x50`, `+0x54` | size min, max |
| `+0x58`, `+0x5C` | size growth per frame min, max |
| `+0x60` | rotation speed range (`* rnd11` per sprite) |
| `+0x64` | position spread: each sprite sits at center + a random direction * spread * rnd per axis |
| `+0x68` | duration T in frames |
| `+0x9C` | velocity, added to every sprite each frame |
| `+0xC0` | color; **the alpha stays constant** |

All sprites of one effect show the same frame: `frame = int(t * frames / T)`, t counted in dt. Unsorted
sprite buffer. The effect ends at t >= T. The fade comes from the frames themselves (the last ones are dark
and nearly transparent).

| Where | Sprites | Size | T (frames per texture) | Color | Rest |
|---|---|---|---|---|---|
| Grenade explosion (0x19FA20) | 8 | 800..960, +1..2 per frame | 60 (3.75) | **(32, 64, 255, 255), blue** | additive, random rotation, turn 0.5, spread 32, rising 4 per frame |
| Enemy set on fire by weapon 4 (0x18FB80) | 1 | 512..800, +1..2 | 16 (1.0) | (255, 224, 192, 255) | additive, random rotation, turn 0.5, spread 32, rising 4..6 per frame |
| `VFXND_TimeBomb` (0x12ADB0) | several | `(640..896)` to `(1280..1792)` times its scale | not read | not read | with a burst, debris and a decal |
| boss03 shell explosions (0x1717A0) | see logic_boss03.md | | | | every 4 frames, 31 times |

With the grenade explosion come [H] (0x19FA20): `CameraShake(0.5, 0, 10, 1.0)`; a smoke jet (2.7); a
`VfxRingBurst(192, 384..416, 192, 38.4, 0.1..0.2, 0.1..0.2, 20, 1.0, no texture, additive, 32 segments)` 10
above the grenade, around the vertical axis (a random axis if the grenade is below y = -30), colors (255,
255, 255, 128) to (255, 255, 255, 0).

### 2.7 Smoke

There is no smoke routine; smoke is `smoke00` through kind 3 or kind 0xC [H].

| Where | Kind | Numbers |
|---|---|---|
| Grenade thrown (0x19FA20) | 3 | **additive**, 8 sprites, start spread 64, size 128..160 growing 1..2, speed 4..8 losing 1 down to 0.5, turn 2, life 60..70, color (64, 96, 128, 255) |
| Grenade trail (0x19FA20) | own buffer | 16 sprites, additive, color (64, 96, 128) with their own alpha, size, rotation and drift; one is dropped per trail step (parameters per sprite not decoded) [M] |
| Grenade explosion (0x19FA20) | 0xC | additive, 16 sprites from the grenade at y = 10 upward, size 256 growing 1, speeds 4 to 32 over the 16 sprites, spread 0.05, turn 4, gravity 0.025, life 60, color (64, 128, 255, 255); if the grenade is below y = -30 a kind 3 burst instead (size 256..480, life 60..70, start spread 256) |
| Missile launched (0x19A3F0) | 3 | **normal blend**, 8 sprites, start spread 24, size 128..160 growing 2..4, speed 6..12 losing 0.5 down to 0.5, turn 2, life 20..30, color (128, 128, 128, 255) |
| Landing dust, collapse and nest bursts | 3 | parameters in the enemy and boss documents (texture index 3) |

## 3. The other kinds (bosses and rare effects)

Field maps; the parameters each caller passes are in the boss documents.

**`VFXND_Ring` (6)** [H] (0x13CC30): a flat ring in the plane across the axis `+0x9C`, `+0x18` segments,
two-sided. Outer radius R starts at `+0x50` and moves `R += dt * (+0x60) * ((+0x54) - R)` (eases toward the
target); width W the same from `+0x58` to `+0x5C` at rate `+0x64`; inner radius = R - W. Outer vertices
color A, inner vertices color B, both alphas times a fade that goes 1 to 0 in `+0x68` frames.

**`VFXND_Ring2` (7)** [H] (0x13C3E0): a band around the axis: `+0x18` quads, radius eased from `+0x50` to
`+0x54` at rate `+0x60`, half height from `+0x58` to `+0x5C` at rate `+0x64`, the band extends +/- half
height along the axis; spun by `+0x68` degrees per frame from a random start angle; u runs once around;
color A, alpha times a fade 1 to 0 in `+0x6C` frames.

**`VFXND_DischargeSprite` (9)** [H] (0x13AC30): an emitter that follows the point at `+0x20` (or stays at
`+0x90`). One sprite per frame while `+0x10` == 0, from a pool of `+0x1C`; texture `+0x14`, blend `+0x18`.
Sprite: size `+0x50..0x54`, growth `+0x58..0x5C`, speed `+0x60..0x64` along the shared vector `+0x9C`, speed
loss `+0x68` per frame, rotation `360 * rnd` turning `(+0x6C) * rnd11`. Color runs from A to B in N - 1
equal steps per frame (N = pool size), B's alpha is forced to 0, and the sprite dies when its alpha reaches
0: a life of N - 1 frames. `+0x70` > 0 = stop emitting after that many frames. `+0x10` = 1: stop emitting,
end when empty; 2: end now. Sorted sprite buffer.

**`VFXND_TraceVEC3` (8)** [M] (0x13B460): a ribbon of `+0x1C` points behind the point at `+0x20`: every
frame the point list is shifted by one (`0x140E60`) and the newest point is the followed position, each
older point jittered by `(+0x60) * rnd11` per axis. Drawn as streak quads between neighbors, half width
running from `+0x50` at one end to `+0x54` at the other (`+0x54` itself changes by `+0x58` per frame); color
from A at the head to B at the tail; texture `+0x14`, blend `+0x18`. `+0x10` = 1 lets it fade out (`+0x64` =
fade time), 2 ends it.

**`VFXND_Flash3D` (5)** [M] (0x13D290): `+0x18` rays (two-sided streak quads, sorted buffer) from the
center in random directions: start offset `+0x50`, length from `+0x54..0x58`, half widths at the two ends
from `+0x5C..0x60` and `+0x64..0x68`, growth of the two from `+0x6C..0x70` and `+0x74..0x78`, life
`+0x7C..0x80` frames; color A at the center end, color B at the outer end.

**`VFXND_FireLine` (11)** [M] (0x138A90): `+0x18` lines (line buffer) that rise from the point at `+0x1C`
(or `+0x90`) toward `+0x9C` with a sideways jitter of `+0x50`, lengths and speeds from `+0x54..0x60`, life
`+0x64..0x68`, color A to B; `+0x70` = total time (0 = until `+0x10` is set).

**`VFXND_DamageFlame` (13)** [M] (0x137B40): `+0x1C` sprites of texture `+0x14` on the point at `+0x20`:
each free slot starts with a chance of `+0x50` percent per frame; size `+0x54..0x58`, growth `+0x5C..0x60`,
rise speed `+0x64..0x68`, turn `+0x6C`, life `+0x70..0x74`, color A to B; `+0x78` = total time.

**`VFXND_Charge` (27)** [M] (0x13A570): `+0x18` streak quads (last pass, no depth test) at random places on
a shell of radius `+0x50..0x54` (+ `+0x58..0x5C` for the far end) around the point at `+0x1C`, half width
`+0x60..0x64`, drawn inward over `+0x68` frames; color A at one end, B at the other.

**`VFXND_EnmBullet_Straight` (17)** [M] (0x134080): `+0x18` bullets, each a chain of `+0x1C` sprites in one
sorted buffer: the head sprite and a trail whose colors run from A to B (B's alpha forced to 0) in equal
steps; texture `+0x10` (`sphere00` or `blood00`), blend `+0x14`. Movement and hits are in
logic_enemies_stage1.md. It ends in a kind 3 burst.

**`VFXND_EnmBullet_Parabola` (16)** [M] (0x134FC0): the shell is a `VFXND_DischargeSprite` trail (its own
parameters at `+0x50..0x6C`) that the routine moves along the arc, with a marker decal on the floor; at the
landing a kind 3 burst with sizes `(256..320) * (+0x7C)` and speeds `(16..32) * (+0x7C)` and a decal.
Details in logic_enemies_stage4.md.

**`VFXND_Explode` (24)** [H for the parts, M for the timing] (0x129DF0; `0x141FA0(size, a, b)`, used by the
ending demo). With S = `+0x50`: a `VFXND_Flash3D` (`shot00`, additive, 48 rays, length `(1600..2400) * S`,
widths `32 * S`, life 30); 8 smoke bursts over time (kind 3, `smoke00`, 16 sprites each, size `(480..800) *
S`, start spread `256 * S`, life 300..360 frames, colors from (255, 64, 16) through (255, 128, 32) and (255,
192, 128) to (255, 192, 192), the early ones additive); one glow burst (kind 3, `sphere00`, additive, 32
sprites, size `(480..800) * S`, life 240..300, color (255, 192, 128)); 16 lots of 40 debris triangles
(`VFXND_Fragment`, untextured gray, size `(16..32) * S`, start spread `512 * S`, life 480..600); 4
`VFXND_Ring2` (`flame00`, additive, 64 segments, radius `(64 + 8 * i) * S` toward `2560 * S`, half height
`64 * S` toward `32 * S`, rates 0.05 and 0.01, life 120, color (255, 192, 128, 255)); sound 0x45; a
4-frame white screen flash (`0x143370`).

**`VFXND_Boss06Death` (28)** [M] (0x129380; `0x142400`): hides the model given at `+0x10`, a `VFXND_Flash3D`
(length `(256..512) * S`, widths `10 * S`), a 4-frame screen flash, then repeated kind 3 smoke bursts (16
sprites) at random offsets of `128 * S`, and blood (kind 0xC).

**`VFXND_TimeBomb` (23)** [M] (0x12ADB0; `0x141FF0(time)` from `hdAsCtlProc`): a screen fade to white
(`0x143440`) over `+0x50` frames, `CameraShake(1.0, 0, time, 1.0)`, a `VFXND_TexAnim`, a kind 3 burst (size
`(960..1280) * scale`), debris (kind 2) and a floor decal of half size `(960..1216) * scale`.

**`VFXND_Spark` (0)** is in 2.1. **`VFXND_SparkLine` (1)** [M] (0x13FB70): the same motion as lines: count
`+0x14`, blend `+0x10`, length `+0x50..0x54`, speed `+0x58..0x5C`, spread `+0x60`, gravity `+0x64`, floor
`+0x68`, life `+0x6C..0x70`. **`VFXND_Fragment` (2)** [M] (0x13EC70): `+0x18` two-sided triangles: size
`+0x50..0x54`, speed `+0x58..0x5C`, tumble `+0x60`, spread `+0x64`, gravity `+0x68`, floor `+0x6C`, start
spread `+0x70`, life `+0x74..0x78`. **`VFXND_Slaver`, `VFXND_Blade`**: see logic_boss05.md, logic_boss04.md.

## 4. Screen effects

**Camera shake** `CameraShake(amp0, amp1, frames, step, camera, mode)` (0x148C00, applied by `0x149E20`
while the camera is set up in `0x1493D0`) [H]: stores amp0 (`+0xB0`; negative = keep the current value),
amp1 (`+0xB4`), frames (`+0xBC`), step (`+0xB8`), time 0 (`+0xC0`) and sets bit 0 of camera `+0xA8`. Each
drawn frame: `amp = amp0 + (amp1 - amp0) * min(time / frames, 1)`; `time += step` (not dt); the camera frame
is **rotated by `amp * rnd11` degrees about the Y axis and by `amp * rnd11` degrees about the X axis** (two
separate random numbers; `0x39FCE0` = (0, 1, 0), `0x39FCD0` = (1, 0, 0)) [M that the unit is degrees]. When
time passes `frames` the shake ends; mode 1 (flag `0x20`) keeps it going at amp1, mode 2 (flag `0x10`)
plays it backward once more. The rotation is applied to the frame for that draw only [M]. Uses: grenade
(0.5, 0, 10, 1), `VfxBloodBurst` (0.5, 0, 30, 1), bosses (logic_boss00.md and later), time bomb (1.0, 0,
time, 1).

**Fade** (`FadeProc` 0x18BB30, task pointer `0x3DFE50`) [H]: one screen-size quad (screen buffer, blend 0,
no texture) whose color goes linearly from a start color to an end color: `color = start + (end - start) *
(time / frames)`, time counted in dt; state 6 when done. `0x143370(frames, rgb start*, rgb end*, 0)` uses
start alpha 255 and end alpha 0 (fade in from the color); `0x143440` uses alpha 0 to 255 (fade out to the
color); `0x143500` takes full rgba pairs. Short white `0x143370(4, white)` calls are the flashes of the big
explosions.

**Blur overlay** (`hdMBlurProc` 0x18AC80, task pointer `0x3DFE4C`) [H]: one screen-size quad textured with
the camera's own frame buffer, so **the previous frame is drawn over the new one** with a color and alpha;
half-texel uv offsets `0.5 / width` and `0.5 / height`. `0x1435B0` switches it on, `0x143590` off; the
resting color is (255, 255, 255, 196), a strong motion blur. `0x1435D0(frames, rgba from*, rgba to*, blend)`
ramps the color linearly over `frames` (dt) and then switches the overlay off; `0x143650` ramps and stays
on. The ramps the bosses use (alpha 220 or 224 to 0) give a white-out that clears; details in
logic_demos.md.

**Vibration** `0x142FA0(time, dt, player, strong, weak)` [M]: pad rumble; not visual.

## 5. Minimum plan for a port

Shared pieces first: (1) a sprite call that draws a camera-facing square of a given **edge length**, rotation
in degrees, texture and RGBA 0..255; (2) a streak call that draws a quad from p0 to p1 with **half widths**
and the side vector `cross(p0 - eye, p1 - p0)` normalized; (3) blend 0 = `GL_SRC_ALPHA,
GL_ONE_MINUS_SRC_ALPHA`, blend 1 = `GL_SRC_ALPHA, GL_ONE`; depth test on; depth write off is the safe choice
in OpenGL (the original writes depth; [L]); no lighting, no fog; (4) one particle type with the 1.5 update,
since kinds 3, 0xC and the `Mince` parts are all that update with small changes.

- **a. Shot hits.** Wall: 8 streaks of `shot00`, additive, from the hit point along `normalize(normal + 0.5
  * rnd11 per axis)`, length 32..48, half width 16..24, speed 8..32, `d.y -= 0.05` per frame, bounce at y
  = 0, shot color (255, 192, 144), alpha 255 minus 25.5 per frame. Enemy: flip a coin. Heads: 6 `blood00`
  sprites, normal blend, upward with spread 1.0, size 256..320 growing 2..4, speed 16..32, `d.y -= 0.075`,
  alpha 192 to 0 in 10 frames. Tails: 6 `blood00` sprites in one random direction (`normalize(rnd11, 0.5 -
  0.75 * rnd, rnd11)`, spread 0.1..0.2), size 128 growing 1, speeds stepped from 4..8 to 24..32, `d.y -=
  0.05`, alpha 192 to 0 in 30 frames, each leaving a decal if it reaches the floor. Always add one floor
  decal near the hit (offset up to 128, half size 128..256). Color (255, 0, 0). Multiply all lengths by the
  enemy's size factor.
- **b. Enemy death.** For a kill by weapons 0, 1, 6 pick one of three at random; for the grenade and the
  missile always the third; for fire none. Implement the third (`Mince`) first, exactly as in 2.2: hide the
  model, 16-sprite blood cloud, one big decal, 6 bouncing chunks of `mince00` / `mince01` in the enemy's
  color, a blood sprite every 4 frames from each chunk, a decal at every bounce, 4 bounces. Then `Death00`
  (8 squirts + 16 drops on the body for 60 frames) and `Death01`. Keep the decals in a ring of 128 flat
  `blood00` quads at floor height + a small lift, normal blend, alpha minus 1 per frame.
- **c. Muzzle flash.** Weapon 0: 5 additive `muzzle00` streak quads left at the muzzle (four of length
  64..80 and half width 14..18 fanned around the shot axis from 16 ahead of the muzzle, one of length
  96..112 and half width 20..28 straight ahead), color (255, 224, 192), alpha 255, 170, 85, then gone; a
  one-frame orange point light of radius 320 if the port has lights; a shell-case line if wanted. Weapon
  6: 3 such quads at alpha 128 minus 32 per frame. Laser: a 16-sprite blue `sphere00` burst and a
  `thunder00` band. Grenade and missile: the smoke puffs of 2.7.
- **d. Shots.** Weapons 0 and 6: one additive `shot00` streak quad from head to tail (length 128 / 64, half
  width 24), color (255, 192, 144) / (255, 192, 128). Laser: the same, up to 512 long, half width 32, white
  to (64, 160, 255). Grenade: 4 flickering blue `sphere00` sprites of size 32..48. Fireball: an orange
  `wave00` quad plus the 16-sprite `blood00` discharge trail of 2.4. Flame: `flame00` strips and `exp0_02`
  puffs. Missile: a flickering `sphere01` sprite of size 48..80 and a 20-point `flame00` ribbon fading from
  white to dark gray.
- **e. Pickups, rescue, player hit and death.** Player hit (and death): 16 additive `sphere00` sprites, red
  (255, 32, 32), flying apart at 16..24 and slowing by 2 per frame to 4, size 96..128 shrinking 4..8 per
  frame, 30..40 frames; then blink for 120 frames. Rescue: a blue (64, 128, 255) additive beam at the
  prisoner for about a second (2 glow quads and 32 rising `shot00` streaks; the exact motion was not
  decoded). Healing: green spiral lines around the player for 20..40 frames. Invincibility: orange ribbons
  circling the player for its time. Weapon change: a short blue line burst. These four can start as simple
  colored glows and be refined later.
- **f. Explosion.** `TexAnim`: N additive sprites around the point (spread 32, random rotation, turning up
  to +/-0.5 degree per frame, all rising 4 per frame), all showing frame `int(t * 16 / T)` of `exp0_00..15`,
  constant alpha. Grenade: N = 8, size 800..960 growing 1..2, T = 60, color (32, 64, 255) (blue), with the
  white ring, the smoke jet and a 10-frame camera shake of 0.5 degrees. Burning enemy: N = 1, size 512..800,
  T = 16, color (255, 224, 192).
- **g. Smoke.** `smoke00` sprites through the 1.5 particle: grenade throw 8 additive sprites, blue-gray (64,
  96, 128), size 128..160 growing 1..2, 60..70 frames; missile launch 8 normal-blend sprites, gray (128,
  128, 128), size 128..160 growing 2..4, 20..30 frames; grenade explosion a 16-sprite additive column (size
  256, speeds 4..32, 60 frames, (64, 128, 255)).

## 6. Not determined

- Whether the texture list really reverses the file order was not proven in the library code; it is
  inferred from RenderWare's list handling and fits all uses (1.1).
- The exact motion of `VFXND_Forward`, `VFXND_Cure`, `VFXND_InvMode`, `VFXND_SergeantMode`,
  `VFXND_EquipeWeapon`, `VFXND_PlayerAura`, `VFXND_Death01`, `VFXND_Fragment`, `VFXND_Blade`,
  `VFXND_Slaver`: only their creation parameters and buffer types were read.
- The grenade's own 16-sprite smoke trail parameters, the colors of the lights of weapons 3, 4 and 5, and
  the remaining `VFXND_Ring2` values of the laser muzzle.
- The rotation argument of the decal function and of some matrix calls is dropped in the listing; the
  meaning given is the likely one.
- What blend modes 2 and 3 look like on the PS2, the units of the camera shake (degrees assumed), and
  whether depth writes of the effect pass matter visually.
- Nothing was compared with the running game.

## 7. Symbols proposed

```
00147a40	VfxCreate	(kind, flags) -> work area
0013e280	VFXND_ScatterSprite	kind 3
00140430	VFXND_Spark	kind 0
001383d0	VFXND_Blood00	kind 0xC
001284c0	VFXND_Mince	kind 0x1D
00136b30	VFXND_Death00	kind 0xE
00135f00	VFXND_Death01	kind 0xF
0013dbb0	VFXND_TexAnim	kind 4
0013ac30	VFXND_DischargeSprite	kind 9
0013b460	VFXND_TraceVEC3	kind 8
0013cc30	VFXND_Ring	kind 6
0013c3e0	VFXND_Ring2	kind 7
0013d290	VFXND_Flash3D	kind 5
00129df0	VFXND_Explode	kind 0x18
0012adb0	VFXND_TimeBomb	kind 0x17
00142990	VfxScatterBurst	wrapper for kind 3
001417a0	hdAsBloodDecalAdd	(half size, rotation, position, normal, color) floor decal
00141aa0	hdAsBloodInit	(count) decal buffer + hdAsBloodProc
0018fb80	hdAsEnemyHitEffect	(size, node, hit, enemy work) by weapon kind
0018f630	hdAsEnemyDeathEffect	(size, node, hit, enemy work)
00191290	hdAsEnemyColor	(id, out rgba)
001513d0	QuadBufCreate	(type, flags, count, blend, camera)
001505e0	QuadBufSubmit	queue a buffer for this frame
00150c50	QuadBufSetSprite	(rotation, buffer, index, position, color, size)
001509e0	QuadBufSetPos	(buffer, vertex, position)
00150910	QuadBufSetUV	(buffer, vertex, uv)
00150700	QuadBufSetColor	(buffer, vertex, rgba)
00150c30	QuadBufSetTexture	(buffer, texture)
00150070	QuadSetBlend	(mode) 0 normal, 1 additive
001501e0	QuadBufDrawPass	(lists, pass)
00141ba0	StreakQuad	(half width 0, half width 1, out, p0, p1)
0014b850	hdLightAdd	weapon flash light on
001435b0	ScreenBlurOn
001435d0	ScreenBlurRamp	(frames, rgba from, rgba to, blend) then off
00143370	ScreenFadeIn	(frames, rgb, rgb, 0) alpha 255 -> 0
00143440	ScreenFadeOut	(frames, rgb, rgb, 0) alpha 0 -> 255
00149e20	CameraShakeApply
```

Part of the [MiSTer Boomer Shooter Collection](../../../README.md).
This project was developed with the assistance of AI.
