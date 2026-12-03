"""Shadow Warrior on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-02): Quit is greyed out in the
menu of a running game (Jess: "Remove End Game and Quit Game from every in game menu"; leaving a game is the
OSD's Reset or another core). The game's menu cannot hide an item, so it stays visible, disabled, as Save Game
is on the title screen; the title screen's menu keeps Quit. Under MISTER_HYBRID. Idempotent.
usage: patch_swmenu.py <jfsw tree>"""
import os, sys
p = os.path.join(sys.argv[1], 'src/menus.c')
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read(); n = 0
nl = '\r\n' if '\r\n' in s else '\n'

def edit(old, new):
    global s, n
    old, new = old.replace('\n', nl), new.replace('\n', nl)
    if new in s:
        return
    assert s.count(old) == 1, (old[:60], s.count(old))
    s = s.replace(old, new); n += 1

edit('''BOOL MNU_LoadGameCheck(MenuItem *item);
''', '''BOOL MNU_LoadGameCheck(MenuItem *item);
BOOL MNU_QuitCheck(MenuItem *item);   // MiSTer: Quit greyed out in a running game
''')
edit('''    {DefLayer(KEYSC_Q, "^Quit", &quitgroup),             MAIN_XSTART, MAIN_LINE(5), pic_quit, m_defshade, 0, NULL, NULL, NULL},
''', '''#ifdef MISTER_HYBRID
    {DefLayer(KEYSC_Q, "^Quit", &quitgroup),             MAIN_XSTART, MAIN_LINE(5), pic_quit, m_defshade, 0, NULL, MNU_QuitCheck, NULL},
#else
    {DefLayer(KEYSC_Q, "^Quit", &quitgroup),             MAIN_XSTART, MAIN_LINE(5), pic_quit, m_defshade, 0, NULL, NULL, NULL},
#endif
''')
edit('''BOOL
MNU_LoadGameCheck(MenuItem *item)
    {
''', '''// MiSTer (WindyCityJess, 2026-12-02): Quit is greyed out in the menu of a running game (no End Game / Quit
// in a running game's menu; leaving is the OSD's Reset or another core); the title screen's menu keeps it
BOOL
MNU_QuitCheck(MenuItem *item)
    {
    extern BOOL InMenuLevel;

    if (InMenuLevel)
        RESET(item->flags, mf_disabled);
    else
        SET(item->flags, mf_disabled);

    return (TRUE);
    }

BOOL
MNU_LoadGameCheck(MenuItem *item)
    {
''')
if n:
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
print('menus.c', 'patched' if n else 'already')
