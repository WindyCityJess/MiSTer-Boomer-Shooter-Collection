"""Descent / Descent II (DXX-Rebirth) on the MiSTer: Options > Gameplay "Screen flashes" (QOL.txt "View bob / sway /
flash toggles", one of Jess's priority items, 2026-12-16). The ship has no head bob; the full-screen flashes are
its version of it: red when hit, blue when shields are taken, white from a nearby explosion, all through
PALETTE_FLASH_ADD. Unchecked, PALETTE_FLASH_ADD adds nothing. On by default (the game as it was); saved in the
pilot's .plr toggles as "screenflashes", as Persistent Debris is. WindyCityJess, written with AI assistance,
2026-12-16. Idempotent. usage: patch_dxxflash.py <dxxrebirth tree>"""
import os, sys
TAG = 'patch_dxxflash.py'

def patch(rel, edits):
    p = os.path.join(sys.argv[1], rel)
    s = open(p, encoding='utf-8', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    n = 0
    for old, new, done in edits:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        if done in s:
            continue
        assert s.count(old) == 1, (rel, old[:60], s.count(old))
        s = s.replace(old, new)
        n += 1
    if n:
        open(p, 'w', encoding='utf-8', newline='').write(s)
    print(rel, 'patched' if n else 'already')

patch(os.path.join('common', 'main', 'playsave.h'), [(
    '\tbool PersistentDebris;\n',
    '\tbool PersistentDebris;\n\tbool ScreenFlashes;   // Options > Gameplay (' + TAG + ')\n',
    'bool ScreenFlashes;')])

PS = os.path.join('similar', 'main', 'playsave.cpp')
patch(PS, [
    ('#define TOGGLES_PERSISTENTDEBRIS_NAME_TEXT "persistentdebris"\n',
     '#define TOGGLES_PERSISTENTDEBRIS_NAME_TEXT "persistentdebris"\n'
     '#define TOGGLES_SCREENFLASHES_NAME_TEXT "screenflashes"   // ' + TAG + '\n',
     'TOGGLES_SCREENFLASHES_NAME_TEXT "screenflashes"'),
    ('\tPlayerCfg.PersistentDebris = false;\n',
     '\tPlayerCfg.PersistentDebris = false;\n\tPlayerCfg.ScreenFlashes = true;\n',
     'PlayerCfg.ScreenFlashes = true;'),
    ('\t\t\t\tif(!strcmp(line,TOGGLES_PERSISTENTDEBRIS_NAME_TEXT))\n',
     '\t\t\t\tif(!strcmp(line,TOGGLES_SCREENFLASHES_NAME_TEXT))\n'
     '\t\t\t\t{\n'
     '\t\t\t\t\tif (const auto r{convert_integer<uint8_t>(value)}; r)\n'
     '\t\t\t\t\t\tPlayerCfg.ScreenFlashes = *r;\n'
     '\t\t\t\t}\n'
     '\t\t\t\tif(!strcmp(line,TOGGLES_PERSISTENTDEBRIS_NAME_TEXT))\n',
     'PlayerCfg.ScreenFlashes = *r;'),
    ('\t\tPHYSFSX_printf(fout,TOGGLES_PERSISTENTDEBRIS_NAME_TEXT "=%i\\n",PlayerCfg.PersistentDebris);\n',
     '\t\tPHYSFSX_printf(fout,TOGGLES_PERSISTENTDEBRIS_NAME_TEXT "=%i\\n",PlayerCfg.PersistentDebris);\n'
     '\t\tPHYSFSX_printf(fout,TOGGLES_SCREENFLASHES_NAME_TEXT "=%i\\n",PlayerCfg.ScreenFlashes);\n',
     'PlayerCfg.ScreenFlashes);')])

patch(os.path.join('similar', 'main', 'menu.cpp'), [(
    '\tDXX_MENUITEM(VERB, CHECK, "Persistent Debris",opt_persist_debris,PlayerCfg.PersistentDebris)\t\\\n',
    '\tDXX_MENUITEM(VERB, CHECK, "Persistent Debris",opt_persist_debris,PlayerCfg.PersistentDebris)\t\\\n'
    '\tDXX_MENUITEM(VERB, CHECK, "Screen flashes",opt_screen_flashes,PlayerCfg.ScreenFlashes)\t\\\n',
    'opt_screen_flashes')])

patch(os.path.join('similar', 'main', 'game.cpp'), [(
    'void PALETTE_FLASH_ADD(const int _dr, const int _dg, const int _db)\n{\n',
    'void PALETTE_FLASH_ADD(const int _dr, const int _dg, const int _db)\n{\n'
    '\tif (!PlayerCfg.ScreenFlashes)\t// Options > Gameplay: Screen flashes off (' + TAG + ')\n'
    '\t\treturn;\n',
    'if (!PlayerCfg.ScreenFlashes)')])
