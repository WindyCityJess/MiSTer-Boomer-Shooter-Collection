Skilander on the MiSTer (unofficial add-on to ItsDanik's jfSW hybrid port)

Mirrors /media/fat/games/dnk/jfSW_SKILANDER/ on the SS1. Menu entry
_Other/dnk-Skilander.mgl (set name jfSW_SKILANDER).

Skilander (Hackers + Hiihtoliitto, 2024, scene.org release) is a skiing game
on "maxbuild": a JFBuild-based host whose whole game is the shipped Lua
scripts (top.lua and the level, menu and intro scripts, engine/lualibs). The
Windows host (engine\maxbuild.exe) has no public source; it was shipped with
its symbols, so Ghidra gave readable C (decompiled\), and the host here is a
clean reimplementation of it: build-tools\src\skilander.c (the program:
engine up, art, video mode, Ken's KDM sound, the 60 Hz loop that loads the
board the scripts name and calls their init() and frame()) and
build-tools\src\luabind.c (the 68 engine globals the scripts call), on
JonoF's jfbuild (the MiSTer branch under the Witchaven and TekWar ports) with
Lua 5.3.6 built in and the KDM music/wave engine of jfbuild's kenbuild
(waves.kwv, music\*.kdm). Build: build-tools\q_skilander.sh (WSL).

Files
  jfskilander             the host (jfbuild + Lua 5.3 + KDM sound), started as
                          "jfskilander -e engine/ top.lua" like the original's
                          run.bat
  danik_hybrid_launch.sh  the launch script, eduke32_env.sh its environment
  logos/SKILANDER.mhl     the start logo (the menu title)
  the game's data as shipped: *.lua, *.map, tiles000.art, palette.dat,
  waves.kwv, music/, engine/lualibs/ (the only part of engine\ needed)

Controls (build-tools\patch_skipad.py, the pad as the keys the scripts read):
  d-pad / left stick   arrow keys: steer and speed, pick in the menus
  A                    Space: jump (hold for a bigger one)
  B                    Enter: confirm, skip the story
  Start                Esc: back to the menu (in the main menu: cursor to QUIT)
  L, R                 Left Shift: sharper turns
  Select               Backspace: restart the run
The core's own Menu OK / Menu Back buttons are not used (2026-11-19): on a pad
without a MiSTer mapping Menu Back is the A button, so A was jump and Esc at
once, which threw a run back to the menu.
The original's CapsLock "flight mode" cheat has no pad key.

Runs on the SS1 (2026-11-19): story intro, menu, the tutorial level at about
20% CPU. Sound through the KDM engine with maxbuild's two volume groups
(build-tools\patch_kdmvol.py: 0 music, 1 waves) for the scripts' fades.
Rights: legal\hackerslic.txt (the game, Hackers 2024), legal\buildlic.txt
(the engine). The host is a reimplementation from the decompile, not the
original binary; ask the authors before publishing the set.

Game Controller Setup (removed 2026-11-19): the Select + Start popup menu of the
jfbuild ports (Witchaven/build-tools/misterpad/) is no longer in the builds.
WindyCityJess: button mapping is the MiSTer OSD's job; the code is kept for later
(unpatch_misterpad.py / unpatch_padnames.py take it out of a tree).

Menu Back in the main menu (2026-11-19): the scripts quit the game on Esc in
the main menu (the pad's Menu Back; QUIT is the menu's last entry), which
looked like a crash: back at the MiSTer menu with no message. menu.lua here
is changed so Esc only moves the cursor to QUIT; Enter then quits. Esc in the
level list still goes back, Esc in a run still returns to the menu.
Logo: logos/SKILANDER.png is the title lettering (tile 301) with a shadow,
made by build-tools\make_skilogo.py, then make_logo.py -> SKILANDER.mhl.
