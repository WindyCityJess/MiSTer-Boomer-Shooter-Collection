"""Gamepad mapping comparison of every game on Danik's hybrid cores plus the sets added
here (2026-11-18, Jess: "map out consistent gamepad buttons between all the cores").
Sources: each core's CONF_STR (J1 list and jn default buttons) and README controls
table on github.com/ItsDanik, the game-side tables of the local trees (eduke32
config.cpp misterButtons, jfsw _functio.h joystickdefaults_mister, ecwolf wl_play.cpp,
tier2 whinp.c / patch_tekpad.py / c8port.c, ec7wolf.cfg). Output: Gamepad_Mapping.xlsx."""
import sys
from openpyxl import Workbook
from openpyxl.styles import Font, PatternFill, Alignment, Border, Side
from openpyxl.utils import get_column_letter

out = sys.argv[1]
wb = Workbook()
F = 'Arial'
thin = Side(style='thin', color='BBBBBB')
border = Border(left=thin, right=thin, top=thin, bottom=thin)
HEAD = PatternFill('solid', fgColor='1F3864'); HEADF = Font(name=F, bold=True, color='FFFFFF', size=10)
GROUP = PatternFill('solid', fgColor='D9E1F2'); GROUPF = Font(name=F, bold=True, size=10)
OURS = PatternFill('solid', fgColor='FFF2CC')      # the sets added here
DEV = PatternFill('solid', fgColor='F8CBAD')       # deviates from the proposed layout
NOTE = Font(name=F, italic=True, size=9, color='555555')
BODY = Font(name=F, size=10)

def sheet(ws, headers, rows, widths, group_col=None, mark=None):
    ws.append(headers)
    for c in range(1, len(headers) + 1):
        cell = ws.cell(row=1, column=c); cell.fill = HEAD; cell.font = HEADF
        cell.alignment = Alignment(wrap_text=True, vertical='center'); cell.border = border
    for r in rows:
        if isinstance(r, str):            # a group line
            ws.append([r]); row = ws.max_row
            ws.merge_cells(start_row=row, start_column=1, end_row=row, end_column=len(headers))
            ws.cell(row=row, column=1).fill = GROUP; ws.cell(row=row, column=1).font = GROUPF
            continue
        ws.append(list(r)); row = ws.max_row
        for c in range(1, len(headers) + 1):
            cell = ws.cell(row=row, column=c); cell.font = BODY; cell.border = border
            cell.alignment = Alignment(wrap_text=True, vertical='top')
        if mark:
            mark(ws, row, r)
    for i, w in enumerate(widths, 1):
        ws.column_dimensions[get_column_letter(i)].width = w
    ws.freeze_panes = 'C2' if len(headers) > 3 else 'A2'
    ws.row_dimensions[1].height = 42

# ------------------------------------------------------------------ 1. Button Map
ws = wb.active; ws.title = 'Button Map'
H = ['Game(s)', 'Core (engine)', 'Left stick', 'Right stick', 'D-pad', 'A', 'B', 'X', 'Y', 'L', 'R',
     'L2', 'R2', 'L3', 'R3', 'Select', 'Start', 'Notes / source']
build_ls, build_rs, build_dp = 'Walk and strafe', 'Turn, look up and down', 'Walk and turn'
rows = [
 'FIRST-PERSON, Build engine (EDuke32 / jfSW / NBloodD cores: the same J1 list "Fire, Open, Jump, Crouch, Next Weapon, Use Item, Map, Menu" on R B A L Y X Select Start)',
 ('Duke Nukem 3D; Duke It Out in D.C.; Life\'s a Beach; Nuclear Winter; Duke!ZONE II; Penthouse Paradise', 'EDuke32', build_ls, build_rs, build_dp,
  'Jump', 'Open, use', 'Use inventory item (held + d-pad left/right: previous/next item)', 'Next weapon', 'Crouch', 'Fire',
  'Quick kick', 'Fire', 'Run on/off', 'Aim down the barrel (toggle, 2026-12-04)', 'Map', 'Menu', 'Danik. eduke32 config.cpp misterButtons/misterAxes; EDuke32_MiSTer README'),
 ('Ion Fury', 'EDuke32 (EDuke32_FURY)', build_ls, build_rs, build_dp,
  'Jump', 'Open, use', 'Use inventory item (held + d-pad: previous/next)', 'Next weapon', 'Crouch', 'Fire',
  'Quick Swap Baton / Vehicle Turbo', 'Fire', 'nothing (the Run toggle: Ion Fury always runs)', 'Aim down the barrel (toggle, 2026-12-04)', 'Map', 'Menu',
  'OURS. VERIFIED LIVE 2026-11-18 23:55 (pad log): X = Activate Pocket Item (held + d-pad does nothing here), B = Use/Open, L3 = no function. Alt fire has no pad button.'),
 ('NAM; WWII GI; Platoon Leader', 'EDuke32 (EDuke32_NAM / _WW2GI / _PLATOONL)', build_ls, build_rs, build_dp,
  'Jump', 'Open, use', 'Use inventory item', 'Next weapon', 'Crouch', 'Fire',
  'Quick kick (the Duke function; what NAM does with it is up to the game)', 'Fire', 'Run on/off', 'Aim down the barrel (toggle, 2026-12-04)', 'Map', 'Menu', 'OURS. NAM VERIFIED LIVE 2026-11-19 00:35 (pad log): every button lands on the Duke-named function (Fire, Jump, Inventory, Next Weapon, Crouch, Map, Quick Kick, AutoRun, Inventory Left with X held). WWII GI / Platoon Leader: same engine, not pressed.'),
 ('Zombie Crisis; DukePlus', 'EDuke32 (EDuke32_ZOMBIECRISIS / _DUKEPLUS)', build_ls, build_rs, build_dp,
  'Jump', 'Open, use', 'Use inventory item', 'Next weapon', 'Crouch', 'Fire', 'Quick kick', 'Fire', 'Run on/off', 'Aim down the barrel (toggle, 2026-12-04)', 'Map', 'Menu', 'OURS. Engine table.'),
 ('A.W.O.L.', 'EDuke32 (EDuke32_AWOL)', build_ls, build_rs, build_dp,
  'Jump', 'Open, use', 'nothing (Inventory: no name in this game)', 'Next weapon', 'Crouch', 'Fire',
  'nothing (Quick Kick: no name in this game)', 'Aim down the sights (2026-11-19, Jess)', 'Use bandages (2026-11-19, Jess)', 'nothing (Quick Kick)', 'Map', 'Menu', 'OURS. R2 and L3 are A.W.O.L.-specific engine entries (patch_awolpad.py: functions 12 and 35 of awol_tokens.con), verified live 2026-11-19 02:15. Earlier VERIFIED LIVE 2026-11-18 23:10 (pad log): R/R2 Fire, A Jump, B Open, Y Next weapon, L Crouch, Select Map, d-pad walks and turns; X, L2, L3 and R3 land on functions A.W.O.L. gives no name (Inventory, Quick Kick, AutoRun): nothing happens.'),
 ('Shadow Warrior; Wanton Destruction; Twin Dragon', 'jfSW', build_ls, build_rs, build_dp,
  'Jump', 'Open, use', 'Use inventory item', 'Next weapon', 'Crouch', 'Fire', 'Previous weapon (2026-12-04)', 'Fire (2026-12-04)', '-', 'Aim down the barrel (toggle, 2026-12-04)', 'Map', 'Menu',
  'Danik + OURS (L2, R2, R3: ShadowWarrior/build-tools/patch_swtriggerl.py). jfsw _functio.h joystickdefaults_mister: no trigger or stick-click functions; jfSW_MiSTer README; Witchaven/build-tools/patch_padtriggers.py, patch_padads.py'),
 ('TekWar', 'jfSW (jfSW_TEKWAR)', build_ls, build_rs, 'Arrow keys (walk and turn; menus)',
  'Jump (also Enter in menus)', 'Use', 'Inventory', 'Prepared item', 'Run', 'Shoot', 'Crouch (2026-12-04)', 'Shoot (2026-12-04)', '-', 'Aim down the barrel (toggle, 2026-12-04)', 'Map', 'Menu (Esc)',
  'OURS. TekWar build-tools/patch_tekpad.py; engine padkeys (sdlayer2.c): Menu OK = Enter, Start = Esc. 2026-11-19: A and B swapped to match the OSD labels (A Jump, B Open) and the other Build games (recommendation 1).'),
 ('Witchaven; Witchaven II', 'jfSW (jfSW_WHAVEN / jfSW_WHAVEN2)', build_ls, 'Turn (and look)', 'Arrow keys',
  'Jump', 'Use', 'Use potion', 'Cast spell', 'Run', 'Fire', 'Next weapon the player carries (2026-12-04)', 'Fire (2026-12-04)', '-', 'Aim down the barrel (toggle, 2026-12-04)', 'Map', 'Menu (Esc; Enter in menus)',
  'OURS. patch_whpad.py (butbit) / jfwhaven2 whinp.c misterjoykeys. 2026-11-19: A and B swapped to match the OSD labels (recommendation 1).'),
 ('Corridor 8: Galactic Wars', 'jfSW (jfSW_CORR8)', build_ls, 'Turn and look (Joystick Options: Invert Look)', 'Arrow keys',
  'Jump', 'Use', 'Strafe', 'Next weapon (2026-12-17)', 'Crouch (2026-12-17)', 'Fire', 'Previous weapon (2026-12-17)', 'Fire (2026-12-04)', 'Run on / off', 'Aim down the barrel (click, 2026-12-04); center view (held, 2026-12-17)', 'Map', 'Menu (Esc)',
  'OURS. jfcorr8 c8port.c c8_padkeys. 2026-11-19: A and B swapped to match the OSD labels (recommendation 1). 2026-12-17 (patch_c8layout.py, commit 2c5bdf941): recommendation 2 done except X: L crouch, Y next weapon, L2 previous weapon, running on the L3 switch; X stays Strafe (the game has no item to use, so the OSD\'s "Use Item" label still does not fit).'),
 ('Rise of the Triad (rottexpr and Taradino sets)', 'jfSW (jfSW_ROTT / jfSW_ROTTTARA)', 'Walk and strafe', 'Turn and look', 'Walk and turn (arrow keys; menus)', 'Swap bullet and missile weapon (Enter)', 'Open, use (Space)', 'Run, walk with autorun on (Right Shift)', 'Next weapon (its number key)', 'Turn around (Backspace)', 'Fire (Ctrl)', 'Run (Right Shift)', 'Fire', 'Quick save (with Start held)', 'Aim down the barrel (toggle, 2026-12-04); quick load with Start held', 'Map (Tab)', 'Menu (Esc)', 'OURS. RiseoftheTriad/build-tools/patch_rottmister.py and patch_taradino_mister.py (rt_in.c: pad controls as DOS scan codes), patch_rottquicksave.py, patch_rottads.py.'),
 ('Fate (demo)', 'jfSW (jfSW_FATE)', 'Walk and strafe', 'Turn and look', 'Walk and turn', 'Jump', 'Open, use (Space)', 'Smash or punch (Left Alt)', 'Next weapon the player has', 'Duck (Z)', 'Fire (Left Ctrl)', '-', 'Fire (2026-12-04)', '-', 'Aim down the barrel (toggle, 2026-12-04)', 'Map (Tab)', 'Pause (Esc)', 'OURS. Fate/build-tools/patch_fatepad.py (pad keys in the engine), fplayer.c (the sticks through joyaxis[]). 2026-12-02: fire moved to R, Start pauses instead of leaving.'),
 ("Rock'n Shaolin", 'jfSW (jfSW_SHAOLIN)', 'Walk and strafe', 'Turn and look', 'Walk and turn', 'Jump', 'Open, use', 'Use item', 'Next weapon', 'Crouch', 'Fire', '-', 'Fire (2026-12-04)', 'Quick save (with Start held)', 'Aim down the barrel (toggle, 2026-12-04); quick load with Start held', 'Map', 'Menu', "OURS. RocknRollShaolin/build-tools/src/lsp_input.c (the jfSW core's J1 order as PAD_* bits), Witchaven/build-tools/patch_padquicksave.py."),
 ('Skilander', 'jfSW (jfSW_SKILANDER)', 'As the d-pad (arrow keys)', '-', 'Arrow keys', 'Jump (Space)', 'Enter (menus)', '-', '-', 'Sharper turns (Left Shift)', 'Sharper turns (Left Shift)', '-', 'Fire bit (2026-12-04): no function in this game', '-', 'Aim down the barrel (toggle, 2026-12-04) (the zoom only)', 'Restart the run (Backspace)', 'Back to the menu (Esc)', 'OURS. Skilander/build-tools/patch_skipad.py (pad keys in the engine). A Lua-scripted Build game with few functions.'),
 ('Turok: Dinosaur Hunter', 'jfSW (jfSW_TUROK, the menu entry) / the Turok core', 'Walk and strafe', 'Turn and look', 'Walk and strafe; moves the menus', 'Jump; confirms in the menus', 'Backs out of the menus; nothing in play', 'Walk on/off', '-', 'Previous weapon', 'Next weapon', '-', 'Fire', '-', '-', 'Map', 'Menu', 'OURS. Turok/README.md Controls; Turok/mister/gfx_mister.cpp (turok_padbinds.h); the buttons can be redefined in the OSD (Define Turok buttons). No quick save combo, no aim down the barrel (no field of view to change).'),
 ('The Terminator: SkyNET, Future Shock', 'jfSW (jfSW_SKYNET / jfSW_FSHOCK; xnengine)', 'Walk and strafe; steers in the jeep', 'Turn and look; turns the turret in the jeep', 'Walk and strafe; steers in the jeep; moves the menus', 'Jump; confirms in the menus', 'Open, use; backs out of the menus', 'Throw', 'Next weapon', 'Crouch', 'Fire', 'Previous weapon', 'Fire', 'Run on/off', '-', 'Next thrown item', 'Menu', 'OURS. Terminator/engine/main_mister.c (2026-12-07: moved to the Build games\' layout; was A fire, B jump, R run).'),
 ('Blood; Cryptic Passage', 'NBloodD', build_ls, build_rs, build_dp,
  'Jump', 'Open, use', 'Use inventory item (held + d-pad: previous/next)', 'Next weapon', 'Crouch', 'Fire',
  'Alternate fire', 'Fire', 'Run on/off', 'Aim down the barrel (toggle, 2026-12-04)', 'Map', 'Menu', 'Danik. NBlood_MiSTer README'),
 ('Redneck Rampage; Rides Again', 'NBloodD', build_ls, build_rs, build_dp,
  'Jump', 'Open, use', 'Use inventory item', 'Next weapon', 'Crouch', 'Fire', 'Quick kick', 'Fire', 'Run on/off', 'Aim down the barrel (toggle, 2026-12-04)', 'Map', 'Menu', 'Danik. NBlood_MiSTer README'),
 ('PowerSlave (Exhumed)', 'NBloodD', build_ls, build_rs, build_dp,
  'Jump', 'Open, use', 'Use inventory item', 'Next weapon', 'Crouch', 'Fire', 'Look straight ahead (2026-12-04; was R3)', 'Fire', 'Run on/off', 'Aim down the barrel (toggle, 2026-12-04)', 'Map', 'Menu', 'Danik + OURS (L2, R3: EDuke32/build-tools/patch_ads.py). NBlood_MiSTer README'),

 'FIRST-PERSON, Wolfenstein / Doom engines (ECWolf and CrispyDoom cores: J1 "Fire, Open, Run, Next Weapon, Prev Weapon, Strafe, Map, Menu" on R B A Y X L Select Start)',
 ('Wolfenstein 3D; Spear of Destiny; Return to Danger; Ultimate Challenge', 'ECWolf', 'Walk and strafe', 'Turn', 'Walk and turn',
  'Run', 'Open doors, push walls', 'Previous weapon', 'Next weapon', 'Strafe (held: d-pad and right stick sidestep)', 'Fire', 'Run (2026-12-04)', 'Fire (2026-12-04)', 'Quick save (with Start held; 2026-12-04)', 'Quick load (with Start held; 2026-12-04)', 'Map', 'Menu',
  'Danik + OURS (L2, R2, L3, R3). ecwolf wl_play.cpp MiSTer control scheme; ecwolf_MiSTer README; Wolf3D/build-tools/patch_ectriggers.py, patch_ecwolfquicksave.py'),
 ('Corridor 7: Alien Invasion', 'ECWolf (ECWolf_CORR7, EC7Wolf)', 'Walk and strafe', 'Turn', 'Walk and turn',
  'Drop mine', 'Open, use', 'Previous weapon', 'Next weapon', 'Run', 'Attack', 'Run (2026-12-04)', 'Attack (2026-12-04)', '-', '-', 'Automap', 'Main menu',
  'OURS. ec7wolf.cfg Joystick_* (buttons 0..7 = R B A Y X L Select Start). A "Run" in the OSD drops a mine, L "Strafe" runs. Visor mode, floor map, alt attack, reload: no button.'),
 ('Doom; Doom II; SIGIL; SIGIL II; No Rest for the Living; Master Levels; TNT Evilution; Plutonia; Freedoom Phase 1 and 2', 'CrispyDoom', 'Move and strafe', 'Turn (look up/down with Free Look)', 'Move and strafe',
  'Jump (Allow Jumping; runs while held when it is off; 2026-12-08, was Run)', 'Use (doors, switches)', 'Previous weapon', 'Next weapon', 'Strafe (held)', 'Fire', 'Run (held)', 'Fire', 'Run on/off (always run; 2026-12-08, was Jump)', 'Center view (2026-12-08)', 'Automap', 'Menu', 'Danik + OURS (A, L2, L3: the house layout). CrispyDoom_MiSTer README; Doom/build-tools/patch_doomjump.py, patch_doompad_house.py, patch_doomr3.py'),
 ('Heretic', 'CrispyDoom (CrispyHeretic)', 'Move and strafe', 'Turn', 'Left/right: choose artifact; Down: use it; Up: fly up',
  'Fly down', 'Use', 'Previous weapon', 'Next weapon', 'Strafe (held)', 'Fire', 'Run (held)', 'Fire', '-', '-', 'Automap', 'Menu', 'Danik. CrispyDoom_MiSTer README'),
 ('Hexen; Deathkings', 'CrispyDoom (CrispyHexen)', 'Move and strafe', 'Turn', 'Left/right: artifact; Down: use it; Up: fly up',
  'Fly down', 'Use', 'Jump', 'Weapons, round', 'Strafe (held)', 'Fire', 'Run (held)', 'Fire', '-', '-', 'Automap', 'Menu', 'Danik. CrispyDoom_MiSTer README'),
 ('Strife', 'CrispyDoom (CrispyStrife)', 'Move and strafe', 'Turn', 'Left/right: item; Down: use it; Up: objectives (held)',
  'Run (held)', 'Use', 'Jump', 'Weapons, round', 'Strafe (held)', 'Fire', 'Run (held)', 'Fire', '-', '-', 'Automap', 'Menu', 'Danik. CrispyDoom_MiSTer README'),

 'FIRST-PERSON, id Tech / GoldSrc / Jedi (cores with their own J1 lists)',
 ('Quake; Scourge of Armagon; Dissolution of Eternity', 'ChocolateQuake', 'Walk and strafe', 'Look around', 'Walk and turn',
  'Jump, swim up', 'Swim down', 'Next weapon', 'Previous weapon', 'Run', 'Attack', 'Run', 'Attack', '-', 'Look straight ahead', 'Scores', 'Menu',
  'Danik. J1 "Jump, Swim Down, Next Weapon, Previous Weapon, Run, Attack, Scores, Menu" on A B X Y L R Select Start'),
 ('Quake II; The Reckoning; Ground Zero', 'YQuake2', 'Move', 'Look around', 'Left/right: previous/next weapon; up/down: previous/next item',
  'Jump, swim up', 'Crouch, swim down', 'Inventory', 'Use selected item', 'Walk (held)', 'Fire', 'Walk (held)', 'Fire', 'Drop selected item', '-', 'Field computer (help)', 'Menu',
  'Danik. J1 "Jump, Crouch, Inventory, Use Item, Walk, Attack, Help, Menu" on A B X Y L R Select Start'),
 ('Half-Life; Opposing Force; Blue Shift', 'Xash3D', 'Move and strafe', 'Look around', 'Left/right: previous/next weapon; Up: last weapon; Down: spray logo',
  'Jump, swim up', 'Duck, swim down', 'Use', 'Reload', 'Secondary attack', 'Primary attack', 'Secondary attack', 'Primary attack', 'Walk/run toggle', 'Flashlight', 'Next weapon', 'Menu',
  'Danik. J1 "Jump, Duck, Use, Reload, Alt Fire, Fire, Next Weapon, Menu" on A B X Y L R Select Start'),
 ('Dark Forces', 'TheForceEngine', 'Move and strafe (round dead zone 0.2)', 'Turn, look up/down (round dead zone 0.2)', 'Up: head lamp; Down: night vision; Left: quick thermal detonator (hold to charge); Right: gas mask',
  'Jump', 'Use', 'Previous weapon', 'Next weapon', 'Crouch', 'Fire', 'Alternate fire', 'Fire', 'Always run on/off (Start + L3: quick save)', 'Center view (Start + R3: quick load)', 'Automap (held + d-pad Up: PDA, Down: ice cleats)', 'Menu (on release)',
  'Danik + OURS (2026-12-08: the house layout, L4 quick save, R4 quick load; games/DarkForces/build-tools/patch_tfe_house.py). The engine rebinds the core\'s J1 slots "Fire, Alt Fire, Use, Jump, Crouch, Next Weapon, Automap, Menu" (R L A B Y X Select Start), so the OSD\'s Define page still shows Danik\'s names until the core\'s J1 line changes'),
 ('Turok: Dinosaur Hunter', 'Turok (its own core)', 'Walk and strafe (analog)', 'Turn and look (a rate with a squared curve; Invert Look in the game\'s options)', 'Walk and strafe (the N64 C buttons); menus',
  'Jump (confirms in menus)', 'Back in menus; nothing in play (bindable in Options > gamepad)', 'Walk on/off', '-', 'Previous weapon', 'Next weapon',
  '-', 'Fire', '-', '-', 'Map', 'Pause menu',
  'OURS. From source, not pressed live (2026-12-02). turok port/src/config.c turokPadSetDefaults, PC controller: d-pad forward/back/strafe, ZR fire, A jump, Select map, X walk, R/L next/previous weapon (rebindable in the game: Options > gamepad, saved as pad_* in turok.cfg). Turok/mister/gfx_mister.cpp pad_held_mask: J1 order A,B,X,Y,L,R,Select,Start, triggers = axes 4/5 past 16000, d-pad = hat 0; the raw N64 A and B reach the game only while a menu is up or the game is not in play (turokMenuInputWanted, fixed 2026-12-02: before, the game cycled weapons on them in play too, tcontrol.c SelectWeaponNext/Prev, so A jumped and switched at once). Menu OK / Menu Back (hybrid SDL buttons 28 / 29) confirm and back out as in every core.'),

 'SIX DEGREES OF FREEDOM',
 ('Descent; Descent II', 'DXXRebirth', 'Turn and pitch', 'Slide left/right, up/down', 'Turn and pitch',
  'Reverse', 'Accelerate', 'Drop bomb', 'Fire flare', 'Next primary weapon', 'Next secondary weapon', 'Fire secondary', 'Fire primary', '-', '-', 'Rear view', 'Game menu',
  'Danik. J1 "Fire Flare, Drop Bomb, Accelerate, Reverse, Cycle Primary, Cycle Secondary, Rear View, Menu" on Y X B A L R Select Start'),

 'RACING',
 ('Carmageddon; Splat Pack', 'Dethrace', 'Steer (analog)', '-', 'Steer',
  'Handbrake', 'Accelerate', 'Change view', 'Brake', 'Repair', 'Map', 'Brake (analog)', 'Accelerate (analog)', '-', '-', 'Recover', 'Pause (Esc)',
  'Danik. J1 "Accelerate, Brake, Handbrake, Change View, Repair, Recover, Map, Pause" on B Y A X L Select R Start; Pratcam unbound'),
 ('Moto Racer', 'OpenMotoRacer', 'Steer (by degrees); menus', '-', 'Steer; menus',
  'Accelerate (Back in menus)', 'Brake (OK in menus)', 'Turbo, stunts', 'Camera', 'Gear down', 'Gear up', 'Brake (analog)', 'Accelerate (analog)', 'Dashboard', 'Map', 'Look back', 'Pause',
  'Danik. J1 "Accelerate, Brake, Turbo/Stunt, Camera, Gear Down, Gear Up, Look Back, Pause" on A B X Y L R Select Start'),
 ('Screamer; Screamer 2', 'OpenScreamer', 'Steer (analog); menus', '-', 'Steer; menus',
  'Accelerate', 'Brake', 'Radar zoom (S1) / mirror (S2)', 'Next view', 'Gear down', 'Gear up', 'Brake (analog)', 'Accelerate (analog)', '-', '-', 'Back; leave a race', 'Confirm; pause',
  'Danik. J1 "Accelerate, Brake, Gear Up, Gear Down, View, Radar/Mirror, Back, Start" on A B R L Y X Select Start'),
 ('Need for Speed SE', 'ReNFS', 'Steer (analog); menus', '-', 'Steer (full); menus',
  'Accelerate', 'Brake', 'Next camera', 'Handbrake', 'Gear down', 'Gear up', 'Brake (analog)', 'Accelerate (analog)', 'Horn', 'Nitro (with the cheat)', 'Map', 'Pause menu',
  'Danik. J1 "Accelerate, Brake, Gear Up, Gear Down, Camera, Handbrake, Map, Pause" on A B R L X Y Select Start'),

 'OTHER',
 ('ScummVM (point-and-click games)', 'ScummVM', 'Pointer (speed by tilt)', '-', 'Pointer, by pixels',
  'Left click', 'Right click', 'Skip cutscene (Esc)', 'Skip line', 'Slow pointer (held)', 'Game menu (F5)', '-', '-', '-', '-', 'On-screen keyboard', 'ScummVM main menu',
  'Danik. J1 "Left Click, Right Click, Skip, Skip Line, Slow Pointer, Game Menu, Keyboard, Main Menu" on A B X Y L R Select Start'),
 ('MIDI Player', 'MIDIPlayer', 'List', '-', 'List',
  'Play / open folder; pause', 'Back up a folder', 'Repeat mode', 'Shuffle', 'Previous song', 'Next song', '-', '-', '-', '-', 'Switch page', 'Go to the song playing',
  'Danik. J1 "A, B, X, Y, L, R, Select, Start" (raw)'),
]
def mark_ours(ws, row, r):
    if r[-1].startswith('OURS'):
        for c in range(1, len(H) + 1): ws.cell(row=row, column=c).fill = OURS
sheet(ws, H, rows, [30, 20, 16, 18, 22, 16, 16, 20, 14, 16, 12, 16, 12, 12, 14, 16, 14, 52], mark=mark_ours)
ws.append([]); ws.append(['Button names are MiSTer\'s (SNES layout): A = Xbox B / PlayStation Circle, B = Xbox A / Cross, X = Xbox Y / Triangle, Y = Xbox X / Square. '
                          'In every core\'s menus the d-pad and left stick move and Menu OK / Menu Back (the MiSTer menu\'s own buttons of the controller) confirm and go back, whatever they do in the game. '
                          'Yellow rows: the sets added here. "-": no function. L2/R2/L3/R3 reach a game only when it reads them (MH_ReadTriggers / MH_ReadStickButtons); they are not in "Define buttons".'])
ws.cell(row=ws.max_row, column=1).font = NOTE
ws.merge_cells(start_row=ws.max_row, start_column=1, end_row=ws.max_row, end_column=len(H))
ws.row_dimensions[ws.max_row].height = 48
ws.cell(row=ws.max_row, column=1).alignment = Alignment(wrap_text=True, vertical='top')

# ------------------------------------------------------------- 2. OSD Define buttons
ws = wb.create_sheet('OSD Define Buttons')
H2 = ['Core', 'J1 slot 1', 'J1 slot 2', 'J1 slot 3', 'J1 slot 4', 'J1 slot 5', 'J1 slot 6', 'J1 slot 7', 'J1 slot 8 (Start = menu)', 'jn default buttons (slot order)', 'Source']
j1 = [
 ('EDuke32', 'Fire', 'Open', 'Jump', 'Crouch', 'Next Weapon', 'Use Item', 'Map', 'Menu', 'R, B, A, L, Y, X, Select, Start', 'core/EDuke32.sv'),
 ('jfSW', 'Fire', 'Open', 'Jump', 'Crouch', 'Next Weapon', 'Use Item', 'Map', 'Menu', 'R, B, A, L, Y, X, Select, Start', 'core/jfSW.sv'),
 ('NBloodD', 'Fire', 'Open', 'Jump', 'Crouch', 'Next Weapon', 'Use Item', 'Map', 'Menu', 'R, B, A, L, Y, X, Select, Start', 'NBlood_MiSTer core/NBlood.sv'),
 ('ECWolf', 'Fire', 'Open', 'Run', 'Next Weapon', 'Prev Weapon', 'Strafe', 'Map', 'Menu', 'R, B, A, Y, X, L, Select, Start', 'core/ECWolf.sv'),
 ('CrispyDoom', 'Fire', 'Use', 'Run', 'Next Weapon', 'Prev Weapon', 'Strafe', 'Map', 'Menu', 'R, B, A, Y, X, L, Select, Start', 'core/CrispyDoom.sv'),
 ('ChocolateQuake', 'Jump', 'Swim Down', 'Next Weapon', 'Previous Weapon', 'Run', 'Attack', 'Scores', 'Menu', 'A, B, X, Y, L, R, Select, Start', 'core/ChocolateQuake.sv'),
 ('YQuake2', 'Jump', 'Crouch', 'Inventory', 'Use Item', 'Walk', 'Attack', 'Help', 'Menu', 'A, B, X, Y, L, R, Select, Start', 'core/YQuake2.sv'),
 ('Xash3D', 'Jump', 'Duck', 'Use', 'Reload', 'Alt Fire', 'Fire', 'Next Weapon', 'Menu', 'A, B, X, Y, L, R, Select, Start', 'core/Xash3D.sv'),
 ('TheForceEngine', 'Fire', 'Alt Fire', 'Use', 'Jump', 'Crouch', 'Next Weapon', 'Automap', 'Menu', 'R, L, A, B, Y, X, Select, Start', 'core/TheForceEngine.sv'),
 ('Turok', 'Action 1', 'Action 2', 'Action 3', 'Action 4', 'Action 5', 'Action 6', 'Action 7', 'Menu', 'A, B, X, Y, L, R, Select, Start', 'Turok/core/Turok.sv (placeholder names: the game binds its own actions to the buttons)'),
 ('DXXRebirth', 'Fire Flare', 'Drop Bomb', 'Accelerate', 'Reverse', 'Cycle Primary', 'Cycle Secondary', 'Rear View', 'Menu', 'Y, X, B, A, L, R, Select, Start', 'core/DXXRebirth.sv'),
 ('Dethrace', 'Accelerate', 'Brake', 'Handbrake', 'Change View', 'Repair', 'Recover', 'Map', 'Pause (+ Pratcam, 11th, unbound)', 'B, Y, A, X, L, Select, R, Start', 'core/Dethrace.sv'),
 ('OpenMotoRacer', 'Accelerate', 'Brake', 'Turbo/Stunt', 'Camera', 'Gear Down', 'Gear Up', 'Look Back', 'Pause', 'A, B, X, Y, L, R, Select, Start', 'core/OpenMotoRacer.sv (no Menu OK/Back entries)'),
 ('OpenScreamer', 'Accelerate', 'Brake', 'Gear Up', 'Gear Down', 'View', 'Radar/Mirror', 'Back', 'Start', 'A, B, R, L, Y, X, Select, Start', 'core/OpenScreamer.sv'),
 ('ReNFS', 'Accelerate', 'Brake', 'Gear Up', 'Gear Down', 'Camera', 'Handbrake', 'Map', 'Pause', 'A, B, R, L, X, Y, Select, Start', 'core/ReNFS.sv'),
 ('ScummVM', 'Left Click', 'Right Click', 'Skip', 'Skip Line', 'Slow Pointer', 'Game Menu', 'Keyboard', 'Main Menu', 'A, B, X, Y, L, R, Select, Start', 'core/ScummVM.sv'),
 ('MIDIPlayer', 'A', 'B', 'X', 'Y', 'L', 'R', 'Select', 'Start', 'A, B, X, Y, L, R, Select, Start', 'core/MIDIPlayer.sv'),
]
sheet(ws, H2, j1, [16, 13, 13, 13, 14, 14, 15, 12, 20, 30, 34])
ws.append([]); ws.append(['The OSD page "Define <core> buttons" shows these names. The jn line is the default physical button of each slot on MiSTer\'s standard pad; a player\'s own definition (config/inputs/<core>_<game>_input_*.map) replaces it. '
                          'A game on a core sees the slot, not the button: a game whose actions differ from the slot names (TekWar, Witchaven, Corridor 8, Corridor 7, Heretic, Hexen, Strife, Blood) is mislabeled in the OSD.'])
ws.cell(row=ws.max_row, column=1).font = NOTE
ws.merge_cells(start_row=ws.max_row, start_column=1, end_row=ws.max_row, end_column=len(H2))
ws.row_dimensions[ws.max_row].height = 40; ws.cell(row=ws.max_row, column=1).alignment = Alignment(wrap_text=True, vertical='top')

# ------------------------------------------------------------- 3. OSD options
ws = wb.create_sheet('OSD Options')
H3 = ['Core', 'Resolution', 'Pad / input options', 'Rumble', 'Other game options', 'Cheats page (OSD)', 'In-game control options (the game\'s own menus)']
opts = [
 ('EDuke32', '320x200, 640x200, 320x240, 640x240', 'L. Stick Sensitivity, R. Stick Sensitivity (25%..300%), Limit Vertical Look', 'Rumble 100%, 125%, 150%, 200%, Off, 25%, 50%, 75% (the framework line of every core since 2026-12-02, applied by the hybrid library; the core\'s own On / Strong / Off line is gone)', 'Music: MIDI / FM chip', 'God Mode, No Clipping, Show Full Map, No Monsters',
  'Options > Controls: every gamefunc rebindable on keyboard, mouse, controller; stick sensitivity, invert, dead zone; aim assist, rumble (ud.config.controllerRumble). On the MiSTer the controller bindings of a saved cfg are ignored (CONFIG_SetGameControllerDefaults when MH_Open()).'),
 ('jfSW', '320x200, 640x200, 320x240, 640x240', 'L. / R. Stick Sensitivity, Limit Vertical Look', 'Rumble 100%..200%, Off, 25%..75% (the framework line since 2026-12-02): every game of the core rumbles through misterrumble() (TekWar, Witchaven, Witchaven II, Corridor 8, Shadow Warrior, Fate, Rock\'n Shaolin, Skilander) or MH_Rumble (Rise of the Triad, both builds): the weapon going off, a hit', 'Music: MIDI / FM chip', 'God Mode, No Clipping (Shadow Warrior); the added games read T[56..59] triggers where the core has them',
  'Shadow Warrior: Options > Key Setup / Controller Setup (gamefuncs). TekWar: in-game setup (keybutton / joystickbutton console commands, 4 joystick buttons shown). Witchaven / Witchaven II: setup screen shows joystick buttons 1..4. Corridor 8: Options > Controller Options > Joystick Options: INVERT LOOK (added here).'),
 ('NBloodD', '320x200, 640x200, 320x240, 640x240', 'L. / R. Stick Sensitivity, Limit Vertical Look', 'On, Strong, Off (hidden when the game has none)', '-', 'God Mode, No Clipping (Slip Mode in PowerSlave), Show Full Map, No Monsters (Redneck); triggers Give Everything (Give Items in PowerSlave), Give Weapons, Give Keys, Next Level (Show Full Map in PowerSlave). Blood alone, since the core was rebuilt here 2026-12-02: Infinite Ammo, Invisibility, Jump Boots, Invulnerability, Guns Akimbo + Weapons (kept on), Give: Nothing / Medkit / 200% Health / Health + Suit / 200% Armor / All Armor (once when picked)', 'NBlood / Rednukem / PCExhumed Options > Controls. Since 2026-12-02 the menu of a running game has no End Game / Quit (the title screen keeps Quit)'),
 ('ECWolf', '320x200, 640x200, 320x240, 640x240', 'Mouse Sensitivity (25%..400%), Stick Sensitivity (25%..300%)', 'Rumble 100%..200%, Off, 25%..75% (the framework line since 2026-12-02; Corridor 7 rumbles through MH_Rumble, Wolfenstein 3D and Dune II have no rumble calls)', 'FM Music: FPGA / Software', 'God Mode', 'Options > Customize Controls: attack, strafe, run, use, slots 1..0, next/prev weapon, alt attack, reload, zoom, automap, show status, pause (Corridor 7 adds drop mine, visor mode, floor map, scoreboard, main menu); joystick axes sensitivity/deadzone (ecwolf.cfg / ec7wolf.cfg)'),
 ('CrispyDoom', '320x240, 640x240, 320x200, 640x200', 'Turn Sensitivity, Look Sensitivity (25%..200%)', 'Rumble 100%..200%, Off, 25%..75% (the framework line since 2026-12-02; the core\'s own On / Off line is gone)', 'FM Music: FPGA / Software; Music: MIDI / FM chip', 'God Mode, No Clipping, Infinite Ammo, Buddha, No Target', 'Crispy setup: joystick buttons/axes (joyb_*), Free Look, always run'),
 ('ChocolateQuake', '320x200, 640x200, 320x240, 640x240', '-', 'On, Strong, Off', '-', 'God Mode, No Clipping, Invisible to Monsters', 'Options > Customize controls (console binds), always run, lookspring, lookstrafe'),
 ('YQuake2', '320x200, 320x240', '-', 'On, Strong, Off', '-', 'God Mode, No Clipping, Invisible to Monsters, Infinite Ammo', 'Options > Customize controls, joystick settings (sensitivity, invert, deadzone, always run)'),
 ('Xash3D', '320x200, 320x240', 'Lock to 30 FPS', 'On, Strong, Off', '-', 'God Mode, No Clip, Invisible to Monsters', 'Options > Controls (binds), Gamepad options (sensitivity, deadzone, invert)'),
 ('TheForceEngine', '320x200, 640x200, 320x240, 640x240', 'Look Sensitivity (50%..300%), Invert Look, Crouch: Hold / Toggle; triggers Quick Save, Quick Load', 'On, Strong, Off', 'Music: MIDI / FM chip', 'God Mode, Freeze Enemies, Map (Normal/Full/+Ledges/+Unexplored), Bug Mode, Climb Anything, No Clipping, Fly, One-Hit Kills, Full Bright, Cheat: All Weapons / All Keys / All Items / Supercharge / Skip Mission', 'TFE Settings > Input: every action rebindable, controller sensitivity/dead zones, invert'),
 ('Turok', '320x240 (the core\'s one mode; TUROK_MISTER_MODE=320x200 or 640x480 in the set\'s env)', '- (look and move sensitivity, Invert Look, Swap Sticks are in the game\'s own options)', 'Rumble 100%..200%, Off, 25%..75% (the framework line since 2026-12-02; the game rumbles through turok_rumble() in Turok/mister/gfx_mister.cpp: the weapon going off by kind, armor and health hits)', 'Stereo Mix, FPS Counter, HUD (Top / Bottom), CRT Options: the framework lines only; no music lines (no MIDI)', '- (no cheats page)',
  'Options > gamepad: the 10 actions (forward, back, strafe l/r, fire, jump, map, walk, weap next/prev) rebindable to A, B, X, Y, L, R, ZL, ZR, Select and the d-pad; Options > controls: keyboard and mouse, 13 actions with two slots each; look sensitivity, move sensitivity, invert look, recenter look, swap sticks'),
 ('DXXRebirth', '320x200, 320x240', '-', 'On, Off', 'Music: MIDI / FM chip', 'Invulnerability, Robots Don\'t Fire, Rapid Fire, Ghost (No Clipping), Turbo', 'Options > Controls: joystick buttons and axes rebindable, sensitivities, dead zones'),
 ('Dethrace', '320x200, 320x240', '-', 'On, Off', 'Renderer: Optimized / Fast / Original; Lock to 30 FPS; Cutscenes On/Off', 'Invulnerability', 'Options > Controls: key setup (the pad maps to keys); racing wheel pedals through MH_ReadTriggers'),
 ('OpenMotoRacer', '320x240, 640x240', 'Analog: On / Off', 'On, Off', 'Limit to 30 FPS, Smooth Motion', 'All Tracks, Reverse Tracks, Pocket Bikes, No Time Limit, Slow Rivals', 'The game\'s F1 help lists its keys; no in-game rebinding'),
 ('OpenScreamer', '320x200, 320x240, 640x200, 640x240', '-', 'Off, On, Strong', 'Lock to 30 FPS', '- (page present, empty)', 'Game options menu (keys only)'),
 ('ReNFS', '320x200, 320x240, 640x200, 640x240, 640x480', '-', 'On, Strong, Off', 'Smooth Motion', 'Mirrored Tracks, Rally Tracks, Lost Vegas, Warrior Car, Unlock All, Turbo, Nitro (R3), Explode (Horn), No Mercy', 'Options: transmission, views, sound (keys fixed)'),
 ('ScummVM', '- (Launcher: 320x200 / 640x480)', 'Pointer Speed: Normal / Slow / Fast; Stick Deadzone: Normal / Small / Large', '-', 'Speech Volume, Subtitles, Text Speed, Music: MIDI / FM chip', '- (page present, empty)', 'ScummVM Options > Keymaps (per game)'),
 ('MIDIPlayer', '-', '-', '-', '-', '-', '-'),
]
sheet(ws, H3, opts, [16, 26, 36, 18, 30, 40, 70])

# ------------------------------------------------------------- 4. Game actions
ws = wb.create_sheet('Game Actions')
H4 = ['Game / engine', 'Actions the game can bind (keyboard names as the game lists them)', 'Not on any pad button today', 'Source']
acts = [
 ('EDuke32 games (Duke Nukem 3D + expansions, Ion Fury, NAM, WWII GI, Platoon Leader, Zombie Crisis, DukePlus, A.W.O.L.)',
  'Move Forward/Backward, Turn Left/Right, Strafe, Strafe Left/Right, Fire, Alt Fire, Open, Run, AutoRun, Jump, Crouch, Toggle Crouch, Look Up/Down, Look Left/Right, Aim Up/Down, Center View, Weapon 1-10, Next/Previous/Last Weapon, Alt Weapon, Holster Weapon, Inventory, Inventory Left/Right, MedKit, Steroids, NightVision, Jetpack, Holo Duke, Quick Kick, Map, Map Follow Mode, Shrink/Enlarge Screen, Mouse Aiming, Dpad Select, Dpad Aiming, Toggle Crosshair, TurnAround, Third Person View, See Coop View, Show Opponents Weapon, Show Scoreboard, Quick Save, Quick Load, Show Console, SendMessage',
  'Alt Fire, Previous Weapon, Center View, the item hotkeys (MedKit, Steroids, NightVision, Jetpack, Holo Duke), Quick Save/Load, Third Person View', 'eduke32 source/duke3d/src/function.h'),
 ('Shadow Warrior (jfSW)',
  'Move Forward/Backward, Turn Left/Right, Strafe, Strafe Left/Right, Fire, Open, Run, AutoRun, Jump, Crouch, Look Up/Down, Aim Up/Down, Center View, Weapon 1-10, Next/Previous Weapon, Holster Weapon, Inventory, Inventory Left/Right, Med Kit, Smoke Bomb, Night Vision, Gas Bomb, Flash Bomb, Caltrops, Map, Map Follow Mode, Shrink/Enlarge Screen, Mouse Aiming, Toggle Crosshair, TurnAround, See Co-Op View, Show Menu, Show Console, SendMessage',
  'Previous Weapon, Center View, AutoRun, the item hotkeys, Inventory Left/Right, TurnAround (no L2/R2/L3/R3 functions on this core)', 'jfsw src/function.h, _functio.h joystickdefaults_mister'),
 ('TekWar (jfSW core)', 'fire, use, jump, crouch, run, strafe, strafeleft, straferight, lookup, lookdown, looking, inventory, prepareditem, map (keybutton / joystickbutton console commands; the setup shows 4 joystick buttons)',
  'crouch, looking (center), strafe', 'jftekwar src/tekchng.c; TekWar build-tools/patch_tekpad.py'),
 ('Witchaven; Witchaven II (jfSW core)', 'KEYFIRE, KEYUSE, KEYJUMP, KEYCROUCH, KEYFLY/FLYUP/FLYDN, KEYLKUP/LKDN/CNTR, KEYSTFL/STFR, KEYMAP, KEYCAST, KEYUNCAST, KEYSPELL1-8, KEYUSEP (potion), KEYNEXTP/PREVP (potion), KEYWEAP1-10, KEYZOOMI/ZOOMO, KEYCONSOLE',
  'Crouch, fly, uncast, spell 1-8 direct, next/previous potion, weapon 1-10 direct, zoom', 'jfwhaven src (KEY* enum), whinp.c misterjoykeys / patch_whpad.py'),
 ('Corridor 8: Galactic Wars (jfSW core)', 'KEYFWD, KEYBACK, KEYLEFT, KEYRIGHT, KEYSTFL, KEYSTFR, KEYSTRAFE, KEYRUN, KEYFIRE, KEYUSE, KEYJUMP, KEYCROUCH, KEYLKUP, KEYLKDN, KEYCNTR, KEYMAP, KEYZOOMI, KEYZOOMO, weapons (keys[] table in corr7.ini [KEYBOARD])',
  'Center view, zoom, weapon select', 'jfcorr8 src/c8port.c c8_padkeys; corr7.ini'),
 ('ECWolf games (Wolfenstein 3D, Spear of Destiny) and Corridor 7 (EC7Wolf)', 'attack, altattack, reload, zoom, use, strafe, run, moveforward/backward, strafeleft/right, turnleft/right, slot 1-0, nextweapon, prevweapon, automap, statusbar, scoreboard, pause, esc; Corridor 7 adds drop mine (reload), visor mode (zoom), floor map (c7map)',
  'Wolfenstein: weapon slots (4 only), pause. Corridor 7: visor mode, floor map, alt attack, strafe, scoreboard', 'ecwolf / EC7Wolf src/wl_main.cpp controlScheme; ec7wolf.cfg Joystick_*'),
 ('Doom, Heretic, Hexen, Strife (CrispyDoom)', 'move, turn, strafe, fire, use, run, weapons 1-7, next/prev weapon, automap, menu; Heretic/Hexen: artifacts, fly up/down, jump; Strife: items, objectives, keys (K), inventory (Z)',
  'Weapon 1-7 direct; Strife keys/inventory lists (keyboard only)', 'CrispyDoom_MiSTer README'),
 ('Quake (ChocolateQuake)', 'attack, jump/swim up, swim down (C), run, weapons 1-8, next weapon (/), look up/down (A, Z), center (End), scores (Tab), quicksave/quickload, console, menu', 'Weapon 1-8 direct, quick save/load', 'ChocolateQuake_MiSTer README'),
 ('Quake II (YQuake2)', 'forward/back, step left/right, fire, jump/swim up, crouch/swim down, walk, weapons 1-0 and -, inventory, use item, drop item, help', 'Weapon 1-0 direct', 'YQuake2_MiSTer README'),
 ('Half-Life (Xash3D)', 'move, primary/secondary attack, jump, duck, walk, use, reload, flashlight, weapons 1-5, last weapon, spray, quick save/load, menu', 'Quick save/load, weapons 1-5 direct', 'Xash3D_MiSTer README'),
 ('Dark Forces (TheForceEngine)', 'move, strafe, turn, look up/down, center, fire, alt fire, use, jump, crouch, run, walk slowly, weapons 1-0, next/prev weapon, previous one, automap (zoom, floors, scroll), PDA, night vision, ice cleats, gas mask, head lamp, quick save/load', 'Weapons 1-0 direct, walk slowly (quick save/load on the pad since 2026-12-08: Start + L3 / R3, L4 / R4; the OSD triggers T56/T57 too)', 'TheForceEngine_MiSTer README; games/DarkForces/build-tools/patch_tfe_house.py'),
 ('Turok: Dinosaur Hunter (Turok core)', 'Gamepad (10): forward, back, strafe l, strafe r, fire, jump, map, walk (toggle), weap next, weap prev. Keyboard and mouse (13) add pause, quicksave (F5), quickload (F9); defaults W S A D, mouse 1 / Left Ctrl fire, mouse 3 / Space jump, Tab / M map, E walk, wheel weapons',
  'Quick save / quick load; Y, L2, L3 and R3 are unbound', 'turok port/include/turok_padbinds.h, turok_binds.h; port/src/config.c turokPadSetDefaults / turokBindsSetDefaults'),
 ('Descent I/II (DXXRebirth)', 'turn, pitch, accelerate/reverse, slide left/right/up/down, bank left/right, fire primary/secondary, flare, bomb, weapons 1-0, next primary/secondary, rear view, automap, afterburner, headlight, energy to shield, cockpit views', 'Bank, slide up/down (right stick does), afterburner, headlight, energy to shield, cockpit view', 'DXXRebirth_MiSTer README'),
 ('Carmageddon (Dethrace)', 'accelerate, brake, handbrake, steer, change view, repair, recover, map, pause, pratcam', 'Pratcam', 'Dethrace_MiSTer README'),
 ('Moto Racer (OpenMotoRacer)', 'accelerate, brake, steer, gear up/down, turbo/stunts, look back, pause/menu, camera distance, on-board view, dashboard, turn signs, map, smooth motion, resolution', 'Camera distance, turn signs (F-keys)', 'OpenMotoRacer_MiSTer README'),
 ('Screamer 1/2 (OpenScreamer)', 'accelerate, brake, steer, gear up/down, next view (F1-F4 direct), radar zoom / mirror, CD player (P), car back on road (Backspace), confirm, back/pause', 'CD player, car back on road, direct views', 'openscreamer_MiSTer README'),
 ('Need for Speed SE (ReNFS)', 'steer, accelerate, brake, gear up/down, handbrake, horn, next camera, map, pause, view size/detail/road distance/sky/sound/markers (F1-F9), give up, watch another car', 'F-key display options, give up, watch another car', 'ReNFS_MiSTer README'),
 ('ScummVM', 'left/right click, skip cutscene, skip line, pause, game menu (F5), ScummVM menu, quit, typing (parser games)', 'Pause (Space), quit (Ctrl+Q)', 'ScummVM_MiSTer README'),
]
sheet(ws, H4, acts, [34, 90, 44, 40])

# ------------------------------------------------------------- 5. Recommendations
ws = wb.create_sheet('Recommendations')
H5 = ['#', 'Priority', 'Who changes', 'Game(s) / core', 'Today', 'Recommendation', 'Why', 'Where (file)']
recs = [
 'PROPOSED HOUSE LAYOUT, first-person games with two sticks (it is Danik\'s EDuke32 / jfSW / NBloodD layout, which 15 of his 42 games already use):  '
 'Left stick walk + strafe; Right stick turn + look; D-pad walk + turn (menus too);  R and R2 Fire;  L2 Alternate fire / kick (the game\'s secondary action);  '
 'B Open / Use;  A Jump (Run where the game has no jump: Wolfenstein, Doom);  L Crouch (Strafe where the game has no crouch);  Y Next weapon;  X Use item (Previous weapon where the game has no items);  '
 'L3 Run on/off;  R3 Center view / turn around;  Select Map;  Start Menu;  Menu OK / Menu Back in every menu;  L4 Quick save, R4 Quick load (the back buttons of an 8BitDo pad in D-input mode, 2026-12-08; Start + L3 / Start + R3 as well).',
 (1, 'Done 2026-11-19', 'Us', 'TekWar, Witchaven, Witchaven II, Corridor 8 (jfSW core)', 'Was: A = Use, B = Jump', 'Swapped: A = Jump, B = Use (patch_tekpad.py, patch_whpad.py, port_wh2b.py, c8port.c; rebuilt)',
  'Every other Build game on the MiSTer (Duke, Shadow Warrior, Blood, Redneck, PowerSlave, our seven EDuke32 sets) jumps on A and opens on B, and the OSD "Define jfSW buttons" page already labels A "Jump" and B "Open" for these games.',
  'TekWar\\build-tools\\patch_tekpad.py (joyb bit order), shared\\jf-mister-tools\\patch_whpad.py (butbit order), jfwhaven2 src/whinp.c misterjoykeys, jfcorr8 src/c8port.c buttons[]'),
 (2, 'High', 'Us', 'Corridor 8', 'Y = Crouch, X = Strafe', 'L = Crouch, Y = Next weapon (if the game has one: it has weapon keys), X = Use item or Strafe; move Run to L3 or keep L = Run and put Crouch on R3',
  'Matches the OSD labels (L "Crouch", Y "Next Weapon", X "Use Item") and the house layout. Strafe is on the left stick already.',
  'jfcorr8 src/c8port.c c8_padkeys; the engine passes L3/R3 as joystick buttons 30/31 (sdlayer2.c reads buttons < 32), so a bit for them can be added to joyb'),
 (3, 'High', 'Us', 'Corridor 7 (ECWolf core)', 'A = Drop mine, L = Run. 2026-11-19: Start now opens the menu (patch_ec7text.py; it reached the game only through the SDL controller path before)', 'A = Run (as Wolfenstein and the OSD label), L = Drop mine (the stick strafes; OSD says "Strafe"), R2 = Attack, L2 = Visor mode (triggers are SDL axes 4/5 in this core)',
  'A labeled "Run" in the OSD drops a mine today; Wolfenstein on the same core runs on A. Visor mode and floor map have no button.',
  'Corridor7AlienInvasion\\games\\dnk\\ECWolf_CORR7\\ec7wolf.cfg (Joystick_Run, Joystick_Reload = drop mine, Joystick_Zoom = visor; axis binds as the hat ones, 32..37)'),
 (4, 'Medium', 'Us + Danik (jfSW)', 'Shadow Warrior and the four jfSW-core games', 'L2, R2, L3, R3 do nothing', 'R2 = Fire, L3 = Run on/off, R3 = Center view (Shadow Warrior: Inventory left/right could go on L2/R2 as Duke has them on the d-pad)',
  'EDuke32 and NBloodD fire on R2 and toggle run on L3; a player moving between the Build cores expects the same.',
  'jfsw src/_functio.h joystickdefaults_mister (slots 28..31 are Menu OK/Back, L3, R3 in the SDL driver), jfbuild src/sdlayer2.c misterjoyupdate (read axes 4/5 as buttons); our games through the same joyb bits'),
 (5, 'Medium', 'Us + Danik (ECWolf)', 'Wolfenstein 3D, Spear of Destiny, Corridor 7', 'R2 does nothing, L3/R3 nothing', 'R2 = Fire, L3 = Run on/off', 'Same reason as 4: R2 fires on 8 of the other cores.', 'ecwolf src/wl_play.cpp MiSTer control scheme (JoyAx(5)+1 for R2 as EC7Wolf\'s own default does); ec7wolf.cfg'),
 (6, 'Done 2026-12-08 (engine)', 'Us', 'Dark Forces (TheForceEngine)', 'Was: A = Use, B = Jump, Y = Crouch, X = Next weapon, L = Alt fire, L2 = quick thermal detonator, d-pad Left = Previous weapon', 'Done in the engine (Jess approved 2026-12-08): A = Jump, B = Use, L = Crouch, Y = Next weapon, X = Previous weapon, L2 = Alt fire; the quick detonator to d-pad Left. Still open: the core\'s J1 names (OSD Define page), "J1,Fire,Crouch,Jump,Use,Next Weapon,Prev Weapon,Automap,Menu,Menu OK,Menu Back;" with jn unchanged',
  'The only first-person core where A and B are the other way round from the Build games; crouch moves between L (Build) and Y here.', 'games/DarkForces/build-tools/patch_tfe_house.py (c_binds of TFE_MiSTer/misterInput.cpp); the J1 line in core/TheForceEngine.sv (RTL, not changed)'),
 (7, 'Medium', 'Danik (suggest)', 'Half-Life (Xash3D)', 'B = Duck, X = Use, Select = Next weapon', 'B = Use, L = Duck (L2 stays alt fire), Select = Map/scores or unchanged, X = Reload/Use',
  'Use is on B in every other first-person core; duck on L matches crouch on L in Build games.', 'Xash3D_MiSTer; upstream suggestion only'),
 (8, 'Low', 'Danik (suggest)', 'Quake, Quake II', 'B = Swim down / Crouch, L = Run or Walk, X/Y = Next/Previous weapon (Quake), Select = Scores / Help', 'L = Crouch (swim down), L3 = Run toggle (Quake) / walk (Quake II), X = Previous weapon, Y = Next weapon, Select = Scores is fine (no map)',
  'Quake has X = Next and Y = Previous: the reverse of ECWolf and Doom on the same pad (X = Previous, Y = Next) and of Build (Y = Next).', 'ChocolateQuake_MiSTer, YQuake2_MiSTer; upstream suggestion only'),
 (9, 'Low', 'Danik (suggest)', 'Carmageddon (Dethrace)', 'B = Accelerate, Y = Brake, A = Handbrake, R = Map, L = Repair', 'A = Accelerate, B = Brake, Y = Handbrake, X = Change view, L/R = Repair/Recover, Select = Map',
  'The other three racing cores accelerate on A, brake on B and keep Map on Select.', 'Dethrace_MiSTer; upstream suggestion only'),
 (10, 'Low', 'Nobody', 'Heretic, Hexen, Strife, Blood, Redneck, PowerSlave', 'Game-specific buttons differ from the core\'s OSD labels (A "Run" flies down in Heretic; X "Prev Weapon" jumps in Hexen/Strife)', 'Keep; document per game (the READMEs do). A core can only show one J1 list.',
  'The MiSTer OSD has one button list per core; several games per core cannot each have their own labels.', '-'),
 (11, 'Info', '-', 'All', 'D-pad walks and turns in Build/Wolf/Doom/Quake; selects weapons and items in Quake II, Half-Life, Dark Forces', 'Keep Danik\'s rule for the Build and Wolf cores (d-pad walks: it is also the menu control and the left stick presses it); the newer engines may keep quick-select.',
  'Changing the d-pad on the Build cores would cost the one-handed menu navigation and the stick-to-d-pad fallback (MH_StickDpad).', '-'),
 (12, 'Info', '-', 'All', 'Menu OK / Menu Back = the MiSTer menu\'s buttons of the controller (A/B on a Nintendo-layout pad)', 'Keep. Start always opens the game menu; Menu Back closes it.', 'Framework rule (hybrid README "Controls"); every core follows it.', '-'),
 (13, 'Medium', 'Us', 'Ion Fury, A.W.O.L. (to check the same way: NAM, WWII GI, Platoon Leader, Zombie Crisis, DukePlus)', 'Verified live with the pad log: Ion Fury puts Quick Swap Baton on L2 and R3 and nothing on L3; A.W.O.L. has nothing on X, L2, L3 and R3', 'A per-game table in the engine: Ion Fury L3 = Alt Fire; A.W.O.L. X / L2 / L3 / R3 = its own functions (flashlight, melee, lean) if its CON has them. NAM and the others: run the pad log once each.',
  'The engine has one pad table for every game of the core; a game that renamed or dropped the Duke functions leaves buttons dead.', 'eduke32 config.cpp CONFIG_SetGameControllerDefaults (misterButtons/misterAxes); test tools: MISTER_HYBRID_PADLOG=1 in the set env (patch_padlog.py), scratchpad keys/uinput_pad2.py + padstep.sh'),
 (14, 'Done 2026-12-02', 'Us', 'Turok (its own core)', 'Was: A = Jump and Next weapon at once, B = Previous weapon: the raw N64 A / B the menus need are asserted in play too (from source; not pressed live). L / R cycle weapons as well; Y, L2, L3, R3 unbound', 'Done: the raw N64 A / B reach the game only while a menu is up or the game is not in play (Turok/mister/gfx_mister.cpp, tengine.c turokMenuInputWanted); in play A = Jump only. B and Menu Back back out of the pause and options screens (g_turok_menu_cancel, as on the 3DS), Menu OK confirms. Still open: Y = Next weapon, X = Previous weapon, Walk on/off to L3',
  'Jumping switches the weapon today. Every other first-person core jumps on A without a side effect.',
  'Turok/mister/gfx_mister.cpp turok_mister_update_input (the N64_A / N64_B lines after the pad bindings); turok port/src/config.c turokPadSetDefaults'),
]
def mark_dev(ws, row, r):
    if r[1] in ('High',):
        for c in range(1, len(H5) + 1): ws.cell(row=row, column=c).fill = DEV
sheet(ws, H5, recs, [4, 10, 16, 30, 36, 46, 52, 52], mark=mark_dev)
ws.freeze_panes = 'A2'

# ------------------------------------------------------------- 6. Sources
ws = wb.create_sheet('Sources')
H6 = ['What', 'Where', 'Note']
src = [
 ('Danik\'s published ports (16 cores, 42 games)', 'https://github.com/ItsDanik/dnk_Distribution_MiSTer (ports.txt, README.md)', 'The database Downloader installs; the sets added here are not in it.'),
 ('Each core\'s button list and OSD options', 'https://github.com/ItsDanik/<Core>_MiSTer core/<Core>.sv (CONF_STR: J1, jn, O[], P2O[], T[] lines)', 'HEAD of each repository on 2026-11-18; the EDuke32, jfSW and ECWolf cores built here have the same lines.'),
 ('Each core\'s pad mapping (Danik)', 'https://github.com/ItsDanik/<Core>_MiSTer README.md, "Controls" table', 'Includes L2/R2/L3/R3, which the OSD list does not show.'),
 ('Framework rules', 'Hybrid_MiSTer README.md "OSD" and "Controls"; hps/mister_hybrid.h (MH_JOY_*, MH_ReadTriggers, MH_ReadStickButtons, MH_MenuButtons)', 'Local copy ~/ionfury/EDuke32_MiSTer/hybrid (WSL).'),
 ('EDuke32 game-side table', 'eduke32 source/duke3d/src/config.cpp CONFIG_SetGameControllerDefaults (misterButtons, misterAxes), source/build/include/mister.h', 'One table for every game of the core; cfg controller bindings ignored on the MiSTer.'),
 ('Shadow Warrior game-side table', 'jfsw src/_functio.h joystickdefaults_mister; src/config.c CONFIG_SetJoystickDefaults', 'Clone ~/ionfury/chk/jfSW_MiSTer.'),
 ('jfbuild pad-to-key layer', 'jfbuild src/sdlayer2.c misterjoyupdate / padkeys (d-pad = arrows, Menu OK = Enter, Start = Esc), include/sdlayer.h MISTERJOY_*', 'Tree ~/ionfury/tier2/jfwhaven/jfbuild (PR 03).'),
 ('TekWar, Witchaven, Witchaven II, Corridor 8', 'TekWar\\build-tools\\patch_tekpad.py; shared\\jf-mister-tools\\patch_whpad.py; ~/ionfury/tier2/jfwhaven2/src/whinp.c; ~/ionfury/tier2/jfcorr8/src/c8port.c', 'Staging Desktop\\EDUKE32.'),
 ('ECWolf game-side table', 'ecwolf src/wl_play.cpp controlScheme (MISTER_HYBRID block), src/mister/mister.h', 'Tree ~/ionfury/ECWolf_MiSTer/ecwolf.'),
 ('Corridor 7', 'Corridor7AlienInvasion\\games\\dnk\\ECWolf_CORR7\\ec7wolf.cfg (Joystick_* = SDL button index 0..7 in jn order R B A Y X L Select Start)', 'EC7Wolf\'s compiled-in defaults are jeddhor\'s Xbox layout; the cfg overrides them.'),
 ('Live test (EDuke32 core)', 'Done 2026-11-18 23:00-00:00 on the SS1 for A.W.O.L. and Ion Fury: a virtual pad (uinput_pad2.py: the 8 buttons, L2/R2 as BTN_TL2/TR2 + ABS_Z/RZ, L3/R3, sticks) through Main_MiSTer, the engine logging every game function edge (MISTER_HYBRID_PADLOG=1, patch_padlog.py)', 'The joystick word of the core was watched with tools/status.py too (R = slot 1, X = slot 6, A = slot 3, Select = slot 7, Start = slot 8). jfSW and ECWolf games: from source (their key tables), not pressed live.'),
 ('Turok (its own core)', 'Turok/core/Turok.sv (J1 Action 1..7, Menu; jn A, B, X, Y, L, R, Select, Start); Turok/mister/gfx_mister.cpp (pad_held_mask, turok_mister_update_input); turok port/src/config.c (turokPadSetDefaults, turokBindsSetDefaults), port/include/turok_padbinds.h', 'From source on 2026-12-02; not pressed live.'),
 ('This workbook', 'scratchpad keys\\make_xlsx.py (session 877f9e48)', 'Re-run to regenerate.'),
]
sheet(ws, H6, src, [36, 90, 70])
ws.freeze_panes = 'A2'

wb.save(out)
print('wrote', out)
