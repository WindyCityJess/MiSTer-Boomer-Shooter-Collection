"""Crispy Doom on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-02): the menu of a running game
has no Quit Game, and End Game is gone from Options (Jess: "Remove End Game and Quit Game from every in game
menu"; leaving a game is the OSD's Reset or another core). The title screen keeps Quit Game. Doom and Strife:
the item is hidden (status -1, no name, no routine) when the menu opens over a level; Heretic and Hexen: the
item becomes ITT_EMPTY. Under MISTER_HYBRID: the PC build is unchanged. Idempotent.
usage: patch_menuquit.py <crispydoom tree>"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read(); n = 0
    nl = '\r\n' if '\r\n' in s else '\n'
    for old, new in pairs:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        if new in s:
            continue
        assert s.count(old) == 1, (rel, old[:60], s.count(old))
        s = s.replace(old, new); n += 1
    if n:
        open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched' if n else 'already')

DOOM_FUNC = '''#ifdef MISTER_HYBRID
// MiSTer (WindyCityJess, 2026-12-02): the menu of a running game has no Quit Game, and End Game is gone
// from Options: leaving a game is the OSD's Reset or another core. Quit Game stays on the title screen.
// Quit is the main menu's last item (M_Init moves it up for the commercial games).
static void M_MiSTerMenuItems(void)
{
    static menuitem_t quit_item;
    static boolean saved = false;
    menuitem_t *q = &MainMenu[MainDef.numitems - 1];
    menuitem_t *e = &OptionsMenu[endgame];

    if (!saved) { quit_item = *q; saved = true; }
    if (usergame && gamestate == GS_LEVEL)
    {
        q->status = -1; q->name[0] = '\\0'; q->routine = NULL; q->alphaKey = 0; q->alttext = NULL;
        if (itemOn == MainDef.numitems - 1) itemOn = 0;
    }
    else
        *q = quit_item;
    e->status = -1; e->name[0] = '\\0'; e->routine = NULL; e->alphaKey = 0; e->alttext = NULL;
    if (OptionsDef.lastOn == endgame) OptionsDef.lastOn = endgame + 1;
}
#endif

void M_StartControlPanel (void)
{
    // intro might call this repeatedly
'''

for game in ('doom', 'strife'):
    edit('src/%s/m_menu.c' % game, [
        ('''void M_StartControlPanel (void)
{
    // intro might call this repeatedly
''', DOOM_FUNC),
        ('''    currentMenu = &MainDef;         // JDC
    itemOn = currentMenu->lastOn;   // JDC
}
''', '''    currentMenu = &MainDef;         // JDC
    itemOn = currentMenu->lastOn;   // JDC
#ifdef MISTER_HYBRID
    M_MiSTerMenuItems();
#endif
}
'''),
    ])

for game in ('heretic', 'hexen'):
    edit('src/%s/mn_menu.c' % game, [
        ('''    CurrentMenu = &MainMenu;
    CurrentItPos = CurrentMenu->oldItPos;
''', '''    CurrentMenu = &MainMenu;
    CurrentItPos = CurrentMenu->oldItPos;
#ifdef MISTER_HYBRID
    // MiSTer (WindyCityJess, 2026-12-02): the menu of a running game has no QUIT GAME, and END GAME is gone
    // from Options: leaving a game is the OSD's Reset or another core. QUIT GAME stays on the title screen.
    {
        static MenuItem_t quit_item;
        static boolean saved = false;
        MenuItem_t *q = &MainItems[MainMenu.itemCount - 1];

        if (!saved) { quit_item = *q; saved = true; }
        if (gamestate == GS_LEVEL)
        {
            q->type = ITT_EMPTY; q->text = NULL; q->func = NULL;
            if (CurrentItPos == MainMenu.itemCount - 1) CurrentItPos = 0;
        }
        else
            *q = quit_item;
        OptionsItems[0].type = ITT_EMPTY; OptionsItems[0].text = NULL; OptionsItems[0].func = NULL;
        if (OptionsMenu.oldItPos == 0) OptionsMenu.oldItPos = 1;
    }
#endif
'''),
    ])
