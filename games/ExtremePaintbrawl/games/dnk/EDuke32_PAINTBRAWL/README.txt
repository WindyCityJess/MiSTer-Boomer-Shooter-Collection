Extreme Paintbrawl on the MiSTer (unofficial add-on to ItsDanik's EDuke32 hybrid port)
STATUS: PLAYS A SEASON (2026-11-20): the Paint Keep store before each match (paint and the
four Sheridan markers, funds that persist), five matches on the five arenas, bots walking
the maps' tours and ambushing, tagging with money and points, the flag markers, a tagged
human takes a teammate's place; no ten-team schedule, free agents or roster screen

Mirrors /media/fat/games/dnk/EDuke32_PAINTBRAWL/ on the SS1. Menu entry
_Other/dnk-Extreme Paintbrawl.mgl (set name EDuke32_PAINTBRAWL).

Extreme Paintbrawl (Creative Carnage / Head Games, 1998) is a paintball game
on a modified Duke Nukem 3D engine (engine/game.exe, a DOS4GW build), started
by a Windows launcher (pblaunch.exe) that writes the team setup to GAME.DAT.
PAINTB.GRP (20 MB) holds its ART, palette, 15 sounds, the three CON scripts
(PAINT.CON, DEFS.CON, USER.CON) and five arena maps.

Why it did not render: the scripts number things the exe's way (the player
sprite is tile 532, Duke's is 1405; its big font is at 1025 in its own A-Z,1-9,
0,!.. order) and the GRP has no art at all for what EDuke32 draws itself: the
small and menu fonts, HUD digits, menu screen and cursor, status bar, crosshair,
the pistol in hand. The maps' start point is the editor's parked camera (Urban:
high in the sky, a fatal fall; the exe spawned teams at the maps' player
sprites) and the game's APLAYER actor pushed the player sprite around every
tic. The bots' "shoot BLUESHOT/REDSHOT" ran every tic with tiles the exe gave
behavior to in code, and the scripts have no gamestartup line (0 pistol ammo).

What build-tools\make_pbmister.py puts next to PAINTB.GRP (loose files win
over the GRP; the GRP itself and the engine are unchanged):
  PAINT.CON     the GRP's script with "dynamicremap" as its first line (EDuke32
                then takes its tile numbers from the script's defines: the player
                sprite 532 and all), the APLAYER actor emptied (health 100), the
                bots' shots throttled to about one a second, and a MiSTer block:
                episode and skill names, Duke's standard quotes, USER.CON numbers
                and gamestartup line (the ammo maximums), the start on the map's
                first player sprite (EVENT_ENTERLEVEL), the paint marker as
                weapon 1 firing a hitscan paintball with the game's own sound and
                a blue splat decal, BLUESHOT/REDSHOT as projectiles (the friendly
                team's hurts nobody: it was hitting the player)
                the hitscan impact sprite (SHOTSPARK1, which the game left on a player
                picture at 2595) moved to the ball tile and killed after 3 tics
  DEFS.CON      the GRP's defines with the engine-drawn tiles pointed at the new
                ART (marked "// MiSTer (was N)")
                and MOONSKY1/BIGORBIT1 moved to blank tiles: the arenas' sky is tile 80,
                Duke's outer-space sky, and EDuke32 kills a player under it
  duke3d.def    multipsky 80/84: the sky's four-panel layout, kept by hand
  TILES015.ART  tiles 3840..4349: small and mini fonts (rendered), the big font
                from the game's 1025 glyphs in Duke's layout, HUD digits, menu
                screen and logos from back24.bmp (the launcher's cover art), the
                paintball as menu cursor and ammo icon, the heart as health icon,
                the PGP marker (tile 631) as the gun in hand, splat decals
  autoexec.cfg  hud_numbertile 3936 (the mini HUD's digits), crosshair on
  logos/PAINTBRAWL.mhl  the loader logo, the cover's lettering

The game on top (build-tools\make_pbgame.py, run by make_pbmister.py last; the
"MiSTer game" blocks in PAINT.CON): the GRP's script drove the bots with two
verbs the DOS exe redefined, "fall" (follow the map's locators in order) and
"pstomp" (go to the nearest ambush locator); EDuke32 read them as gravity and
stomp, so the bots milled around the player. The maps hold the data: tile 6
locators, lotag 1..N = a tour of the arena in runs, lotag 0 = ambush spots.
  menu      no Credits entry (LOGO_FLAGS: the GRP has none of the pages); Help opens the RTCM help pages (2026-12-04)
  title     the lettering under the normal palette (duke3d.def: TITLEPAL and DREALMSPAL copy
            pal 0; the GRP's were other palettes and the lettering came out in negative)
  bots      awake every tic (the engine puts a map actor to sleep 50 s after it saw you:
            asleep it ran no code, took no tag and was not counted; Urban ended at one tag)
  reds      shoot at you 3 times in 16 every 26 tics while attacking (was 1 in 32)
  sounds    the engine's fixed Duke sounds (title slams, menu accept, skill pick, kick,
            hard landing, the idle knuckle crack on weapon slot 1) were undefined in the
            GRP; guesses from its own VOCs: splat, air, door latch, reload click, grunt
  bots      cstat 257 (the maps place them without the hitscan bit: paint went through)
  bots      both teams are one camo sprite with a blue armband; the red team gets
            pal 2 (the GRP's lookup that turns the band red, as the exe did)
  bots      walk the tour point to point (blue up, red down, back at a run's
            end, next point when stuck), ambush = nearest lotag-0 spot then
            hit the deck; "geth" moves (the engine skips a flagless move)
  tagging   the player's paintball counts as BLUESHOT for the bots' checks
            ("TAGGED ONE"); a bot going to its retreat action is out; REDSHOT
            does 34 (three hits and the player is out)
  round     RED n / BLUE n at the top of the screen; red at 0: "RED TEAM
            ELIMINATED - BLUE WINS" and the level ends (no bonus screen)
The season on top (build-tools\make_pbseason.py, run after make_pbgame.py; the
"MiSTer season" blocks). The rules come from the DOS exe (engine/game.exe, read
with Ghidra and the LX loader, 2026-11-20) and the Windows shell's strings:
  Paint Keep  before each match: paint $1 a ball in lots of ten, the markers the
              exe sold: PGP pump $100, EXC-68 $400, P68-AT $500, VM-68 $600 (rate
              of fire); funds start at $1500; d-pad up/down or Jump/Crouch pick,
              Fire buys, Use (X) plays; the bots wait while the store is open
  the match   reach the red flag (tile 3744; within 350 units, you or a teammate:
              the exe's 150 cannot be reached, the flag sprite blocks) = CAPTURED
              THE FLAG, $1000 and 600 points; a red within
              350 of its marker (3747) = FLAG WAS CAPTURED; all eight of a team
              tagged ends it; every match pays $250; tagging a red = $75 and 100
              points; you tagged = you take over a teammate still in, none left =
              EVERYONE ON YOUR TEAM WAS TAGGED
              (your health returns with the teammate; if you ever do go down,
              Fire or Use restarts the match, as Duke's own script does)
  bots vs bots a bot's own shot can only aim at you (the engine): the blues' is gone,
              the reds' stays (they shoot you); every 30 tics a
              bot picks the nearest enemy in sight within 24576 and, 3 times in 8 up close
              (1 in 6 past 8192), fires a paintball at it: a flying ball the script aims
              (speed 1200, a little spread), a splash where it lands; a tagged bot raises
              its hands and walks off for six seconds, then leaves the field
  the season  five matches in USER.CON's order, one after the other (the fifth ends
              at the menu); funds, paint, marker and points
              persist in eduke32.cfg ([Gamevars], savegamevar); the next New Game
              resumes; the team's paint is the marker's ammo (the HUD flashes it under 100)
Fixed 2026-11-22: every paint hit left a mini player on the wall (EDuke32 inserts each
hitscan's impact sprite as SHOTSPARK1, tile 2595 here = a player picture, and never
deletes it without actor code). Found with it: the engine records every hitscan hit
as SHOTSPARK1, never as BLUESHOT/REDSHOT, so no tag had ever registered; the hit
state now reads the shooter (htowner) for the team. Relaunch to verify both.
The teams (2026-11-24, WindyCityJess: red hunts the human, blue is his squad). Red: a red walks the
tour toward the human's place on it (APLAYER keeps the locator nearest him, its lotag mod
100: every series 1/100/200/300 runs from the red base to the blue base) and attacks on
sight (no 48-tic wait), running at 84 with a shot every 20 tics at 5 in 16; the attack
holds while he stays in sight, and ends after 90 tics without a sight or 40 tics stuck
(pb_redchase; PB_COOL keeps it on the tour four seconds before the next sight). Blue:
within 6144 of the human and in sight, each blue takes its slot behind him (seven slots
over about 100 degrees on the side away from the red base, 1024 back, every other one
1536) and faces his way once there; a slot behind a wall sends it straight to him for the
moment. Without the leader near, it walks the tour toward the red base (tile 3744), but
turns back once more than two points ahead of him. The blues' random drop to the ground on
seeing their own leader is gone.
Verified on the SS1 (2026-11-20): CON compiles with 0 errors; the Keep buys paint
and refuses a purchase without funds; a match starts from the Keep with the HUD
(RED n, FUNDS $, BLUE n); both teams walk the tour (readouts), count 8 / 7.
Not verified (no aim or Use on the virtual pad): the tag, the switch to a
teammate, the flag captures, the match's end and the saved season.
Not done: the exe's ten-team schedule and standings, free agents and salaries,
the roster screen, air (the exe loaded the count and never spent it), the
other four markers (tiles 632-634, 640-644), the team badge and "SPEED" HUD
tiles (1-12).

Files
  eduke32                 the Duke-engine build with the MiSTer patches
                          (build-tools/patch_paintbrawl.py: the game's entry
                          in the engine's table)
  paintbrawl.grpinfo      tells EDuke32 what PAINTB.GRP is ("dependency 0")
  danik_hybrid_launch.sh  the launch script, eduke32_env.sh its environment

Game data (not staged): PAINTB.GRP from the game's engine folder.
Rebuild the loose files: python3 build-tools\make_pbmister.py <game folder>
<this folder> (needs build-tools\duke_quotes.con, duke_defines.con and
duke_gamestartup.con, lines from Duke 3D's USER.CON, and the game's back24.bmp).

Close-up on the tagger (2026-11-24)
  When a red tags you, the view cuts for a second and a half to a camera 1024 in front of that bot, at its
  mid-body height, facing it (EVENT_DISPLAYROOMS; the weapon and crosshair are hidden meanwhile). If that spot
  is outside the map or walled off, the camera stays at your own eye and turns to the bot.

Flag guards (2026-11-24)
  At the whistle the two reds nearest the red flag and the two blues nearest the blue flag are guards: they
  stay within 1536 of their flag, looking around now and then. A red guard still attacks you on sight and
  comes back when the chase ends; a blue guard still tags any red it sees.

Paint pickups (2026-11-24)
  Every two minutes four paint crates drop on random tour points (never more than eight lying about). Walk
  over one for 25 paintballs ("PAINTBALLS").

Forest arena crash fixed (2026-11-24)
  The engine registers every wall drawn with one of Duke's animated textures (SCREENBREAK, W_TECHWALL,
  FEMPIC, forcefield) and quits past 512 of them; FOREST.MAP has 1072 walls of tile 305, which the game's
  DEFS.CON still named W_TECHWALL4. Those names now sit on blank tiles, so the arenas' textures are plain walls.
  Also the HUD's health icon is the heart again (the bots' paintball had taken its tile).

Help pages from RTCM (2026-12-04)
  Help is back in the main menu: the GRP has no help pictures, so it opens RTCM's 12-page field guide straight away; left / right turn the pages.
  Facts (in our own words) and pictures come from the RTCM Knowledge Base, Extreme Paintbrawl page by Corvin and Hank:
  https://rtcmsite.neocities.org/knowledge-base/build-games/paintbrawl
  The pages are help/rtcm_NN.pg, made by MiSTer_Tools/tools/rtcm_help/make_help_pages.py.

Head Games' v1.01/v1.91 patch (2026-12-04, patches/pbfix: the RTCM archive's PaintBrawl patch)
  The arenas are the patch's: Castle, Desert and Forest differ by a few sprites, Space is the reworked
  map (603 sectors, the GRP's 501); Urban was already the same. They sit next to the GRP as castle.map,
  desert.map, forest.map and space.map (loose files win), and the start points come from them (Space
  now has one). From the patch's PAINT.CON only its numbers: the bots animate at 25 tics a frame instead
  of 10 and walk at 104/112/140 instead of 124/142/180 (the slow walker and the "chick" team scaled the
  same way: 82, 140, 163); its AI flow is not used, since the MiSTer game (make_pbgame.py) replaces it.
  The DOS programs, the launcher's menu data and the save files in the patch do not apply here.
  Made by build-tools/make_pbmister.py (then make_pbgame.py, make_pbseason.py).

Forest loads again (2026-12-04)
  FOREST.MAP (the GRP's and v1.91's alike) quit the game while loading: "Too many 'anim' walls (512
  max)". EDuke32 reads a map tile that no define maps as Duke's tile of the same number, and 1072 of
  Forest's walls use tile 305, Duke's W_TECHWALL4 (others there and in Urban, Castle and Desert are
  Duke's SCREENBREAK and FANSHADOW numbers): they counted as animated walls and would have flickered
  like Duke's. Twelve such tiles now have copies in TILES015.ART (4063..4074) and all five arenas use the
  copies (urban.map is loose too now). Made by build-tools/make_pbmister.py (duke_dynnames.txt).
