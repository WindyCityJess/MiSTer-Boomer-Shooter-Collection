"""EDuke32 on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-02): the menu of a running game has
no End Game and no Quit Game (Jess: "Remove End Game and Quit Game from every in game menu"; leaving a game is
the OSD's Reset or another core). The title screen keeps Quit. Under MISTER_HYBRID: the PC build is unchanged.
Ion Fury (EDUKE32_RETAIL_MENU) has the same list. Idempotent. usage: patch_menuquit.py <eduke32 tree>"""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'source/duke3d/src/menus.cpp')
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
old = '''    &ME_MAIN_HELP,
    &ME_MAIN_QUITTOTITLE,
#ifndef EDUKE32_RETAIL_MENU
    &ME_MAIN_QUITGAME,
#endif
};
'''.replace('\n', nl)
new = '''    &ME_MAIN_HELP,
#ifndef MISTER_HYBRID // MiSTer: no End Game / Quit Game in the menu of a running game (WindyCityJess, 2026-12-02)
    &ME_MAIN_QUITTOTITLE,
#ifndef EDUKE32_RETAIL_MENU
    &ME_MAIN_QUITGAME,
#endif
#endif
};
'''.replace('\n', nl)
if new in s:
    print('menus.cpp already')
else:
    assert s.count(old) == 1, s.count(old)
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s.replace(old, new))
    print('menus.cpp patched')
