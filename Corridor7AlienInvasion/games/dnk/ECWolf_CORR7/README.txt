Corridor 7: Alien Invasion on the MiSTer (unofficial add-on to ItsDanik's ECWolf_MiSTer)

Mirrors /media/fat/games/dnk/ECWolf_CORR7/ on the SS1. The game runs on the
ECWolf (Wolfenstein 3D) core through the menu entry _Other/dnk-Corridor 7.mgl
(set name ECWolf_CORR7). The core's launcher (danik_hybrid_ports.sh) runs this
folder's danik_hybrid_launch.sh, a copy of the ECWolf set's with the program,
log, lock and data names changed.

ec7wolf is EC7Wolf (https://github.com/jeddhor/EC7Wolf, 1.0-beta304), the
Corridor 7 source port built on ECWolf, cross-built for the MiSTer against the
hybrid core's SDL2 drivers (the static SDL2/SDL2_mixer/SDL2_net of
EDuke32_MiSTer's toolchain) with the software renderer only:
  build-tools/build_ec7.sh          the whole build (WSL ~/ionfury/EC7Wolf)
  build-tools/patch_ec7mister.py    ItsDanik's video hunks for the core
                                    (8-bit window surface, no SDL renderer,
                                    the core's modes 320x200..640x240, no
                                    fullscreen, 4:3 clean factors, line-
                                    buffered log)
  build-tools/patch_ec7module.py    the game's own MiSTer module (src/mister/,
                                    after ItsDanik's ecwolf, 2026-11-17 late):
                                    the OSD Resolution option (320/640 x
                                    200/240) read at start and followed while
                                    the game runs, the logo and "Loading..."
                                    on the core's loader screen (MH_PickGame),
                                    the core's Menu OK / Back buttons in the
                                    menus, the launcher's exit codes
Not carried over: frame pacing to the core's field rate, the OSD Cheats page,
the FM chip in the core, the 240-line HUD margin.
Rumble (added 2026-11-17, same patch script): a short pulse on every shot
(A_C7GunAttack, the Corridor 7 weapons' own attack), a stronger one on a fired
missile and on damage taken, through the hybrid library's MH_Rumble() that the
core's static SDL2 exports; the log says "mister: rumble 0/150 for 110 ms: a
pad with rumble" on the first shot when a pad that can rumble (the 8BitDo Pro 2
in D-input mode) is attached. Confirmed that evening with the real pad
(binary md5 34bf9bc9eb2a).

Game data (not in the zip; from the Corridor 7 CD, the CORR7CD folder):
AUDIOHED.CO7 AUDIOT.CO7 AUDIOMUS.CO7 GFXTILES.CO7 GFXINFOV.CO7 MAPTEMP.CO7
VGADICT.CO7 VGAGRAPH.CO7 VGAHEAD.CO7 SEQONE/SEQTHREE/SEQFOUR.CO7 and CORR7CD.EXE
(exactly 250,776 bytes: the palette is read out of it). The launcher runs
ec7wolf --data CO7 in this folder; settings in ec7wolf.cfg (started from the
ECWolf set's), saves in saves/, the log in /media/fat/logs/dnk/ECWolf_CORR7/.

Keyboard: arrows turn and move, Ctrl fire, Space open, Shift run, Esc menu,
Enter OK. Pad (ec7wolf.cfg, the hybrid SDL joystick in the core's jn order
R,B,A,Y,X,L,Select,Start = buttons 0..7): left stick moves and strafes, right
stick turns, R fire, B open, A drop mine, Y/X next/previous weapon, L run,
Select map, Start menu. Set on 2026-11-17; the hybrid library reported the
real pad (2dc8:6006) in that evening's session, bindings still to be confirmed
by play.

Logo: logos/CORR7.mhl, lettering only (logos/CORR7.png is the source; the
game's title picture can replace it). It shows on the loader screen since the
MiSTer module (before, the game never asked the core for it).
Start (the core's Menu button, joystick button 7): the game only routed SDL's controller Start to
the menu, and the hybrid pad is a plain SDL joystick; a bt_esc bound in ec7wolf.cfg is dropped by
the input finalization, and a bt_esc set while reading the raw buttons was read as "held" (they are
polled once before the tic clears its command, and the command sample is rebuilt every tic while the
menu check runs once a frame). patch_ec7text.py keeps the press (IN_MiSTerMenuPressed) until the menu
check in CheckKeys consumes it. Verified 2026-11-19 01:55 (ec7wolf 02a737d2); button 7 is no longer
a bindable button. EC7_PADLOG=1 in the environment logs the raw buttons and the menu request.
