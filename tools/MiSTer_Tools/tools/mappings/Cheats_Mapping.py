"""Cheats on the MiSTer hybrid cores: every core's OSD "Cheats" page, what each entry does in every game on it,
and the games' own cheats (2026-11-25, Jess: "Research game cheats for all of the hybrid cores on the mister ...
and wire them into the core's own OSD cheat entries"; "Create a spreadsheet of the cheats").
Sources: each core's CONF_STR (core/<Core>.sv on github.com/ItsDanik, the local clones in ~/ionfury), the
game-side code (eduke32 mister_port.cpp UpdateCheats, jfsw cheats.c MiSTer_Cheats, ecwolf wl_debug.cpp
MiSTerCheats, our ports' mistercheats()), and the games' documented cheat codes. Output: Cheats_Mapping.xlsx.
usage: py -3.14 Cheats_Mapping.py Cheats_Mapping.xlsx"""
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
OURS = PatternFill('solid', fgColor='FFF2CC')      # a set added here
TODO = PatternFill('solid', fgColor='F8CBAD')      # not wired / needs a decision
DONE = PatternFill('solid', fgColor='E2EFDA')      # wired today
BODY = Font(name=F, size=10)
NOTE = Font(name=F, italic=True, size=9, color='555555')

def sheet(ws, headers, rows, widths, mark=None):
    ws.append(headers)
    for c in range(1, len(headers) + 1):
        cell = ws.cell(row=1, column=c); cell.fill = HEAD; cell.font = HEADF
        cell.alignment = Alignment(wrap_text=True, vertical='center'); cell.border = border
    for r in rows:
        if isinstance(r, str):
            ws.append([r]); row = ws.max_row
            ws.merge_cells(start_row=row, start_column=1, end_row=row, end_column=len(headers))
            ws.cell(row=row, column=1).fill = GROUP; ws.cell(row=row, column=1).font = GROUPF
            continue
        ws.append(list(r)); row = ws.max_row
        for c in range(1, len(headers) + 1):
            cell = ws.cell(row=row, column=c); cell.font = BODY; cell.border = border
            cell.alignment = Alignment(wrap_text=True, vertical='top')
        if mark: mark(ws, row, r)
    for i, w in enumerate(widths, 1):
        ws.column_dimensions[get_column_letter(i)].width = w
    ws.freeze_panes = 'A2'
    ws.row_dimensions[1].height = 36

# ------------------------------------------------------------------ 1. OSD cheat pages (the cores)
ws = wb.active; ws.title = 'OSD Cheat Pages'
H = ['Core', 'Entry', 'Kind', 'Status bit(s)', 'Label in the OSD', 'Source']
pages = {
 'ECWolf':        [('O', 35, 'God Mode'), ('T', 56, 'Give Weapons/Ammo/Keys'), ('T', 57, 'Next Level')],
 'EDuke32':       [('O', 35, 'God Mode'), ('O', 36, 'No Clipping'), ('O', 37, 'Show Full Map'), ('O', 38, 'No Monsters'),
                   ('T', 56, 'Give Everything'), ('T', 57, 'Give Weapons'), ('T', 58, 'Give Keys'), ('T', 59, 'Next Level')],
 'jfSW':          [('O', 33, 'God Mode'), ('O', 34, 'No Clipping'), ('T', 56, 'Give All'), ('T', 57, 'Next Level')],
 'NBloodD':       [('O', 35, 'God Mode'), ('O', 36, 'No Clipping (Blood, Redneck) / Slip Mode (PowerSlave)'), ('O', 37, 'Show Full Map (Blood, Redneck)'),
                   ('O', 38, 'No Monsters (Blood)'), ('T', 56, 'Give Everything (Blood, Redneck) / Give Items (PowerSlave)'),
                   ('T', 57, 'Give Weapons'), ('T', 58, 'Give Keys'), ('T', 59, 'Next Level (Blood, Redneck) / Show Full Map (PowerSlave)')],
 'CrispyDoom':    [('O', 32, 'God Mode'), ('O', 33, 'No Clipping'), ('O', 34, 'Infinite Ammo'), ('O', 35, 'Buddha'), ('O', 36, 'No Target'),
                   ('T', 56, 'Give All (IDKFA)'), ('T', 57, 'Kill All Monsters'), ('T', 58, 'Next Level'), ('T', 59, 'Full Map (IDDT)')],
 'DXXRebirth':    [('O', 26, 'Invulnerability'), ('O', 27, "Robots Don't Fire"), ('O', 28, 'Rapid Fire'), ('O', 29, 'Ghost (No Clipping)'),
                   ('O', 30, 'Turbo'), ('O', 31, 'Homing Weapons (Descent II)'), ('O', 32, 'Bouncy Weapons (Descent II)'), ('O', 33, 'Robots Kill Robots (Descent II)'),
                   ('T', 56, 'Give All')],
 'ChocolateQuake':[('O', 28, 'God Mode'), ('O', 29, 'No Clipping'), ('O', 30, 'Invisible to Monsters'),
                   ('T', 56, 'All Weapons and Keys'), ('T', 57, 'Quad Damage'), ('T', 58, 'Full Health and Armor'), ('T', 59, 'Next Level')],
 'YQuake2':       [('O', 25, 'God Mode'), ('O', 26, 'No Clipping'), ('O', 27, 'Invisible to Monsters'), ('O', 28, 'Infinite Ammo'),
                   ('T', 56, 'Give All'), ('T', 57, 'Quad Damage'), ('T', 58, 'Invulnerability'), ('T', 59, 'Next Level')],
 'Xash3D':        [('O', 27, 'God Mode'), ('O', 28, 'No Clip'), ('O', 29, 'Invisible to Monsters'), ('T', 56, 'Give All Weapons'), ('T', 57, 'Long Jump Module')],
 'TheForceEngine':[('O', 32, 'God Mode'), ('O', 33, 'Freeze Enemies'), ('O', '35:34', 'Map: Normal / Full / Full + Ledges / Full + Unexplored'),
                   ('O', 36, 'Bug Mode'), ('O', 37, 'Climb Anything'), ('O', 38, 'No Clipping'), ('O', 39, 'Fly'), ('O', 40, 'One-Hit Kills'), ('O', 41, 'Full Bright')],
 'Dethrace':      [('O', 29, 'Invulnerability'), ('T', 56, 'Instant Repair'), ('T', 57, 'Extra Credits'), ('T', 58, 'Finish Lap')],
 'OpenMotoRacer': [('O', 32, 'All Tracks'), ('O', 33, 'Reverse Tracks'), ('O', 34, 'Pocket Bikes'), ('O', 35, 'No Time Limit'), ('O', 36, 'Slow Rivals')],
 'OpenScreamer':  [('O', 29, 'Frozen Countdown (Screamer)'), ('O', 30, 'Mirrored (Screamer)'), ('O', 31, 'Upside Down (Screamer)'), ('O', '33:32', 'Props: Normal / Set 2 / Set 3 (Screamer)'),
                   ('O', 34, 'Afterburner Difficulty (Screamer)'), ('T', 56, 'Unlock the Bullet (Screamer) / Unlock All Tracks (Screamer 2)'),
                   ('T', 57, 'Unlock All Tracks (Screamer) / Unlock Fifth Cars (Screamer 2)'), ('T', 58, 'Unlock All Leagues (Screamer 2)')],
 'ReNFS':         [('O', 30, 'Mirrored Tracks'), ('O', 31, 'Rally Tracks'), ('O', 32, 'Lost Vegas'), ('O', 33, 'Warrior Car'), ('O', 34, 'Unlock All'),
                   ('O', 35, 'Turbo'), ('O', 36, 'Nitro (R3)'), ('O', 37, 'Explode (Horn)'), ('O', 38, 'No Mercy')],
}
rows = []
for core, entries in pages.items():
    for kind, bit, label in entries:
        rows.append((core, 'O[%s]' % bit if kind == 'O' else 'T[%d]' % bit, 'toggle (stays on)' if kind == 'O' else 'trigger (once per selection)',
                     str(bit), label, 'core/%s.sv CONF_STR (ItsDanik/%s_MiSTer)' % (core, core if core != 'NBloodD' else 'NBlood')))
sheet(ws, H, rows, [16, 10, 22, 12, 60, 44])
ws.append([]); ws.append(['The OSD page is fixed in each core\'s FPGA bitstream: a game on a core can only act on the entries that core has, under their labels. '
                          'A toggle is read every frame (MH_OSDStatus bit); a trigger fires once each time the player selects it (MH_OSDTriggers). '
                          'OSD settings are saved per game, so one game\'s cheats do not switch another\'s on.'])
ws.cell(row=ws.max_row, column=1).font = NOTE; ws.merge_cells(start_row=ws.max_row, start_column=1, end_row=ws.max_row, end_column=6)

# ------------------------------------------------------------------ 2. What each entry does, game by game
ws = wb.create_sheet('Games')
H2 = ['Game(s)', 'Core (set)', 'Entry -> what it does in this game', 'Status', 'Where (source)']
G = []
G.append('DANIK\'S OWN GAMES: wired by him in the port; the OSD labels say what they do')
G += [
 ('Wolfenstein 3D; Spear of Destiny; SoD Return to Danger; SoD Ultimate Challenge', 'ECWolf (ECWolf)',
  'God Mode -> godmode. Give Weapons/Ammo/Keys -> all weapons, ammo, keys (MLI). Next Level -> level completed.', 'Danik', 'ecwolf/src/wl_debug.cpp MiSTerCheats'),
 ('Duke Nukem 3D; Duke It Out in D.C.; Life\'s a Beach; Nuclear Winter; Duke!ZONE II; Penthouse Paradise', 'EDuke32 (EDuke32)',
  'God Mode -> DNKROZ. No Clipping -> DNCLIP. Show Full Map -> DNSHOWMAP (again every level). No Monsters -> Monsters: Off. '
  'Give Everything -> DNSTUFF. Give Weapons -> DNWEAPONS. Give Keys -> DNKEYS. Next Level -> level end. Refused at "Damn I\'m Good", in demos and multiplayer.',
  'Danik', 'eduke32/source/duke3d/src/mister_port.cpp UpdateCheats'),
 ('Shadow Warrior; Wanton Destruction; Twin Dragon', 'jfSW (jfSW)',
  'God Mode -> GodMode (SWCHAN). No Clipping -> PF_CLIP_CHEAT (SWGHOST). Give All -> ItemCheat (SWGIMME). Next Level -> the next level with the bonus screen.',
  'Danik', 'jfsw/src/cheats.c MiSTer_Cheats'),
 ('Blood; Cryptic Passage; Redneck Rampage; Rides Again; PowerSlave (Exhumed)', 'NBloodD (NBloodD)',
  'The labels switch with the game (the core hides entries per game): God Mode, No Clipping / Slip Mode, Show Full Map, No Monsters, Give Everything / Items, Give Weapons, Give Keys, Next Level / Show Full Map.',
  'Danik', 'NBlood_MiSTer core; the game code is Danik\'s'),
 ('Doom; Doom II; Final Doom; SIGIL; SIGIL II; NRFTL; Master Levels; Heretic; Hexen; Deathkings; Strife', 'CrispyDoom (CrispyDoom)',
  'God Mode (IDDQD), No Clipping (IDCLIP), Infinite Ammo, Buddha, No Target; Give All (IDKFA), Kill All Monsters, Next Level, Full Map (IDDT). Heretic/Hexen/Strife take their own equivalents.',
  'Danik', 'CrispyDoom_MiSTer'),
 ('Descent; Descent II', 'DXXRebirth (DXXRebirth)',
  'Invulnerability, Robots Don\'t Fire, Rapid Fire, Ghost (No Clipping), Turbo; Descent II also Homing / Bouncy Weapons, Robots Kill Robots; Give All.', 'Danik', 'DXXRebirth_MiSTer'),
 ('Quake; Scourge of Armagon; Dissolution of Eternity', 'ChocolateQuake (ChocolateQuake)',
  'God Mode, No Clipping, Invisible to Monsters (notarget); All Weapons and Keys, Quad Damage, Full Health and Armor, Next Level.', 'Danik', 'ChocolateQuake_MiSTer'),
 ('Quake II; The Reckoning; Ground Zero', 'YQuake2 (YQuake2)',
  'God Mode, No Clipping, Invisible to Monsters, Infinite Ammo; Give All, Quad Damage, Invulnerability, Next Level.', 'Danik', 'YQuake2_MiSTer'),
 ('Half-Life; Opposing Force; Blue Shift', 'Xash3D (Xash3D)', 'God Mode, No Clip, Invisible to Monsters; Give All Weapons, Long Jump Module.', 'Danik', 'Xash3D_MiSTer'),
 ('Dark Forces', 'TheForceEngine (TheForceEngine)',
  'God Mode (LAIMLAME), Freeze Enemies, Map Normal/Full/Full+Ledges/Full+Unexplored (LACDS), Bug Mode (LABUG), Climb Anything, No Clipping, Fly, One-Hit Kills, Full Bright.', 'Danik', 'TheForceEngine_MiSTer'),
 ('Carmageddon; Splat Pack', 'Dethrace (Dethrace)', 'Invulnerability; Instant Repair, Extra Credits, Finish Lap.', 'Danik', 'Dethrace_MiSTer'),
 ('Moto Racer', 'OpenMotoRacer (OpenMotoRacer)', 'All Tracks, Reverse Tracks, Pocket Bikes, No Time Limit, Slow Rivals.', 'Danik', 'OpenMotoRacer_MiSTer'),
 ('Screamer; Screamer 2', 'OpenScreamer (OpenScreamer)', 'Screamer: Frozen Countdown, Mirrored, Upside Down, Props, Afterburner Difficulty, Unlock the Bullet, Unlock All Tracks. Screamer 2: Unlock All Tracks, Fifth Cars, All Leagues.', 'Danik', 'openscreamer_MiSTer'),
 ('Need for Speed SE', 'ReNFS (ReNFS)', 'Mirrored Tracks, Rally Tracks, Lost Vegas, Warrior Car, Unlock All, Turbo, Nitro (R3), Explode (Horn), No Mercy.', 'Danik', 'ReNFS_MiSTer'),
]
G.append('SETS ADDED HERE ON THE EDUKE32 CORE: the engine\'s cheat code is Danik\'s, the same for every CON game')
G += [
 ('Ion Fury', 'EDuke32 (EDuke32_FURY)', 'The Duke entries through the engine\'s cheat table: God Mode, No Clipping, Show Full Map, No Monsters, Give Everything / Weapons / Keys, Next Level. Ion Fury\'s own codes are its CON\'s.',
  'inherited (engine), unverified in play', 'mister_port.cpp UpdateCheats -> Cheat()'),
 ('NAM; WWII GI; Platoon Leader; Zombie Crisis; DukePlus; A.W.O.L.; Electric Highways; Borg Nukem; Plunder and Pillage; Age of Evil; Liquidator', 'EDuke32 (EDuke32_*)',
  'The same eight entries through the engine: god, clip, map, monsters, give everything/weapons/keys, next level. What "everything" is comes from each game\'s CON.',
  'inherited (engine), unverified in play', 'mister_port.cpp UpdateCheats'),
 ('Extreme Paintbrawl', 'EDuke32 (EDuke32_PAINTBRAWL)',
  'God Mode -> not tagged (engine god). No Clipping -> walk through walls. Show Full Map. No Monsters -> no bots (an empty arena). Give Everything -> paint and health. Next Level -> the next arena.',
  'inherited (engine), unverified in play', 'mister_port.cpp UpdateCheats'),
]
G.append('SETS ADDED HERE ON THE JFSW CORE (God Mode 33, No Clipping 34, T56 Give All, T57 Next Level)')
G += [
 ('TekWar', 'jfSW (jfSW_TEKWAR)', 'God Mode -> TOGGLE_GODMODE. No Clipping -> misternoclip (the move code). Give All -> all eight guns, full ammo, full health. Next Level -> the mission\'s next map.',
  'wired (ours, 2026-11-19)', 'jftekwar/src/tekmsc.c mistercheats'),
 ('Witchaven', 'jfSW (jfSW_WHAVEN)', 'God Mode -> hits ignored (mistergod, healthpic). No Clipping -> misternoclip. Give All -> SCOOTER + MOMMY + WANGO (weapons, potions, spells). Next Level -> the level\'s exit.',
  'wired (ours, 2026-11-19)', 'jfwhaven/src/whinp.c mistercheats'),
 ('Witchaven II', 'jfSW (jfSW_WHAVEN2)', 'God Mode -> godmode. No Clipping -> misternoclip. Give All -> WEAPONS + POTIONS + SPELLS. Next Level -> the level warp.',
  'wired (ours, 2026-11-19)', 'jfwhaven2/src/whinp.c mistercheats'),
 ('Corridor 8: Galactic Wars', 'jfSW (jfSW_CORR8)', 'God Mode -> cheatGodMode. No Clipping -> misternoclip. Give All -> every ammo type full, full health. Next Level -> GAM_nextLevel.',
  'wired (ours, 2026-11-19)', 'jfcorr8/src/corr7gam.c mistercheats'),
 ('Rise of the Triad (rottexpr and Taradino sets)', 'jfSW (jfSW_ROTT, jfSW_ROTTTARA)', 'God Mode -> the game\'s god mode (CHOJIN, DoGodMode). No Clipping -> the fly powerup (mercury mode, FLYBOY), kept up while the entry is on (Jess, 2026-11-25; the label can only change in the core: Corridor7AlienInvasion/build-tools/ECWolf.sv.cheats). Give All -> HUNTPACK (all keys, armor, 100% health, MP40, heatseeker) + Items Aplenty. Next Level -> end the current level (GOARCH).',
  'wired (2026-11-25); the jfSW core lines of 2026-12-04 built + installed (rott 8a6917fe, taradino), the core rbf pending', 'games/RiseoftheTriad/build-tools/patch_rottcheats.py and patch_taradino_mister.py -> rt_debug.c MiSTerCheats. 2026-12-04: the core ROTT lines (menu-mask bit 2): Dog Mode, Shrooms Mode, Elasto Mode, God Powerup (powerups kept up while On), Fog (LONDON/NODNOL), Full Map (CARTIER, revealed when On).'),
 ('Fate', 'jfSW (jfSW_FATE)', 'God Mode -> health and armor held at 1000 (the demo F8 too). No Clipping -> gMisterNoClip: the player walks through walls (added 2026-12-04). Give All -> the three guns, 250 rounds each, the keys, full health. Next Level -> the demo maps in order (START, POWER, POWER2, BASMENT).',
  'wired (ours; No Clipping 2026-12-04, unverified)', 'games/Fate/build-tools/src/fboard.c update_gameplay, fplayer.c'),
 ('Rock\'n Shaolin', 'jfSW (jfSW_SHAOLIN)', 'God Mode -> player status 5 (no damage, ammo and mana held). No Clipping -> lsp_osdclip in the player move. Give All -> every weapon\'s ammo 160, mana and health full. Next Level -> the stats screen then the next map.',
  'wired (ours)', 'games/RocknRollShaolin/build-tools/src/lsp_input.c, lsp_game.c lsp_processframe, lsp_player.c'),
 ('Turok: Dinosaur Hunter', 'jfSW (jfSW_TUROK, the menu entry) and its own Turok core', 'God Mode -> CHEATFLAG_INVINCIBILITY. No Clipping -> the game\'s Fly Mode (no walls to pass in the N64 engine; Fly Mode lifts the player). Give All -> all weapons + all keys flags on. Next Level -> the next level\'s start (the game\'s own warp cheats, levels 1..7). '
  'The Turok core\'s Cheats page has these plus Spirit Mode, Unlimited Ammo, Infinite Lives, Full Map, Big Heads, Tiny Enemies, Pen and Ink, Purdy Colors, Disco Mode, Quack Mode (bits 35..44, read only on that core).',
  'built + installed 2026-12-04 (turok 37ed29f8 on both sets, _Other/Turok_20261204.rbf; the jfSW core copy of the extras in dnk-jfSW_20261204.rbf once installed), unverified in play', 'Turok/mister/gfx_mister.cpp turok_osd_cheats (menu-mask bit 1 shows the jfSW core lines), mister/patch_turok_cheats.py -> tengine.c, core/Turok.sv'),
 ('Skilander', 'jfSW (jfSW_SKILANDER)', 'The game has no cheats of its own (a Lua-scripted Build game); nothing to switch. The four entries do nothing.',
  'no equivalent', 'jfskilander/src (no cheat code)'),
]
G += [
 ('Duke Nukem 3D and the sets on the EDuke32 core (Ion Fury, NAM, WWII GI, the add-ons)', 'EDuke32 (all 12 sets + Fury)', 'Three more lines (2026-12-04): Unlock Doors (DNUNLOCK), Give Inventory (DNITEMS), Steroids (DNHYPER), run once each time a line goes On. A.W.O.L. handles them through its EVENT_ACTIVATECHEAT like the others.',
  'game side built + installed 2026-12-04 (eduke32 45dfdb7a, fury fd214f0a); the EDuke32 core rbf compiling', 'EDuke32/build-tools/patch_cheatsextra.py -> duke3d/src/mister_port.cpp CheatPulses; core/EDuke32.sv O[39..41] (fork WindyCityJess/EDuke32_MiSTer, branch mister-cheats)'),
 ('Shadow Warrior; Wanton Destruction; Twin Dragon', 'jfSW (jfSW)', 'One more line (2026-12-04): Full Map (SWMAP), as it stands (menu-mask bit 3).',
  'built + installed 2026-12-04 (jfSW 3bc7c777); the core rbf pending', 'ShadowWarrior/build-tools/patch_swcheatsextra.py -> cheats.c MiSTer_Cheats, mister_port.c'),
]
G.append('SETS ADDED HERE ON THE ECWOLF CORE (God Mode 35, T56 Give Weapons/Ammo/Keys, T57 Next Level)')
G += [
 ('Corridor 7: Alien Invasion', 'ECWolf (ECWolf_CORR7)', 'God Mode -> godmode. Give Weapons/Ammo/Keys -> all weapons and ammo (GiveAllWeaponsAndAmmo) + the two keys (GiveCorridor7Cheat). Next Level -> level completed.',
  'wired today (2026-11-25), unverified', 'Corridor7AlienInvasion/build-tools/patch_ec7cheats.py -> wl_debug.cpp MiSTerCheats'),
 ('Dune II', 'ECWolf (ECWolf_DUNE2)', 'God Mode -> the player\'s units and structures take no damage. Give Weapons/Ammo/Keys -> 5000 credits (the silo cap lifted to them). Next Level -> the mission is won (OpenDUNE\'s force-win). '
  'Prepared for a core with two more entries (status bits 36 Control Enemy Units = debug_game at run time, 37 No Fog): read by the game already, the CONF_STR lines in Corridor7AlienInvasion/build-tools/ECWolf.sv.cheats; they need an FPGA core build.',
  'wired today (2026-11-25), unverified', 'Dune2/build-tools/patch_opendune_cheats.py'),
]
G.append('SETS ADDED HERE ON THE RENFS CORE (its nine entries are Need for Speed\'s)')
G += [
 ('OutRun (CannonBall)', 'ReNFS (ReNFS_OUTRUN)', 'Turbo -> the race timer frozen (infinite time; not in Time Trial, frozen anyway). Rally Tracks -> the Japanese tracks from the next game (the Japanese ROMs load the first time). '
  'The other seven entries (Need for Speed\'s) do nothing. Jess picked the pairing (option A, 2026-11-25).',
  'wired today (2026-11-25), unverified', 'Outrun/build-tools/patch_cannonball_mister.py -> main.cpp mister_osd_cheats'),
]
def mark(ws, row, r):
    st = r[3]
    fill = DONE if st.startswith('wired today') else TODO if ('PROPOSED' in st or st.startswith('no equivalent')) else OURS if ('ours' in st or 'inherited' in st) else None
    if fill:
        for c in range(1, 6): ws.cell(row=row, column=c).fill = fill
sheet(ws, H2, G, [40, 24, 90, 26, 44], mark)
ws.append([]); ws.append(['Yellow: sets added here. Green: wired today (not yet verified in play). Red: nothing wired or a decision needed. "Danik": the game came with the core and its cheats are the port author\'s.'])
ws.cell(row=ws.max_row, column=1).font = NOTE; ws.merge_cells(start_row=ws.max_row, start_column=1, end_row=ws.max_row, end_column=5)

# ------------------------------------------------------------------ 3. The games' own cheats (typed in the game), for reference
ws = wb.create_sheet('Game Cheat Codes')
H3 = ['Game', 'How', 'Codes / switches', 'Source']
C = [
 ('Rise of the Triad', 'Type while playing; DIPSTICK first (enables the codes), then', 'CHOJIN god mode; TOOSAD god powerup; FLYBOY mercury (fly); BOING elasto; BADTRIP shrooms; WOOF dog mode; GOTO level warp; GOOBERS back to level 1 with the pistol; '
  'SIXTOYS keys, armor, health; HUNTPACK keys, armor, health, MP40, heatseeker; SLACKER three keys and health; GOARCH end the level; REEN re-enter; SPEED run fast; PANIC normal; '
  'SHOOTME bullet-proof armor; BURNME fire-proof; LUNGDUNG gas mask; 86ME kill; weapons: JOHNWOO, PLUGEM, VANILLA, HOTTIMES, BOOZE, FIREBOMB, BONES, SEEYA, SPLIT, KESOFDEATH, HOMERUN, CUJO; RIDE missile cam; CARTIER full map; MAESTRO jukebox; DIMON / DIMOFF; LONDON / NODNOL fog',
  'rottexpr src/rt_debug.c cheat table (codes are stored reversed there)'),
 ('Dune II (OpenDUNE)', 'No codes in the game. opendune.ini in the set folder:', 'debug_game=1 select and command the enemy\'s units, hints off; debug_scenario=1 no fog, game frozen (map viewer); debug_skip_dialogs=1 straight to the house pick; '
  'dune2_enhanced=0 the original\'s bugs back (the Deviator keeping units, no AI payback); startport_unit_cap=1. Game speed: Options > Game speed (OPTIONS.CFG).', 'OpenDUNE src/opendune.c, enhancement.txt'),
 ('TekWar', 'Keyboard (Num Lock keys) in the game', 'The num-pad cheat keys of the DOS game (tekmsc.c "cheat num lock keys"); the OSD page covers god, clip, give all, next map.', 'jftekwar/src/tekmsc.c'),
 ('Witchaven', 'Type while playing', 'SCOOTER weapons; MOMMY potions; WANGO spells; GOONIES / level warps (checkcheat in whinp.c).', 'jfwhaven/src/whinp.c checkcheat'),
 ('Witchaven II', 'Type while playing', 'WEAPONS; POTIONS; SPELLS; level warp cheats (checkcheat in whinp.c).', 'jfwhaven2/src/whinp.c checkcheat'),
 ('Corridor 7; Corridor 8', 'Keys while playing (GAM_checkCheats / wl_debug)', 'Corridor 8: god mode and unlimited ammo toggles (corr7gam.c). Corridor 7 (ECWolf): the debug keys (backspace + key) and I = item cheat.', 'jfcorr8/src/corr7gam.c; EC7Wolf/src/wl_debug.cpp'),
 ('Duke Nukem 3D (and the EDuke32 sets)', 'Type while playing', 'DNKROZ god; DNCLIP; DNSTUFF; DNWEAPONS; DNKEYS; DNITEMS; DNINVENTORY; DNSCOTTY##; DNSHOWMAP; DNMONSTERS; DNCOORDS; DNRATE; DNBETA; DNTODD; DNALLEN; DNDEBUG; DNVIEW; DNHYPER; DNCASHMAN; DNUNLOCK; DNCOSMO; DNSKILL#; DNCGS. Not at "Damn I\'m Good".', 'eduke32 cheats table'),
 ('Shadow Warrior', 'Type while playing', 'SWCHAN god; SWGHOST no clip; SWGIMME all; SWTREK## level warp; SWGREED everything; SWMAP; SWLOC; SWRES; SWSTART; SWSAVE', 'jfsw cheats.c'),
 ('Blood', 'Type while playing', 'MPKFA god; CAPINMYASS; NOCAPINMYASS; EVA GALLI no clip; BUNZ weapons+items; CALGON level; LARA CROFT infinite ammo; SPORK health; SATCHEL; MARIO ##; MONTANA; GRISWOLD; KEVORKIAN; IDAHO; LIEBERMAN; ONERING; RATE; KRUEGER; SPIELBERG; FUNKY SHOES; JOJO; CLARICE; GATEKEEPER; FORK YOU; MCGEE; COUSTEAU; EDMARK; KEYMASTER; TEQUILA; GOONIES', 'NBlood cheat table'),
 ('Doom family (Crispy Doom)', 'Type while playing', 'Doom: IDDQD, IDKFA, IDFA, IDCLIP (IDSPISPOPD), IDDT, IDCLEV##, IDBEHOLD[VSIARL], IDMUS##, IDCHOPPERS, IDMYPOS. Heretic: QUICKEN, RAMBO, SKEL, KITTY, RAVMAP, ENGAGE##, SHAZAM, PONCE, GIMME[A-J]#, NOISE, TICKER, COCKADOODLEDOO. '
  'Hexen: SATAN, NRA, CLUBMED, INDIANA, LOCKSMITH, SHERLOCK, CASPER, DELIVERANCE, VISIT##, BUTCHER, MAPSBACO, WHERE, PIG, SHADOWCASTER#, MRJONES, NOISE. Strife: OMNIPOTENT, BOOMSTIX, JIMMY, GRIPPER, STONECOLD, TOPO, ELVIS, RIFT##, SPIN##, DOTS, SCOOT#, PUMPUP, LEGO', 'Chocolate/Crispy Doom cheat tables'),
 ('Quake; Quake II; Half-Life', 'Console (~)', 'Quake: god, noclip, notarget, impulse 9 (all weapons and keys), impulse 255 (quad), give h 100, map eXmY, fly. Quake II: god, noclip, notarget, give all, give quad, map ... Half-Life: sv_cheats 1 then god, noclip, notarget, impulse 101 (all weapons), give item_longjump', 'the engines\' consoles'),
 ('Descent; Descent II', 'Type while playing', 'Descent: GABBAGABBAHEY enables cheats; then SCOURGE (all weapons), MITZI (keys), RACERX (invulnerable), GUILE (cloak), TWILIGHT (shields), FARMERJOE (level warp), BIGRED (homing), BRUIN (extra life), FLASH (show path), AHIMSA (robots don\'t fire), PORGYS (mega). '
  'Descent II: GABBAGABBAHEY, MOTHERLODE (all), ALMIGHTY (invulnerable), HONESTBOB (keys), BITTERSWEET, CURRYGOAT (all weapons), ZINGERMANS (fly), EATANGELOS (homing), ERICAANNE (bouncy), JOSHUAAKIRA (full map), WHAMMAZOOM (level warp), FREESPACE (cloak), SPANIARD (kill robots), LPNLIZARD (homing), ORALGROOVE (helpers), DUDDABOO, HELPVISHNU (shields), SILKWING (afterburner), ALIFALAFEL (accessories), GOWINGNUT (turbo), GODZILLA (robots kill robots), IMAGESPACE (destroy robots)', 'DXX-Rebirth cheat tables'),
 ('Wolfenstein 3D; Spear of Destiny (ECWolf)', 'Keys while playing', 'M-L-I together (health, ammo, keys); Backspace + key debug keys (needs the debug mode: Backspace + Tab, or -goobers / "cheats on" in ECWolf); I.L.M. in SoD. ECWolf also "god", "noclip", "mli" console-like cheats in its menu with the debug flag', 'ecwolf wl_debug.cpp'),
 ('Dark Forces (The Force Engine)', 'Type while playing', 'LACDS full map; LAIMLAME invulnerability; LANTFH next level; LAPOGO fly / no gravity; LABUG bug mode; LAUNLOCK everything; LASKIP skip mission; LAREDLITE freeze enemies; LASECBASE etc. level warps; LAOSKAM; LABRADY; LAMAXOUT; LADATA; LACAT', 'TFE cheat list'),
 ('Carmageddon (Dethrace)', 'Type while playing', 'IWISHIHADAMIKE, NAUGHTYBITS, BIGBOTTOM ... (the PC codes differ by version: the Dethrace table lists them; the OSD entries cover invulnerability, repair, credits, lap)', 'dethrace cheat table'),
 ('OutRun (CannonBall)', 'Settings menu', 'No cheats. Settings > Game Engine: Freeze Timer (infinite time), Fix Original Bugs, Japanese Tracks, Level Objects, Time difficulty (DIP)', 'cannonball config.hpp'),
 ('Extreme Paintbrawl', 'EDuke32 engine codes (DN*)', 'The Duke codes work through the engine (DNKROZ, DNCLIP, DNSHOWMAP, DNSTUFF, DNSCOTTY##); the game itself shipped no cheats.', 'eduke32 engine'),
 ('Turok: Dinosaur Hunter', 'Enter Cheat screen (pause menu), then switch each on in the Cheats menu', 'The port\'s table (loadsave.c cht_*): Invincibility DDDNSTBR (as the N64 letters, spelled in the port\'s key codes); Spirit Mode; All Weapons; Unlimited Ammo; Big Heads; All Map; Tiny Enemies; Pen and Ink; Purdy Colors; Disco; Quack; Fly; Infinite Lives; All Keys; level warps 1..8 and the four bosses; Gallery; Credits; The Big Cheat (everything). Published N64 codes: Infinite Lives FRTHSTHTTRLSCK, All Weapons CMGTSMMGGTS, Big Cheat NTHGTHDGDCRTDTRK (sources disagree by platform).', 'turok-port src/PR/tengine/loadsave.c, cheats.h; cheathappens.com, retro gamer'),
 ('Ion Fury', 'Options > Cheats > Enter Cheat Code', 'IMGOD god mode; IMAFK all weapons, ammo, keys; IMD4N both; IMFREE no clipping; IMLOST full map; IMREALBUILDER debug data. The OSD page covers god, clip, map, give, next level.', 'gameranx / gamepur lists (check in game)'),
 ('A.W.O.L.', 'Typed codes are disabled by the game (quote 254 "Cheat codes are disabled")', 'The CON handles EVENT_ACTIVATECHEAT (CHEAT_STUFF, ITEMS, HYPER = infinite sprint, WEAPONS, INVENTORY, KEYS, COMEGETSOME), so the OSD page\'s Give Everything / Weapons / Keys reach it through the engine; God Mode, No Clipping, Full Map, Next Level are engine-side. Unverified in play.', 'awol.grp data/awol_player.con, awol_ui.con'),
 ('Fate', 'F8 in the demo (god mode)', 'The demo has no typed codes; the OSD page gives god, no clipping, everything, the next map.', 'games/Fate/build-tools/src/fboard.c'),
 ('Rock\'n Shaolin', 'none in the game', 'No typed codes found in the recovered game; the OSD page gives god, no clipping, everything, the next map.', 'games/RocknRollShaolin/build-tools/src'),
 ('The Terminator: Future Shock; SkyNET (DOS; a MiSTer port is planned, Terminator/)', 'Type while playing; GARBLE first (turns the codes on and off), then',
  'WILLNOTSTOP invincibility; ARNOLD all weapons; SLUGS full ammo; SURGERY full health; SUPERUZI the super uzi; ILLBEBACK skip to the next scene; NITROUS speeds the game up; ICANTSEE shows the viewscreen. '
  'For the port OSD page: God Mode = WILLNOTSTOP, Give All = ARNOLD + SLUGS + SURGERY + SUPERUZI, Next Level = ILLBEBACK; NITROUS and ICANTSEE as extra lines.', 'Jess, 2026-12-04 (pasted list); skynet-godot reads the rules from the DOS exe'),
 ('Skilander', 'none', 'The game has no cheats.', 'jfskilander'),
]
sheet(ws, H3, C, [30, 34, 120, 36])
ws.append([]); ws.append(['Core check 2026-12-04 19:30: with God Mode, No Clipping and the ROTT line Dog Mode preset in config/jfSW_WHAVEN.CFG, the new jfSW core (dnk-jfSW_20261204.rbf) handed Witchaven status 00002006b5000004: god 1, noclip 1, bit 45 set. The OSD bits reach the games; what the workbook calls unverified is the in-game effect, for Jess to play.'])
ws.cell(row=ws.max_row, column=1).font = NOTE; ws.merge_cells(start_row=ws.max_row, start_column=1, end_row=ws.max_row, end_column=4)
ws.append([]); ws.append(['Codes listed from the ports\' own cheat tables where read (ROTT, Duke, Shadow Warrior, Witchaven, Corridor 8, OpenDUNE, CannonBall); the rest are the games\' well-known lists and should be checked against each port\'s table before being relied on.'])
ws.cell(row=ws.max_row, column=1).font = NOTE; ws.merge_cells(start_row=ws.max_row, start_column=1, end_row=ws.max_row, end_column=4)

# ------------------------------------------------------------------ 4. Decisions
ws = wb.create_sheet('Needs Approval')
H4 = ['Item', 'Why it needs you', 'Options']
D = [
 ('OutRun on the ReNFS core (DECIDED 2026-11-25: option A, wired)', 'The core\'s nine cheat entries are Need for Speed\'s.', 'Turbo = infinite time, Rally Tracks = Japanese tracks; the rest do nothing.'),
 ('Rise of the Triad: No Clipping (DECIDED 2026-11-25: the fly powerup, wired)', 'The label lives in the jfSW core\'s bitstream; renaming it needs a Quartus build of the core.',
  'Wired under the core\'s label; the proposed renamed line is in Corridor7AlienInvasion/build-tools/ECWolf.sv.cheats.'),
 ('Dune II ini switches (DONE 2026-12-02: both lines are in the OSD, dnk-ECWolf_20261202.rbf; unverified in play)', 'The ECWolf core\'s three cheat entries are all used. Two more (Control Enemy Units, No Fog) are read by the game on status bits 36/37 and written as CONF_STR lines, but adding them to the OSD needs a Quartus build of the ECWolf core, not available here.',
  'Until a core build: opendune.ini is the way to set them. debug_skip_dialogs and dune2_enhanced stay ini-only by design (start-up only / unsafe mid-mission).'),
 ('A new core bitstream (DONE 2026-12-04: jfSW, EDuke32, Turok and ECWolf rebuilt with their game lines)', 'Labels that fit a game (e.g. "Credits" for Dune II, ROTT\'s Dog Mode / Shrooms / Elasto, Duke\'s Unlock Doors) need a CONF_STR change in the FPGA core. Turok\'s own core got its full Cheats page 2026-12-04; Danik\'s cores (jfSW, EDuke32, ECWolf, NBloodD, CrispyDoom) serve many games each, so an extra line is shared by all of them, and the menu masks can hide at most four game lines.',
  'Jess approved 2026-12-04 and it is done: the WindyCityJess forks were rebuilt (jfSW_MiSTer, EDuke32_MiSTer, ecwolf_MiSTer, NBlood_MiSTer) with extra generic lines ("Cheat 5".."Cheat 8" named per game in the README), or leave the four generic entries as they are.'),
]
sheet(ws, H4, D, [34, 80, 90])
wb.save(out)
print('wrote', out)
