# Corridor 8: replacing the DOOM leftovers

**Done 2026-11-17** (`build-toolseplace_doom.py`): title picture, status bar, menu
background, all 67 sounds (Freedoom), the trooper enemies (now the game's own probe drone,
ENEMY2) and the weapon views (now the game's own laser guns via corr7.ini). Nothing of id
Software's is drawn any more; the font tile 3828 is the game's. Better enemy art than the
probe for every alien would need new sprites (ideas 5).

**Done 2026-12-14** (`build-tools/replace_doom_fx.py`, run on the set folder after
`replace_doom.py`): the DOOM pictures still left in tiles015 are gone, replaced by the
prototype's own art from `Misc Corridor 8 Tiles` (every tile there is one of the game's own
ART tiles). Bullet puffs 3932-3935 = the game's sparks and smoke (1531-1535); the energy
projectile 3936 = a small missile blast (1545); the explosion 3937-3941 = the MBLAST
blasts and smoke (1540, 1541, 1543, 1536, 1537) instead of the imp fireball; the teleport
3951-3960 = the game's smoke turned blue-white instead of DOOM's green fog; the status bar
digits and % 4007-4017 = new steel-colored digits. corr7.ini: weapon 7 "BFG9000" is now
"Plasma Cannon", and weapons 8-10 hold the G laser gun (they pointed at the blanked DOOM
rocket launcher). Still only placeholders, not DOOM: every enemy is the probe drone.

What the 1996 prototype borrows from DOOM (confirmed in the running port and in
the design write-up `Documents\Corridor 8.docx`, which is the fan-site article
that came with Les Bird's release):

| Leftover | Where | Tiles / files |
|---|---|---|
| Title picture (Ultimate DOOM logo + marine) | title screen | `TITLEPIC` = tile 3829 in `names.h` |
| Status bar (ammo / health / frag / armor, arms panel) | HUD | the tiles drawn by `corr7eff.c` / `corr7gfx.c` (status bar block after 3829) |
| Pistol = DOOM chaingun, most weapons = chaingun / rocket launcher sprites | first-person weapons | `corr7wep.c` weapon table (`weaponData`), tiles in TILES001-003 |
| Enemies = possessed troopers (all frames: walk, fire, death) | actors | the actor tables in `corr7act.c` |
| Sounds (`ds*.wav`, 67 files) | everything | `wavs/` |

The prototype's own finished art, which should stay: the wall and door tiles
(Corridor 7 style), the Allied symbol (two-headed eagle in a circle), the
"AREA 81 TOP SECRET RESEARCH FACILITY" sign, the menu screens (Choose a Side /
Mission / Difficulty / Character), the shotgun and the laser gun sprites, the
missile bay. Flashing "ART FILE" walls are deliberate placeholders for walls
never drawn.

## Ideas, cheapest first

1. **Downloaded images.** %USERPROFILE%\Desktop\EDUKE32\Corridor8GalacticWars\Assets\images
2. **Freedoom (BSD-3) as drop-in placeholders.** Freedoom's sprites, status bar,
   weapons and sounds use DOOM's names, frame counts and sizes, so they slot into
   the same tile numbers and the same `ds*.wav` names with no code change. This
   removes every id Software asset in one pass and keeps the game licensable.
   Convert with the Build `EDITART`-style importers (or `kextract`/`art` tools)
   from the Freedoom WAD lumps (`TITLEPIC`, `STBAR`, `STARMS`, `CHGG*`, `MISG*`,
   `POSS*`, `DS*`). https://freedoom.github.io/ (BSD 3-clause).
3. **Title screen from the design documents.** The scanned packet
   (`Documents\c8doc1a-3a.pdf`, extracted pages in the scratchpad) has strong
   black-and-white comic art: the armored Allied marine with the shoulder
   insignia (c8doc3a p2), two alien warriors on a planet surface (c8doc3a p1),
   the horned Axis boss (c8doc3a p5), alien minions (c8doc3a p14), a character
   sheet (c8doc2a p8). Colorizing the marine-plus-aliens pair over a starfield
   with the game's own "CORRIDOR 8 / GALACTIC WARS" lettering (already made for
   the MiSTer logo, `build-tools\CORR8_logo_source.png`) gives a period-correct
   320x200 title picture. **Caution (2026-12-14):** most of these sketches are
   not Capstone's art. They are signed by other artists (Kevin Long, Kevin
   Siembieda, one dated '90, another '92, years before this game) and look like
   published RPG book art that the designers pasted in as reference; the packet
   itself says "do not copy design". Use them only as loose inspiration, never
   traced or colorized; the page numbers above are also off (c8doc3a p2 is the
   reptile bounty hunter).
4. **Side-select and mission screens from the same sketches**: the Allied marine
   for "Allied", the horned boss for "Axis"; the design document also planned a
   player-selectable boss character per side, which the sketches cover.
5. **Status bar**: a Corridor 7 style bar (the prequel's grey/blue metal HUD) is
   the design intent ("Icon Bar/HUD" pages of the packet). Draw a new 320x32
   bar with the game's own palette; the fields (ammo, health, frags, armor,
   per-weapon ammo column) are fixed by `corr7eff.c`, so only the picture needs
   to change.
6. **Weapons and enemies**: the shotgun and the laser gun are original and set
   the style (spiked, chunky, dark metal). New pistol/chaingun/launcher sprites
   in that style, and enemies based on the alien minion sketches. Until drawn,
   Freedoom's (idea 1) keep the game playable without id's art.
7. **Online (brief look, 2026-11-17)**: Spriters Resource has a rip of the
   prototype's own sprites (https://www.spriters-resource.com/ms_dos/corridor8,
   "all of the graphics in the source code", Doom sprites excluded; palette
   approximate) which confirms what is original; it adds nothing we do not have
   in `Assets\TILES*.ART`. OpenGameArt sci-fi packs (ansimuz's cyberpunk
   corridor set, CC0 Kenney packs) are usable for extra wall and prop tiles but
   are modern pixel-art styles, not a match for 1996 Build art. The EC7Wolf
   project (Corridor 7 on ECWolf, https://github.com/jeddhor/EC7Wolf) ships no
   art; Corridor 7's own assets are still copyrighted, so they are not a source.

## Tile bookkeeping

`names.h` has 80 defines; `TITLEPIC` (3829) is the only DOOM picture named.
The status bar, weapon and enemy tiles are addressed by number in the game
tables, so a replacement pass should keep tile numbers and sizes and only swap
the pixels (EDITART.EXE in `Assets\` or a script over the ART format).
