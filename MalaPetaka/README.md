# Mala Petaka: no MiSTer port (2026-12-01)

Mala Petaka (Sanditio Bayu and Hellforge Studios, September 2025) is a GZDoom game: `malapetaka.ipk3`
(241 MB, 312 MB unpacked: 8,342 files, 7,209 PNG textures, 27 map WADs up to 9 MB each, 34 ZScript
files) with its engine next to it: `MalaPetaka.exe` is Griddle, Waffle Iron Studios' GZDoom fork
(GPL-3.0, GitHub Waffle-Iron-Studios/Griddle; `griddle.pk3` is its base data), with `zmusic.dll`,
`openal32.dll`, the sound fonts and FM banks. Its ZScript declares `version "4.14.0"`, and the game uses
Griddle's own level flags and save handling, so it needs Griddle, not plain GZDoom.

Why there is no hybrid port of it here:

- GZDoom 4.x draws the picture through OpenGL 3.3 or Vulkan, even when the classic software renderer is
  chosen; the pure-SDL output of the old ZDoom is gone (LZDoom, which kept it, stops at ZScript 3.x and
  cannot load a 4.14 game). Griddle goes further: its README lists "Software Mode is disabled" and, taken
  from vkDoom, "Removal of OpenGL ES Backend". The MiSTer's ARM has no GPU and the hybrid cores have no
  OpenGL. A port would mean writing a software presentation path into Griddle first, and putting the
  software renderer back.
- ZScript is interpreted on ARM (the JIT is x86-64 only); a game of this size in ZScript menus, HUD and
  actors would run its logic several times slower than on a PC.
- The MiSTer has 512 MB of RAM for everything; a 312 MB game of high-resolution PNG textures and 9 MB maps
  is beyond what the 800 MHz Cortex-A9 can hold and draw at any frame rate worth playing. Doom itself is
  fine here (CrispyDoom); a 2025 GZDoom game is a different class of load.

What could change this: a GZDoom software-output backend and a much smaller game. For Mala Petaka the
answer is the PC.

Developed with the assistance of AI.
