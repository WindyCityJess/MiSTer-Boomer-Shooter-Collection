# Turok core: status (2026-11-29, evening)

Scaffolded with `hybrid/new_core.sh Turok "Turok - Dinosaur Hunter"`. Game source: colbyshores/turok-port
(master, da8f3ae); the engine with the MiSTer work is in this repository as `turok/` (moved in from the fork WindyCityJess/turok-port on 2026-11-30; edit it here).

Done (PC, cross compiler only; nothing has run on a MiSTer yet):
- All 77 game files and 13 port files compile for ARMv7 hard-float (`tools/build_game_arm.sh`; the WSL
  crosstool-NG gcc 14 of this PC, no Docker).
- Renderer: `mister/gfx_soft.cpp`, a software rasterizer behind Fast3D's `GfxRenderingAPI`: the GL backend's
  fragment shader on the CPU (two-cycle colour combiner, fog, texture edge / threshold / noise alpha, grayscale,
  blur, decal offset, source-alpha and modulate blending, nearest / bilinear / three-point sampling, the N64 wrap
  modes), perspective-correct, 320x240. `mister/softtest.cpp` draws known triangles on the PC
  (`tools/build_mister.sh <tree> <out> host`): texture, shading, blending, fog, decal and perspective verified.
- Window manager: `mister/gfx_mister.cpp` over the hybrid SDL2 (the RGB565 window surface presented per field,
  SDL_MISTER_DIRECT; joystick, keyboard, mouse with gfx_sdl2.cpp's bindings; the pad's buttons found by name in
  MISTER_HYBRID_JN, so the game runs on any hybrid core).
- The whole game links for the MiSTer: `tools/build_mister.sh` -> `turok` (3.5 MB, glibc <= 2.27, the MiSTer has
  2.31) + `turok.sym` + `mh_message`. Builds: e0c4cc14 (19:40), 1a8ca143 (19:45, the MISTER_HYBRID_JN button lookup; staged in games/dnk/jfSW_TUROK).
- A test set on the jfSW core while the Turok core has no bitstream: `games/dnk/jfSW_TUROK/` (launcher with the
  ROM check on the purple screen, switches) and `dnk-Turok.mgl`. The ROM (baserom.us.v12.z64, USA v1.2) goes in
  the set folder; the launcher exports it as TUROK_ROM.

Not done:
- Run on the SS1: install the set (at MENU), the ROM, play; read logs/dnk/jfSW_TUROK/turok.log (the frame
  pacing and the rasterizer's triangle/pixel counts every 300 frames). Expect it slow at first: the shading is
  generic float code; the fast paths (fixed point, NEON, specialised combiners) come after the first measurement.
- Audio: upstream's build needs `turoksnd/abi/*.c` (the N64 libaudio of the leaked source), not in the
  repository. `port/src/audio_lib_stub.c` (silence) is linked. See NOTES.md on turoksnd/abi.
- OSD: `CONF_STR` of core/Turok.sv (cheats, HUD rows), logos, the launch script's GAME lines for the own core.
- FPGA core (`core/build_core.sh`) needs Quartus; not built here.
