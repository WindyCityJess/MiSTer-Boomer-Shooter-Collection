Corridor 8: Galactic Wars on the MiSTer (unofficial add-on to ItsDanik's jfSW_MiSTer)

Mirrors /media/fat/games/dnk/jfSW_CORR8/ on the SS1. The game runs on the
jfSW (Shadow Warrior) core through the menu entry _Other/dnk-Corridor 8.mgl
(set name jfSW_CORR8), the way Witchaven, Witchaven II and TekWar do.

What it is: Capstone's unfinished 1996 prototype (source and assets released by
Les Bird). The prototype uses DOOM art and sounds as placeholders: the title
picture, the status bar, most weapon sprites, the enemies and every ds*.wav.
Its own finished art is the wall and door tiles, the Allied symbol, signs and
the menu screens. Ten maps (ablev1..10), menus Choose a Side / Mission /
Difficulty / Character, all weapons from the start, unlimited ammo cheat on by
default in the prototype (the game's own debug setting, left as is).

jfcorr8 is the prototype's game modules (the newest upper-case set; the build
renames the source's Corridor 7 file names to corr8*.c)
on JonoF's jfwhaven tree (its MiSTer branches of the Build engine and sound
library). The port's transformations are scripts, run on fresh copies of the
DOS sources by build-tools/q_c8full.sh (WSL ~/ionfury/tier2/jfcorr8):
  build-tools/c8/port_c8.py    DOS-isms, the engine API, the pad and rumble
                               hooks (WEP_shootWeapon, ACT_damageActor), the
                               debug overlay behind C8DEBUG=1
  build-tools/c8/c8port.c/.h   the port's main: ExtInit from app_main, the
                               screen mode the OSD says, events pumped on every
                               nextpage(), the pad (c8_padkeys), editor stubs
  build-tools/c8/sosemu.c, sos.h  the HMI SOS digital sound and timer emulated
                               on jfaudiolib (NetNow and memcheck stubbed)
  build-tools/patch_cheats.py  the core's OSD Cheats page (God Mode, No
                               Clipping, Give All, Next Level)
  build-tools/patch_rumble.py, patch_padkeys.py, patch_osdres.py, patch_wide.py
                               the engine's MiSTer patches shared with the other
                               jfSW ports (applied to the jfwhaven tree first by
                               q_padkeys.sh; q_c8full.sh copies that tree)

Pad: left stick moves and strafes, right stick turns and looks, d-pad = arrow
keys, R fire, B jump, A use (and Menu OK), L run, Y crouch, X strafe,
Select map, Start = Esc (the game's menu). Rumble on every shot and on damage.
L4 = quick save (F6), R4 = quick load (F9): the back buttons of an 8BitDo pad in
D-input mode (2026-12-09).

Game data (in this folder, lower-case): tiles000-015.art, palette.dat,
lookup.dat, tables.dat, names.h, the ablev*.map files, corr8.ini, capfil.txt,
the ds*.wav sounds in wavs/ and next to them, logo.smk. Settings and saves are
written to config/ and saves/ next to the data.

Logo: logos/CORR8.mhl, from build-tools/CORR8_logo_source.png (440x200).

DOOM placeholders replaced (2026-11-17, build-tools/replace_doom.py on the
original ART, kept out of the set): the title picture (tile 3829) is the game's
own lettering on a starfield; the status bar (3830) a plain metal bar with the
same fields; the menu background (3831) a starfield; the enemies that were
DOOM's troopers (HUMAN1 3832-3882, ENEMY1 3883-3931) are now the game's own
probe drone frames (ENEMY2 1786-1815), role by role; the weapons that showed
DOOM's chaingun and rocket launcher point in corr8.ini to the game's own laser
guns (Pistol and Chain Gun -> GGG 1295-1304, Missile Launcher and BFG -> G
1305-1307; the shotguns already used the M12 rifle); the DOOM gun tiles
(3942-3950) are blanked; the 67 ds*.wav sounds are Freedoom 0.13.0's (BSD
3-clause, FREEDOOM-COPYING.txt). Left as it was: the font (3828) and the
Allied/Axis menu art, which are the game's own. The sheets of the game's
original sprites in Assets/images (WindyCityJess, from Spriters Resource) confirm which
tiles are Capstone's. No music (the prototype has none); the
Smacker logo plays through the engine's player.

2026-11-17 (late): the status bar (tile 3830, build-tools/replace_doom.py) is
redrawn so its labels sit under the three numbers the game prints on it
(corr8plr.c: 14x16 digits centred on line 180, strings centred on x 23 ammo,
73 health, 123 aliens left): AMMO / HEALTH / ALIENS cells, a plain panel on the
right. Engine text in the 640-wide modes is drawn two pixels a column
(build-tools/patch_text.py).

2026-11-17 (late): the title picture's subtitle reads "1996 PROTOTYPE" only
(the "MiSTer PORT" part is gone, WindyCityJess's request): build-tools/make_title.py
repaints the line of CORR8_title_source.misterport.png (the picture as it was)
and writes tile 3829 into tiles015.art; CORR8_title_source.png is the result.

2026-11-18: Options > Controller Options > Joysticks is a real page now
(build-tools/patch_c8joy.py; the prototype left it a stub): INVERT LOOK flips
the right stick's up/down, kept in corr8.ini under [MISTER]. WindyCityJess's crashes
in the options menus (exit 139 on entering Controller Options, and after
flipping through menus then starting a campaign) are under investigation: the
key-name lookup is bounds-checked (patch_c8menu.py), the launcher raises
the core-dump limit for the next crash, and a -O0 build with symbols behaved
differently (the left stick opened the menu), which points at uninitialized
state rather than that lookup.

Crash fixed (2026-11-18): the exit-code-139 crashes in the options menus and
in play came from the use key (the pad's A, which is also the menu's OK; the
game keeps running its frame behind the menus): PLR_useCheck() tested
EFF_operatableSector(-1) when nothing was near, which read sectorPtr[-1].
The DOS game got garbage there, the port a segfault, not every time.
build-tools/patch_c8use.py skips -1 and makes the sector test refuse any
number outside the map. Found with build-tools/patch_c8crash.py: the game
now prints a raw backtrace to its log on a crash (the MiSTer writes no core
files); symbolize with arm-linux-gnueabihf-addr2line against the unstripped
build (the release is built with -funwind-tables for that).

2026-11-19: A and B swapped on the pad: A jumps, B uses/opens, as the core's OSD "Define jfSW buttons"
labels them and as Duke Nukem 3D, Shadow Warrior and the other Build games on the MiSTer do
(Gamepad_Mapping.xlsx, recommendation 1). The rest of the layout is unchanged.

Game Controller Setup (removed 2026-11-19): the Select + Start popup menu of the
jfbuild ports (Witchaven/build-tools/misterpad/) is no longer in the builds.
WindyCityJess: button mapping is the MiSTer OSD's job; the code is kept for later
(unpatch_misterpad.py / unpatch_padnames.py take it out of a tree).

D-pad (2026-11-19): walks and strafes (left/right sidestep), the right stick turns
and looks; the engine layer holds the game's strafe modifier key with d-pad
left/right (Witchaven/build-tools/patch_dpadstrafe.py, patch_dpadstrafe_game.py).

Feedback and bug reports: the port now lives in the MiSTer Boomer Shooter Collection,
https://github.com/WindyCityJess/MiSTer-Boomer-Shooter-Collection (folder Corridor8GalacticWars/jfcorr8); use its Issues.

Design packet features (2026-12-14, build-tools/c8/c8design.c, patch_c8design.py,
make_design_art.py, populate_maps.py; ideas from manual/Documents c8doc1a):
- Missions: Allied ALIEN OUTPOST / ALIEN SPACESTATION / ALIEN SKYCITY, Axis
  ALPHA BASE / HUMAN SPACESTATION / HUMAN SPACESHIP, four maps each:
  ablev1 ablev2 ablev3 les, ablev4 ablev5 testa ablev6 les2, ablev7-10. A report after every
  map (kills, secret rooms, objectives, score), MISSION COMPLETE at the end.
  Since 2026-12-15 ablev5 is back as map 2 of the second mission (five maps:
  ablev4 ablev5 testa ablev6 les2): its start drops into a sunken hall whose
  lifts the prototype never tagged. The four pads at the hall's edge are
  platform lifts now (press Use: down, back up after 4 seconds), a fifth pad
  rises to an alcove.
- Characters: Allied CYBORG (fast), ASSAULT ROBOT, DEVASTATOR XPA (strong,
  slow); Axis ONE EYE (fast), ALIEN POWER ARMOR, DOMINATOR (strong, slow).
- Power-ups: invulnerability sphere 30 s, adrenaline boost 15 s, cloaking
  device 30 s (enemies do not see you), personal security shield (takes hits
  first), body armor (takes half), surface area mapper (whole map), night
  vision battery 60 s, proximity map (enemies on the map). Picked up by
  walking over them.
- Pass cards blue, red, gold, green, silver; a locked door says which card.
- Wall units (press Use): FIRST AID heals, AMMO BAY refills the weapon in
  hand, until their charge runs out.
- Secondary objectives in secret rooms and far corners, by mission: MIA
  soldiers, shield generators, computer uploads; artifact fragments,
  prisoners, virus uploads. The exit warns once while enemies are left.
- Camera Eye: a probe that patrols, lights the rooms it passes and calls the
  enemies when it sees you. Alien levels (Allied side) fade to purple.
- Status bar: AMMO HEALTH ARMOR ENEMIES, then kills, score, shield, the pass
  cards held and the power-ups with their seconds.
- Weapon names of the packet: Semi-Auto Handgun, M-12 Pump Blaster, M-343
  Tribarrel Blaster, M-25 Machine Gun, M-120 Mini Missile Launcher, Lazer
  Rifle, Photon Cannon, Reflex Particle Launcher, Cosmic Ray Gun, M-40
  Proximity Mines. The prototype's maps stay next to the new ones as *.orig.
  On the Axis side the weapons carry the packet's alien names (Ion Pistol,
  Particle Beam Dual Blaster, Particle Stream Cannon, Gravatonic Gatling Gun,
  Plasma Rocket Gun, Phonon Pistol, Ion Assault Cannon; the mines keep theirs).
  Since 2026-12-15 those are weapons of their own (corr8.ini [ALIENWEAPON1-7],
  build-tools/patch_c8weapsets.py): the Ion Pistol fires faster and weaker,
  the Dual Blaster two hard beams, the Stream Cannon eight, the Gatling Gun
  two at a time, the Plasma Rocket Gun's rockets home in, the Phonon Pistol
  is quicker, the Ion Assault Cannon fires three bolts. They share the human
  weapons' ammo and are drawn green (a tinted palette of the game's own art).
  The aliens carry them too: the Allied side's enemies, the Axis player.
- Difficulty: the prototype's own menu and names (an EASY / MEDIUM / HARD
  menu of 2026-12-15 was taken out again the same day).
- R3 centers the view; L3 + R3 aim down the barrel (the collection's layout).
- les: a door locked with the green pass card, a power-up behind it.
- Settings file: corr8.ini (named after Corridor 7 in the prototype's data;
  a CORR7.INI is still read when there is no corr8.ini). corr7.map is corr8.map.
- Sounds: the big Freedoom sounds brought to 11025 Hz and silence trimmed
  (build-tools/shrink_sounds.py; the originals in wavs.orig/).
- Fixed (2026-12-14/15, crashes the original code had or the port's bigger
  sounds caused): quick save before the save menu was ever opened; sounds
  over 32 KB overran their buffer (the buffers are 128 KB now, and a file never
  fills more than its buffer); gore chunks reused with old flags became
  "voxel" sprites (the engine also skips a voxel sprite with no model); a move
  that ended in no sector; the original game deleted sprites of a new map by
  the numbers of the last map's footprints, so items and enemies vanished.
- Test tour (for testing only): "export C8_TEST=4" (and C8_TEST_MISSION=1-3,
  C8_TEST_MAP=1-5, C8_TEST_SIDE=1 Allied / 2 Axis) in eduke32_env.sh moves the player to every locked door,
  power-up, card, objective, wall unit and Camera Eye in turn, in god mode, for
  4 maps; each step goes to /tmp/c8test.log with a MiSTer screenshot. Since 2026-12-16 every
  menu screen is written there too ("menu <title>"), and build-tools/c8drive.py (a virtual pad)
  presses on the screens it sees instead of at fixed times.
- 2026-12-16: the death screen says "Press Button to Continue" (Use continues). The ENEMIES
  count is kept in a loaded game (the original zeroed it after Retrieve Mission). The magenta
  bars on ablev1 (and on testa) are gone: walls of the prototype carried a sign and a railing
  picture whose see-through color Build draws solid; those walls take the texture next to them
  (populate_maps.py).
- The demos behind the title menu (the menu's look and demo1.c8d: the QOL work of 2026-12-15)
  take turns since 2026-12-16: demo1.c8d .. demo9.c8d, recorded with
  "export C8_DEMO_RECORD=<file>" and C8_START_SIDE / C8_START_MISSION / C8_START_MAP for the
  level. New recordings carry sync markers; the game's log says whether a demo played back in
  sync.

This project was developed with the assistance of AI.
