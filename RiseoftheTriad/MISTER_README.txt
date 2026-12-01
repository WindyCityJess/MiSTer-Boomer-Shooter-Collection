Rise of the Triad: Dark War (Apogee, 1995) on the MiSTer, 2026-11-24

The port: rottexpr (LTCHIPS, https://github.com/LTCHIPS/rottexpr, GPL-2.0; SDL2 + SDL_mixer), built for the
ARM with the hybrid SDL and run on Danik's jfSW hybrid core (the core that hosts TekWar, Witchaven and
Corridor 8), as the set jfSW_ROTT:

  SS1: games/dnk/jfSW_ROTT/        rott (the program), DARKWAR.WAD/.RTL/.RTC, EXTREME.RTL, HUNTBGIN.*,
                                   the .ROT/.RTS/.RTR/.DMO files, danik_hybrid_launch.sh, mh_message,
                                   eduke32_env.sh (MISTER_HYBRID_PACE=1: frame pacing lines in the log),
                                   .rott/darkwar/ (the program's config and saves: HOME is the set folder)
       games/dnk/jfSW/games.txt    ROTT|Rise of the Triad
       _Other/dnk-Rise of the Triad.mgl
       logs/dnk/jfSW_ROTT/rott.log
  here: games/dnk/jfSW_ROTT/ (the same files), build-tools/ (below), dnk-Rise of the Triad.mgl

Controls (the jfSW core's button names; change them in the OSD under "Define jfSW buttons"):
  Fire (R) and R2    fire                 Open (B)        open / use
  Jump (A)           swap bullet/missile  Crouch (L)      turn around
  Next Weapon (Y)    next weapon          Use Item (X), L2  run (walk, as autorun is on)
  Map (Select)       map                  Menu (Start)    menu (Esc)
  Menu OK / Back     Enter / Esc          d-pad              walk and turn (and the menus)
  left stick         walk and strafe
  right stick        turn and look up/down (mouse look)
Defaults: 320x200, autorun on, mouse look on, the Apogee logo screen skipped (straight to the title and
the demo loop). Music: the game's MIDI through the core's synthesizer (the OSD's Music / SoundFont lines),
sound effects through SDL_mixer at 44.1 kHz.

build-tools/
  rott_build.sh           the WSL build (the tree is ~/ionfury/third/rottexpr): applies the patch, renames
                          jfaudiolib's MUSIC_* objects (from the Corridor 8 build) to JFA_* and links them
  patch_rottmister.py     the MiSTer changes to rottexpr (pad as keys, software renderer, 96 MB zone, the
                          defaults, the Apogee skip, the music clock in audiolib/dsl.c)
  mister_music.c          rottexpr's music.h API over jfaudiolib's MiSTer MIDI driver
Known: a screenshot taken while the game draws can show a half-drawn frame (the screenshot reads the
buffer mid-copy); gameplay frame rate not yet measured (pacing lines at the title: about 18 frames a
second with the intro's own 16 ms delay).

2026-11-25 (WindyCityJess: "Map controller for Rise of the Triad"): the pad was dead. Two causes in the pad-as-keys code:
the pad was opened in IN_Startup (rt_main.c 233), but the hybrid SDL attaches its virtual joystick with the
video (326), so no joystick was found and no pad event ever arrived; and a pad key went into the keyboard queue
only, not LastScan, which the title screen, "press any key" and the menus wait on. Now the pad is opened at the
first event pump that finds it ("mister: pad open: 32 buttons, 6 axes, 1 hats" in the log) and a pressed key
sets LastScan. The d-pad is the arrow keys (walk and turn, and the menus), the left stick walks and strafes
(the house layout of the Build games). MISTER_PAD_LOG=1 in eduke32_env.sh logs every pad key.

2026-11-25 13:00: the jfSW core's OSD Cheats page (build-tools/patch_rottcheats.py): God Mode = the game's god mode,
Give All = HUNTPACK + Items Aplenty, Next Level = GOARCH. No Clipping does nothing (the game has no such cheat).

2026-11-25 13:10 (WindyCityJess: "Rename existing Rise of the Triad core to Rise of the Triad (rottexpr). Create a new entry
and build for Rise of the Triad (Taradino)"): two sets now.
  jfSW_ROTT      "Rise of the Triad (rottexpr)"  rott (LTCHIPS's rottexpr + patch_rottmister.py / patch_rottcheats.py)
  jfSW_ROTTTARA  "Rise of the Triad (Taradino)"  taradino (fabiangreffrath's Taradino fcc17b1, the CMake fork of
                 rottexpr with SDL2_mixer sound: build-tools/taradino_build.sh, patch_taradino_mister.py, the
                 music module mister_music_tara.c over jfaudiolib's MiSTer MIDI driver, mister_crash.c). The same
                 pad, cheats, 320x200, autorun, mouse look and Apogee skip as the rottexpr set. Its config and
                 saves: SDL_GetPrefPath (.local/share/taradino under HOME) rather than .rott/darkwar.
  games/dnk/jfSW/games.txt: ROTT|Rise of the Triad (rottexpr), ROTTTARA|Rise of the Triad (Taradino)
  _Other/dnk-Rise of the Triad (rottexpr).mgl (renamed), _Other/dnk-Rise of the Triad (Taradino).mgl (new)
  The SS1 set folder got the data files copied from jfSW_ROTT (26 MB). Unverified in play.
  The other session's upstream Taradino PRs: #140 (joystick buttons by instance id), #141 (type punning).

2026-11-25 13:45: the jfSW core's "No Clipping" entry = the fly powerup (mercury mode, FLYBOY), re-granted while the entry
is on (both sets: rott d5ccf908, taradino 01fc2f5c). The label itself is in the core's bitstream; a rename needs a
Quartus build (the proposed line: Corridor7AlienInvasion/build-tools/ECWolf.sv.cheats).
