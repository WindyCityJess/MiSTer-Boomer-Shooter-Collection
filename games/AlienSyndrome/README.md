# Alien Syndrome

A native MiSTer (SuperStation one) port of the 3D remake of Alien Syndrome from *Sega Classics Collection*
(PlayStation 2, SLUS-21009; in Japan *Sega Ages 2500 Series Vol. 14*).

**Status: all seven stages and their bosses are playable from the title to an ending; all seven stages, their
bosses and the screens around them have been compared with the original running in an emulator and corrected
(`docs/compare_original.md`), as have the escape and ending scenes, the staff roll, two players, the opening and
the sound (which sample is asked for when; and the original's output, recorded from the emulator, measured
against the port's mix: levels, pitch, the music's loop, no left / right placement; no person has listened to it
yet).** On the MiSTer's Pinedra GPU core, at 640x480
from the game's camera: the game's title and menus (PRESS START BUTTON; MAIN MENU with 1PLAYER, 2PLAYERS, OPTIONS,
RANKING; the difficulty; PLAYER SELECT between Ricky and Marie; a pause menu; CONTINUE? with its count down;
the result screen with name entry for the stage records, and the HI-SCORE! name entry for the TOTAL SCORE table
at a game over and on the last stage's score screen; all of them rebuilt from pictures of the original and the
game's own panel pieces; the STORY / STAGE ATTACK choice (one player, before the difficulty) shows once the game
has been finished, RETRO once it has been finished on NORMAL or HARD, and STAGE ATTACK offers the stages cleared
on the chosen difficulty, as in the original; `AS_UNLOCK=1` opens all of it), both players with their guns, upper-body
animations and options, all seven weapons, the option attack, doors, items, prisoners and their capsules, hit
points, lives, the time limit, the prisoner quota, the exit, sound effects and music. Stage 1 has its slimes and
its boss room with the boss, its rings, walkers and bombs; stage 2 has its humans and nests, and its boss in two
forms (the floating body with mortar, parasite, cannon and eye, then the one that comes out of it); stage 3 has
its frogs (the hoppers, the spitters and the ones that leap out of the pits) and its boss, the eight-legged
walker with its flying eyes, Maggots and eggs; stage 4 has its caterpillars and their nests, and its boss with
machine guns, the wide laser, homing beams and the spark bomb; stage 5 has its spitters (the runners that
come out of the floor and the hidden shell throwers) and its boss, which rises out of holes in the floor with
its flame breath and fireballs among ten worms; stage 6 has its twists and crows, and its boss, which jumps
about the room, vomits and drops helpers, with two weak points; stage 7 is the last boss alone, with its energy
balls and its flame. A cleared stage leads to the next, the last to an ending; game over offers a continue, and
the ranking, the options and the unlocked extras are kept in a save file behind the original's save screens. The map terminals show the stage map with the prisoners still to rescue. The rules and
numbers are the game's own, read from its program (`docs/`). The HUD is built from the game's own sheet (frames,
life bar, timer digits, prisoner gauge, boss gauge), laid out after screenshots and a two-player video of the
PlayStation 2 game; so are the map overlay, the "GO TO THE EXIT" message and the result screen, whose bonuses
and clear rank (S to D) are the game's own rules. The
shape changes of the models that have them (the first boss's pulse and its hatching blobs, the second boss's
eyelid, mortar head and base, the stage 2 nests, the back of the stage 6 boss, the last boss's face) are played
from the game's delta-morph data (`docs/format_dmorph.md`). The game's demos are played from its own cameras and
models (`docs/logic_demos.md`): the opening scene with its story text before the title (and again when the title
is left alone for three minutes; any button ends it), the approach to each stage in space with its
title and message, the start of the stage (its shots dissolve into each other), the boss coming, the boss beaten,
the escape as the ship blows up, and after the last boss the two ending scenes and the staff roll (the crowd shot of the ending runs at about 50 frames a second on the MiSTer,
the rest at 60). The pad
rumbles when a player is hurt and with the demos' shakes. As in the
game, Start skips the scenes in space and the staff roll, not the others. The effects a player sees all the time follow the
game's effect code (`docs/logic_effects.md`) and use its pictures: the muzzle flash, a shot's streaks on a wall,
the blood of a hit, the three ways an enemy dies (a fountain, trails, or bursting into chunks that bounce and
bleed), the blood decals left on the floor, the explosion, a player's hit. The grenade's blue blast and smoke, the
laser's and the missile's own effects are in too (on the MiSTer the blast is drawn with fewer layers than the
game's eight, because screen-filling layers are what its GPU is slow at; the bosses' death demos are drawn lighter
there too, with fewer and smaller smoke and blood sprites, `AS_FULLFX=1` for the full effects). The flame's puffs, the fireball's arc and
trail, a rescue's blue beam, the weapon change, the healing and the two timed pickups use the game's pictures,
counts and colors too; where the game draws line strands whose motion was not read (the last four), the paths are
the port's. Of the bosses' effect kinds the port has the rays, the blood
fountain and the smoke bursts of their last scenes, the escaping ship's rays and the enemies' shot with its
trail; their attacks are drawn with the pictures and colors the boss write-ups name (splats for flames,
fireballs, vomit and puddles; the ball for the spark bomb; the smoke for the last boss's balls), but as single
sprites where the game uses ribbons, rings and many-sprite trails. Only what a
room needs stays loaded: a boss's models come with its room and go with the stage, so the program's memory stays
level through a whole game (measured: about 113 MB on the PC build through two rounds of all stages, against a
rise to 139 MB before). The original's save screens are there too (`pinedra/as_save.h`): its CAUTION panel with
the game's own message pictures when the program starts ("Now loading ..."; with no save yet the original's
question for a blank memory card, YES / NO, then "NOW formatting ..." and "Now creating a save file ..."), after
the OPTIONS screen and when a game ends ("Now saving ..."), at the original's places and times. The "memory card"
is one file, `as_save.txt`, in the data folder: the options (sound, vibration), the ranking tables, the
cleared-game extras and the top score, with the game's own checksum. An older `hiscore.txt` / `unlock.txt` is read
once and carried over. Answering NO keeps nothing, as on the console, and the question comes again at the next
save point. `AS_NOSAVESCREENS=1` leaves the panels out (the file is still read and written). Not there: the
panels for a missing, full or damaged card (they cannot happen here). The save also holds the original's stage
records (STAGE SCORE, CLEAR TIME, kills and highest combo for each of the first six stages and each difficulty,
with the default tables of the original); a stage's result asks for a name when a record is made, and the RANKING
screen shows them (L / R, the fire stick left / right or Select change the kind, left / right the stage; the rows
slide in after every change). STAGE ATTACK ends after its one stage, has no CONTINUE and lets nobody join, as in
the original. The save also keeps which stages have been cleared on which difficulty (the original's locks).

Checked by machine, not by a person: a test autopilot (`AS_AUTOPILOT=1`, `pinedra/as_auto.h`) has played every
stage from its start to its exit and beaten every boss through the game's own rules, on to the ending, the staff
roll and back to the title (with damage and the time limit switched off and its shots made stronger, so this
shows the game can be finished, not that it is fair); every boss beaten in scripted runs; the HUD against published screenshots
of the PlayStation 2 game; the mixed sound measured (it plays, with next to no clipping); on the MiSTer a
scripted virtual pad started the game from the title, walked, fired with the right stick and scored.

Compared with the original (`docs/compare_original.md`): the original game was run in PCSX2 and driven and
measured through its memory (no keys sent), frame for frame beside the port. For stage 1 and its boss the
walking speed, the clock, the damage and its timing, the rescue chain, the boss's hit points and the result's
bonuses were the same; eleven things differed and were changed, among them the rooms' brightness (the port was
1.7 times too bright), the shine of the slimes and the armor (RenderWare material effects, now drawn), the
continue (the game goes on in place), the start of a stage (the player sets the time bomb; THE TIME BOMB IS
SET !), the camera of the boss fight, and every menu. Stages 2 to 7 went through the same procedure: the
see-through grating and glass floors, the timing of the stage start, several boss demo effects, two wrongly
assembled models and the last stage's score screen were corrected. Then the escape and ending scenes, the staff
roll, two players and the sound requests (the original's sound calls were logged; the emulator stayed muted), and
last what was still listed as different: the rescue's gift word and glow, GO TO THE EXIT, CAUTION! and HURRY UP!
with the siren and the spoken count, the time over, 2PLAYERS offered only with a second pad, NOW LOADING, the
boss fights' camera rule and the game's view angle, the bosses' looping sounds and the opening. What still
differs is listed in the document. Last, the original's save screens were rebuilt, and its real sound was
recorded (the emulator's own output, nothing else) and measured against the port's: the levels, the pitch and the
music's loop agree; three jingles that had never played in the port (mono files) now do, and one sound (0x2F) is
played as the game puts it out. A further pass went through what the document still listed as left: the gift
words and the rescue's effects, the fade lengths, the logo, the staff roll's font, the stage 6 boss's timing, the
escape's debris and the stage records were read from the game's code or run again in the original and changed
(none of this has been tried on the MiSTer yet). Two more passes emptied the document's list of what was left:
the last missing boss effects, the name entries and the menus with their locks, the boss gauge, the logo and the
staff roll set against pictures, the stage 2 boss's second form run at its normal speed; what remains is left out
on purpose (the company logos, the card failure panels, the MiSTer's lighter effects) or named there with its
reason. Nobody has yet played it by hand or listened to it.

You need your own copy of the game disc. No game data is in this repository.

## This folder

| Path | What |
|---|---|
| `build-tools/fbc_list.py` | lists and unpacks the game's `.FBC` containers |
| `build-tools/rw_dump.py` | prints the chunk tree of a RenderWare file |
| `build-tools/rwps2.py` | reads the RenderWare (PS2) textures, models and stage worlds; writes PNG and OBJ |
| `build-tools/rw_preview.py` | renders a preview picture of a stage or model (PC only, needs numpy and Pillow) |
| `build-tools/vag2wav.py` | converts the `.vag` sound effects to `.wav` |
| `build-tools/bin2iso.py` | converts a raw `.bin` CD image to a mountable `.iso` |
| `build-tools/elf_table.py`, `lib_boundary.py`, `opcode_stats.py` | read tables from, and measure, the game program |
| `build-tools/ghidra/`, `build-tools/annotate_decomp.py` | Ghidra scripts and the annotator that produce the readable listing |
| `build-tools/rw2bench.py`, `build-tools/bench/` | the software rendering speed test and its scene exporter |
| `build-tools/rwchar.py` | reads a model (skinned character, or rigid parts such as doors and guns) and its animations; packs them for the port |
| `build-tools/rwcoll.py` | packs a stage's wall and floor collision worlds for the port |
| `build-tools/stagetab.py` | writes a stage's tables from the game program: start point, items, prisoners, doors, trigger boxes, enemy paths |
| `build-tools/make_port_data.py` | makes all data files of the port with the tools above |
| `build-tools/make_thumbnail.py` | makes the launcher picture from a screenshot and the game's title logo |
| `pinedra/as_view.c`, `pinedra/as_enemy.h`, `pinedra/as_boss.h`, `pinedra/build.sh` | the port's program for the Pinedra GPU core (the game; the stages' enemies; the boss), and its build |
| `pinedra/run.sh`, `pinedra/install_on_ss1.sh` | the launcher's run script and the installer of the menu entry |
| `games/dnk/AlienSyndrome_PND/as_view` | the built program (ARM) |
| `docs/FORMATS.md` | the file formats, as worked out so far |
| `docs/GAME_LOGIC.md`, `docs/logic_stage_player.md`, `docs/logic_stage_player_2.md`, `docs/logic_weapons.md`, `docs/logic_enemies_stage0.md`, `docs/logic_boss00.md`, `docs/logic_enemies_stage1.md`, `docs/symbols.tsv` | how the game works, from the disassembly |
| `docs/PORT_APPROACH.md` | measurements and the plan for the port |
| `docs/compare_original.md` | the port compared with the original running: method, what matched, what was changed, what is still open |
| `pinedra/as_matfx.h`, `pinedra/as_menu.h` | the models' material effects (second texture, environment map); the title, menus, result screen and ranking |
| `pinedra/as_save.h` | the save file (`as_save.txt` in the data folder) and the original's save screens |
| `data/` | the game data, disc images and all converted output (not on GitHub) |

## Getting the data

1. Copy the disc's `AS` folder to `data/AS`.
2. `python build-tools/fbc_list.py -s -x data/unpacked data/AS/DATA/AS`
3. `python build-tools/vag2wav.py data/sounds data/unpacked`

## The Pinedra entry

Needs the Pinedra GPU core and Pinedra Collection on the MiSTer.

1. `python build-tools/make_port_data.py data/unpacked data/AS/AS.ELF data/port 0`, and the same with `1` to
   `6`, make every data file of the port for the seven stages (about 290 MB, most of it music: the stages and boss rooms
   with their collision and tables, players, weapons, options, doors, items, prisoners, enemies, bosses, font,
   logo, sound effects).
2. Copy `games/dnk/AlienSyndrome_PND/as_view`, `pinedra/run.sh`, `pinedra/install_on_ss1.sh`, everything in
   `data/port` and the launcher picture `alien_syndrome.png` to one folder on the MiSTer and run
   `sh install_on_ss1.sh` there. The entry is **Alien Syndrome (Pinedra)** in Pinedra Collection's menu folder.

| Pad | Does |
|---|---|
| Left stick, d-pad | move (the d-pad always runs; a light push of the stick walks) |
| Right stick | fire in its direction |
| A / B | fire the way the player faces / fire without turning |
| R | the option attack, when an option is in stock |
| L / R on the RANKING screen | the previous / next kind of table (the game's L1 / R1; the right stick left / right and Select also work); stick left / right the stage, up / down the difficulty, B leaves |
| Up / down, A, B in a HI-SCORE! name entry | the letter before / the next letter, take the letter (on END: finish), step back |
| Start on the second pad | player 2 joins |
| Left / right, then A, R or Start, on a save panel's YES / NO | choose and confirm (the busy panels take no input) |
| Start + Select, 2 seconds | back to the menu |

`build.sh host` makes a PC build (keys in `as_view.c`) for checking the picture; `AS_SCRIPT` and `AS_SHOTAT`
run a scripted test with screenshots.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md).

This project was developed with the assistance of AI.
