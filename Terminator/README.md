# The Terminator: Future Shock and SkyNET on the MiSTer

A port in the making (WindyCityJess, with AI assistance, started 2026-12-04). The two 1996 XnGine shooters by
Bethesda have no engine source; `nautilusbits/skynet-godot` (GPL-3.0) rebuilt them in Godot 4 from the DOS
executable's tables and documents every format, but Godot cannot run on the hybrid cores' ARM (no GPU). This
folder is the hybrid port written in C from that reference, in phases:

1. **Data tools** (`tools/xntool.c`): the BSA archives, the maps, the `.3D` meshes, the `TEXTURE.NNN` banks, the WLD
   heightmaps, checked against the real game data on the PC. `xntool list|extract|extractall` works on both games'
   archives (SkyNET key `-v skynet`, Future Shock `-v fsfull`). `xntex info|bmp` decodes the texture banks (walls,
   sprites with their transparency runs, the solid colours of TEXTURE.000/001) with the palette SKYNET.COL from
   MDMDIMGS.BSA; `xnmesh info|obj` reads the meshes (frame tables, faces, texture types) and writes OBJ; `xnmap
   info|entities` walks a map's cell grid (meshes and actors, lights, billboards, the markers with the enemy starts).
   `xnwld info|pgm|layer` reads the WLD heightmaps (the 2 x 2 chunks, the height curve, the material layer) and writes PGMs.
   All five checked on both games' data on 2026-12-04 (mission 1's canyon shows in the WLD.210 heights). Build: `gcc -O2 -o xntool xntool.c` (the same for the others).
2. **The engine** (`engine/`, started 2026-12-06): `xnengine`, C on the hybrid library (`Hybrid_MiSTer/hps`), 8-bit 320x200 in the game's palette. Data loaders (`data.c`: BSA, palettes and HAZE.000, TEXTURE banks, .3D meshes, MAP, WLD with the DOS material passes), a software renderer (`render.c`: the textured terrain, the meshes, the sprites, the stars, a 16-bit 1/z buffer, the DOS depth cue through HAZE.000, RENDER DETAIL HIGH's far clip), the soldier on foot (`game.c`: DOS speeds, gravity, jump, the floor of the terrain and of the meshes). Runs on the jfSW core as the sets `jfSW_SKYNET` and `jfSW_FSHOCK` (menu entries `_Other/dnk-Terminator SkyNET.mgl`, `dnk-Terminator Future Shock.mgl`; the data in each set's `GAMEDATA/`). On the SS1: SkyNET MAP.210 8.5 ms a frame, Future Shock MAP.010 10.1 ms. `build_host.sh` (the PC: `xnhost -shot` pictures, `-bench` timings), `build_mister.sh` (the ARM). The rules follow nautilusbits/skynet-sdl (MIT, C#), whose docs/ describe every format and the DOS game logic.
3. The rules: movers, triggers, enemies, weapons, vehicles, the campaign.

The game data is not in this repository: point the tools at the GOG installs, kept in `data/SkyNET/SKYNET/GAMEDATA` and `data/FutureShock/SHOCK/GAMEDATA` (the manuals in `manual/`).
Cheat codes of the DOS games (for the OSD Cheats page later): GARBLE turns the codes on; WILLNOTSTOP invincibility,
ARNOLD all weapons, SLUGS full ammo, SURGERY full health, SUPERUZI, ILLBEBACK next scene, NITROUS speed, ICANTSEE
viewscreen.

This project was developed with the assistance of AI.
