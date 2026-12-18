# Port approach: measurements and plan

How to get the PS2 remake of Alien Syndrome running natively on the MiSTer's ARM, and the numbers behind the
choice. Measured 2026-12-18 on `AS.ELF` (SLUS-21009).

## Measurements

**Code map** (`build-tools/lib_boundary.py`, `build-tools/opcode_stats.py`):

| Range | What | Size |
|---|---|---|
| `0x100000-0x13FFFF` | C library, Sony libraries, libpng/libtiff | 256 KB |
| `0x140000-0x1BFFFF` | game code (tasks, players, enemies, bosses, UI) | 504 KB in 1,066 functions |
| `0x1C0000-0x2A5FFF` | RenderWare 3.6 and its PS2 driver | about 940 KB |

The three range boundaries are estimates from where the named game tasks sit and where calls go; they have not
been checked function by function.

- Game code calls **226 distinct functions** outside its range, from 1,795 call sites. The most used are C
  library routines; RenderWare functions make up most of the rest.
- PS2-only instructions in the game range: **no COP2 (VU0) at all**, 14 MMI instructions, and about 6,000 128-bit
  loads/stores (`lq`/`sq`), which are register saves and structure copies. The game code is ordinary MIPS with
  floating point. COP2 is confined to RenderWare (443 instructions, 14 distinct operations).
- Data formats are standard RenderWare streams in platform-independent form; only textures are PS2-native
  (see [FORMATS.md](FORMATS.md)).
- The Japan release (`SLPM-62500`, built March 2004, ten months before the USA build) is stripped as well. It has
  no symbols; it only adds RenderWare source-file version strings. It does not help with naming.

**Rendering speed** (`build-tools/bench/swr_bench.c`): stage 0 from a game-like overhead camera, world geometry
only, perspective-correct texturing, vertex colors, depth buffer, mip levels, no back-face culling. About 590
triangles and 1.3 screens of pixels per frame.

| Machine | 320x240 | 640x480 |
|---|---|---|
| PC (i7-1165G7, busy, numbers vary by 2x between runs) | 3.6-6.7 ms/frame | about 12.5 ms/frame |
| MiSTer (SuperStation one) | not measured yet | not measured yet |

The MiSTer figure decides the resolution and frame rate target. The test binary and scene are on the SS1 in
`/media/fat/games/dnk/_asbench/`; run `./swr_bench.arm bench_stage00.bin 320 240 600` when the SS1 is free.

## Options

1. **Hand reimplementation.** Rewrite the game logic in C from the decompiled listing, with our own loader and
   renderer. Full control, but 504 KB of game code is a very large amount to rewrite by hand, and every enemy
   and boss routine is a chance to get behavior subtly wrong.
2. **Translate the game code, replace the libraries.** Machine-translate the 504 KB of game code to C
   (each MIPS instruction becomes a C statement over a register structure; the game's memory image is mapped at
   its original addresses, which should work because the MiSTer's ARM is 32-bit little endian like the PS2).
   Write native replacements for the 226 library functions it calls. Behavior stays exact. The cost is that the
   game reads RenderWare structures directly, so the replacements must keep RenderWare 3.6's structure layouts.
3. **Translate the game code and RenderWare's core, replace only the hardware layer.** As option 2, but also
   translate the platform-independent part of RenderWare (math, frames, animation, skinning, stream reading), so
   the structure layouts are right by construction and the game loads its own files unchanged. Replace only:
   the PS2 driver's drawing (with our software rasterizer, reading RenderWare's geometry structures), the Sony
   libraries (files, memory card, pad, sound, threads), and the 14 COP2 operations.

## Recommendation

Option 3, with a spike first: translate the program and get as far as the title screen's loading code with
file reads replaced. That shows early whether the translation and the fixed-address memory image work on the
MiSTer. The software rasterizer from the speed test becomes the drawing back end. This is a recommendation, not
a proven route: nothing has been translated yet.

The hand analysis in [GAME_LOGIC.md](GAME_LOGIC.md) and [logic_stage_player.md](logic_stage_player.md) stays
useful under option 3: it is what makes debugging, quality-of-life changes and cheats possible.

## Music

Use the mono set (`SOUND/BGM/MO`, about 110 MB, 48 kHz 16-bit PCM) to start: it plays without decoding. The
stereo set (`BGM/ST`, about 215 MB) can replace it later.

---

Part of the [MiSTer Boomer Shooter Collection](../../../README.md).

This project was developed with the assistance of AI.
