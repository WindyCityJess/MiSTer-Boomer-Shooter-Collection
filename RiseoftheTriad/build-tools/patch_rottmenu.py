"""Rise of the Triad on the MiSTer, rottexpr and Taradino (WindyCityJess, written with AI assistance, 2026-12-02):
the menu of a running game has no END GAME and no QUIT (Jess: "Remove End Game and Quit Game from every in game
menu"; leaving a game is the OSD's Reset or another core). In a game BACK TO GAME takes END GAME's row and the
two rows below it are cut off (MainItems.amount); DoMainMenu maps that row back to backtodemo. The title screen
keeps VIEW SCORES, BACK TO DEMO and QUIT. Idempotent. usage: patch_rottmenu.py <tree> <src dir: src|rott>"""
import os, re, sys
root, sub = sys.argv[1], sys.argv[2]
p = os.path.join(root, sub, 'rt_menu.c')
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
if 'MiSTer: BACK TO GAME on END GAME' in s:
    print('rt_menu.c already'); sys.exit(0)
taradino = '.vv = CP_ViewScores' in s
null_routine = '(menuptr){ .vv = NULL }' if taradino else '(menuptr)NULL'

# 1. MenuFixup: after "ingame = true;" that follows the END GAME rename
m = re.search(r'(?m)^(\s*)strcpy\s*\(MainMenuNames\[\s*viewscores\s*\],\s*"END GAME"\);.*?\n(\s*)ingame = true;[^\n]*\n', s, re.S)
assert m, 'MenuFixup not found'
ind = m.group(2)
add = (ind + '// MiSTer: BACK TO GAME on END GAME\'s row, the rows below it (END GAME was here, QUIT) cut off: the menu of a' + nl +
       ind + '// running game has no END GAME and no QUIT (WindyCityJess, 2026-12-02; DoMainMenu maps the row back)' + nl +
       ind + 'MainMenu[viewscores].routine = ' + null_routine + ';' + nl +
       ind + 'MainMenu[viewscores].letter = \'B\';' + nl +
       ind + 'strcpy(MainMenu[viewscores].texture, "mm_opt11");' + nl +
       ind + 'strcpy(MainMenuNames[viewscores], "BACK TO GAME");' + nl +
       ind + 'MainItems.amount = viewscores + 1;' + nl +
       ind + 'if (MainItems.curpos >= MainItems.amount) MainItems.curpos = 0;' + nl)
s = s[:m.end()] + add + s[m.end():]

# 2. AdjustMenuStruct: every row again at the title
m = re.search(r'(?m)^(\s*)strcpy\s*\(MainMenuNames\[\s*viewscores\s*\],\s*"VIEW SCORES"\);[^\n]*\n', s)
assert m, 'AdjustMenuStruct not found'
s = s[:m.end()] + m.group(1) + 'MainItems.amount = backtodemo + 2;   // MiSTer: VIEW SCORES, BACK TO DEMO and QUIT again at the title' + nl + s[m.end():]

# 3. DoMainMenu: the row END GAME had is BACK TO GAME in a game
m = re.search(r'(?m)^(\s*)which = HandleMenu\s*\(\s*&MainItems,\s*&MainMenu\[\s*0\s*\],\s*NULL\s*\);[^\n]*\n', s)
assert m, 'DoMainMenu HandleMenu not found'
assert len(re.findall(r'which = HandleMenu\s*\(\s*&MainItems', s)) == 1
s = s[:m.end()] + m.group(1) + 'if (ingame && which == viewscores) which = backtodemo;   // MiSTer: BACK TO GAME on END GAME\'s row' + nl + s[m.end():]

open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
print('rt_menu.c patched')
