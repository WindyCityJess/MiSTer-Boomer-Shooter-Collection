"""EDuke32 MiSTer (2026-11-19): Electric Highways (Zykov Eddy, 2015, a free EDuke32 game) as a
game of the core, set EDuke32_EHIGHWAYS. The game is its Data folder: data.grp (the music),
GAME.CON/USER.CON/DEFS.CON, duke3d.def with 234 PNG textures (an OpenGL game), its own
TILES*.ART and one map. The engine's game table gets the entry keyed on data.grp's CRC, the
add-on's ehighways.grpinfo describes the GRP (name, GAME.CON, duke3d.def, GAMEFLAG_DUKE).
Its menu is its own (sprites, a cursor driven by input[].horz/avel, so the right stick) and
it reads the Esc key as getuserdef[].esc_key, a member its custom 2015 EDuke32 had: added here
(USERDEFS_ESC_KEY, 1 while Esc or the core's Menu button is held), and while this game runs
Esc does not open the engine's menu in play (screens.cpp). The launcher starts the map
directly (-v1 -l1 -s2): the game has no engine menu to start from.
usage: patch_ehighways.py <eduke32 tree>  (idempotent)"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs):
    q = os.path.join(root, rel); t = open(q, encoding='utf-8', newline='').read(); crlf = '\r\n' in t
    for o, n in pairs:
        if crlf: o, n = o.replace('\n', '\r\n'), n.replace('\n', '\r\n')
        if n in t: continue
        assert t.count(o) == 1, f'{rel}: {o[:60]!r} x{t.count(o)}'
        t = t.replace(o, n)
    open(q, 'w', encoding='utf-8', newline='').write(t); print('patched', rel)

GAMES_OLD = '''    { "AWOL", "A.W.O.L.", NULL,
      "A.W.O.L. was not found. Copy awol.grp from the game's folder to %s/, with the "
      "awol.grpinfo of the add-on.",
      { (int32_t)0xDA99945F } },
};'''
GAMES_NEW = '''    { "AWOL", "A.W.O.L.", NULL,
      "A.W.O.L. was not found. Copy awol.grp from the game's folder to %s/, with the "
      "awol.grpinfo of the add-on.",
      { (int32_t)0xDA99945F } },
    // Electric Highways (Zykov Eddy, 2015, free): the game's Data folder as it comes
    // (data.grp with the music, the CONs, duke3d.def, its own ART and map), with the
    // add-on's ehighways.grpinfo next to data.grp
    { "EHIGHWAYS", "Electric Highways", NULL,
      "Electric Highways was not found. Copy everything in the game's Data folder "
      "(data.grp, the CON files, duke3d.def, TILES*.ART, Texture, Sounds, scene.map) to %s/.",
      { (int32_t)0xAD3328BD } },
};'''
PICK_OLD = '''    // the game's logo and the lines under it ("Loading <name>..." the last)
    // come with the pick (MH_GameLogo(), host version 17)
    return of[pick];'''
PICK_NEW = '''    // the game's logo and the lines under it ("Loading <name>..." the last)
    // come with the pick (MH_GameLogo(), host version 17)
    Bstrncpyz(misterPickedId, pick < entries ? games[pick].id : "", sizeof(misterPickedId));
    return of[pick];'''

edit('source/duke3d/src/mister_port.cpp', [
    (GAMES_OLD, GAMES_NEW),
    ('''#define MAX_GAMES 16
''', '''#define MAX_GAMES 16

// the id of the game picked (Games[].id, "" for one of the list by its GRP), for the
// games the engine treats specially; esc_key for Electric Highways (see screens.cpp)
char misterPickedId[32];
int32_t misterEscKey;
'''),
    (PICK_OLD, PICK_NEW),
])
edit('source/duke3d/src/gamedef.h', [
    ('''    USERDEFS_END''', '''    USERDEFS_ESC_KEY,   // MiSTer: Electric Highways reads the Esc key through it
    USERDEFS_END'''),
])
edit('source/duke3d/src/gamestructures.cpp', [
    # the row goes LAST: UserdefsLabels[] must follow the USERDEFS_* enum order (setu/getu index the table by id;
    # a row in the middle shifted every later row and broke Ion Fury's "setu .return 1 0", 2026-11-24). Run
    # IonFury build-tools/patch_userdef_order.py after all engine patches to be sure.
    ('''    { "kick_mode",              USERDEFS_KICK_MODE,              0, 0, -1 },
''', '''    { "kick_mode",              USERDEFS_KICK_MODE,              0, 0, -1 },
    { "esc_key",                USERDEFS_ESC_KEY,                0, 0, -1 },   // MiSTer: Electric Highways (last: the table follows the enum)
'''),
    ('''        case USERDEFS_SCREEN_SIZE:            labelNum = ud.screen_size;                  break;
''', '''        case USERDEFS_SCREEN_SIZE:            labelNum = ud.screen_size;                  break;
        case USERDEFS_ESC_KEY:                { extern int32_t misterEscKey; labelNum = misterEscKey; } break;
'''),
])
edit('source/duke3d/src/screens.cpp', [
    ('''    if (I_EscapeTrigger() && ud.overhead_on == 0
        && ud.show_help == 0
        && g_player[myconnectindex].ps->newowner == -1)
    {
        if ((g_player[myconnectindex].ps->gm&MODE_MENU) == MODE_MENU && g_currentMenu <= MENU_MAIN_INGAME)
''', '''#ifdef MISTER_HYBRID
    // Electric Highways has a menu of its own that reads getuserdef[].esc_key (1 while Esc
    // or the core's Menu button is held): in play the key goes to the game, not to the
    // engine's menu (the engine's menu, when it is open, still closes on Esc)
    {
        extern char misterPickedId[32]; extern int32_t misterEscKey;
        if (!Bstrcmp(misterPickedId, "EHIGHWAYS") && (g_player[myconnectindex].ps->gm&MODE_MENU) != MODE_MENU)
        {
            misterEscKey = KB_KeyPressed(sc_Escape) ? 1 : 0;
            if (I_EscapeTrigger())
                I_EscapeTriggerClear();
        }
        else
            misterEscKey = 0;
    }
#endif
    if (I_EscapeTrigger() && ud.overhead_on == 0
        && ud.show_help == 0
        && g_player[myconnectindex].ps->newowner == -1)
    {
        if ((g_player[myconnectindex].ps->gm&MODE_MENU) == MODE_MENU && g_currentMenu <= MENU_MAIN_INGAME)
'''),
])

# quitgame: a CON command of the game's custom 2015 EDuke32 (its menu's Quit): leaves the game
edit('source/duke3d/src/gamedef.h', [
    ('''    TRANSFORM(CON_NULLOP) DELIMITER \
''', '''    TRANSFORM(CON_NULLOP) DELIMITER \
    TRANSFORM(CON_QUITGAME) DELIMITER \
'''),
])
edit('source/duke3d/src/gamedef.cpp', [
    ('''    { "nullop",                 CON_NULLOP },
''', '''    { "nullop",                 CON_NULLOP },
    { "quitgame",               CON_QUITGAME },   // MiSTer: Electric Highways (its 2015 engine had it)
'''),
    ('''        case CON_TOSSWEAPON:
        case CON_WACKPLAYER:
            continue;
''', '''        case CON_TOSSWEAPON:
        case CON_WACKPLAYER:
        case CON_QUITGAME:
            continue;
'''),
])
edit('source/duke3d/src/gameexec.cpp', [
    ('''            vInstruction(CON_NULLOP): insptr++; dispatch();
''', '''            vInstruction(CON_NULLOP): insptr++; dispatch();

            vInstruction(CON_QUITGAME):   // MiSTer: Electric Highways' menu leaves the game with it
                insptr++;
                G_GameExit("");
                dispatch();
'''),
])
print('Electric Highways engine OK')
