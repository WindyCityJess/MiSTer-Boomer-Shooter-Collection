Electric Highways on the MiSTer (unofficial add-on to ItsDanik's EDuke32 hybrid port)

Mirrors /media/fat/games/dnk/EDuke32_EHIGHWAYS/ on the SS1. Menu entry
_Other/dnk-Electric Highways.mgl (set name EDuke32_EHIGHWAYS).

Electric Highways (Zykov Eddy, music by Xitilon, 2015) is a free EDuke32 game:
a surreal walk through ten short virtual-reality levels, no weapons. It was
written for the OpenGL renderer of a 2011-era EDuke32 (its textures are PNGs
through duke3d.def, its own 8-bit ART tiles are mostly black placeholders).
On the MiSTer the software renderer draws the PNGs converted to 8-bit ART
(build-tools/pack_art.py, read in through mister/ehighways_mister.def).

Files
  eduke32                 the Duke-engine build with the MiSTer patches
                          (build-tools/*.py of the Ion Fury set, plus
                          build-tools/patch_ehighways.py of this folder)
  ehighways.grpinfo       tells EDuke32 what data.grp is (checksum 0xAD3328BD)
  danik_hybrid_launch.sh  the launch script: starts the map directly
                          (-v2 -l11 -s2: the game lives in episode 2 slot 11,
                          where its music table is; the game has no engine
                          menu to start from), eduke32_env.sh its environment
  autoexec.cfg            r_hightile 0 (the PNGs come in as ART instead)
  mister/                 ehighways_mister.def + art/*.art, the packed textures
  logos/EHIGHWAYS.mhl     the start logo
  Sounds/blank.voc        the game's own is empty (0 bytes), which the sound
                          loader rejects; this is a valid 97-byte silent VOC

Game data (not staged): everything in the game's Data folder (data.grp with
the music, GAME.CON/USER.CON/DEFS.CON/SCREEN.CON, duke3d.def, TILES*.ART,
Texture/, Sounds/, scene.map). The CON files carry the three one-line fixes
of build-tools/patch_con.py (gamevars myx/myy/myz that the 2011 engine had
built in).

Controls: the game replaces the engine's menu with one of its own: a cursor
moved with the right stick (it reads the turn and look input), clicked with
B (Open). Left stick moves, A jumps, Menu button = Esc (the game's own menu
reads it). Esc opens no engine menu while this game runs; Quit from the
game's menu leaves the game (quitgame).

Engine patches this game needed (all in patch_ehighways.py, kept in the
shared engine so every set has them):
  - the "esc_key" userdef member of the game's custom engine (1 while Esc or
    the Menu button is held), and no engine menu on Esc for this game
  - the "quitgame" CON command of that engine
  - the console's character cell falls back to 8x8 when the small font's 'A'
    tile has no size (this game's ART lacks it: the engine divided by zero
    at the first video mode set; build-tools/patch_osdfont.py of Ion Fury)

Known: not yet played through on the MiSTer past the language menu (the
cursor's vertical movement needs the right stick, which the automated test
pad cannot feed through Main_MiSTer).
