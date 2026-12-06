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
2. A software renderer at 320x200 on the template core (terrain, meshes, billboards, the palette).
3. The rules: movers, triggers, enemies, weapons, vehicles, the campaign.

The game data is not in this repository: point the tools at the GOG installs, kept in `data/SkyNET/SKYNET/GAMEDATA` and `data/FutureShock/SHOCK/GAMEDATA` (the manuals in `manual/`).
Cheat codes of the DOS games (for the OSD Cheats page later): GARBLE turns the codes on; WILLNOTSTOP invincibility,
ARNOLD all weapons, SLUGS full ammo, SURGERY full health, SUPERUZI, ILLBEBACK next scene, NITROUS speed, ICANTSEE
viewscreen.

This project was developed with the assistance of AI.
