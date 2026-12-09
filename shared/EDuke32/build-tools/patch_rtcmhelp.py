"""EDuke32 on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-04; Jess: "Update Duke Nukem 3D menu
item help with information from https://rtcmsite.neocities.org/knowledge-base/build-games/duke-nukem3d, give
attribution credit", "Include image files from the supplied URLs in the help", "In-game Help pages"):
the main menu's Help (and F1) shows the game's two pages as before, then the pages of help/rtcm_NN.pg in the game's
folder: the RTCM Knowledge Base's facts in our own words with its screenshots and sprites, credited on every page
(made by MiSTer_Tools/tools/rtcm_help/make_help_pages.py duke3d). Each file is "MHPG", u16 width, u16 height and the
picture's palette indices column by column; they are loaded into spare tiles (MAXUSERTILES-64 on) the first time
Help pages past the F1 screen, and left / right (the menu's panel keys) page through them, wrapping back to the
first page. A folder without the files (every other EDuke32 set) keeps the game's two pages. When the data folder
is on a USB drive the pages are read from the SD card's folder of the same set (games/dnk/EDuke32*/help). Under MISTER_HYBRID. Idempotent.
usage: patch_rtcmhelp.py <eduke32 tree>"""
import os
import sys

root = sys.argv[1]


def edit(rel, pairs, must=True):
    p = os.path.join(root, rel)
    if not os.path.exists(p):
        if must:
            raise SystemExit('missing ' + p)
        return
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read(); n = 0
    nl = '\r\n' if '\r\n' in s else '\n'
    for old, new in pairs:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        marker = next((l for l in new.splitlines() if l.strip() and l not in old and not l.strip().startswith('#')
                       and l.strip().strip('{}();') != ''), None)
        if new in s or (marker and marker in s):
            continue
        assert s.count(old) == 1, (rel, old[:60], s.count(old))
        s = s.replace(old, new); n += 1
    if n:
        open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched' if n else 'already')


# A tree patched by the first version (2026-12-04 16:19) read the USB fallback from games/dnk/EDuke32 only; every
# set reads its own folder now (NAM, WWII GI, Platoon Leader and Extreme Paintbrawl have pages too).
_p = os.path.join(root, 'source/duke3d/src/menus.cpp')
_s = open(_p, encoding='utf-8', errors='surrogateescape', newline='').read()
_old = ('        size_t l;\n'
        '        if (getcwd(cwd, sizeof(cwd)) && (l = strlen(cwd)) >= 8 && !strcmp(cwd + l - 8, "/EDuke32"))\n'
        '        {\n'
        '            Bsnprintf(path, sizeof(path), "/media/fat/games/dnk/EDuke32/help/rtcm_%02d.pg", i);\n')
_new = ("        char const *set = getcwd(cwd, sizeof(cwd)) ? strrchr(cwd, '/') : NULL;   // /EDuke32, /EDuke32_NAM, ...\n"
        '        if (set && !strncmp(set, "/EDuke32", 8))\n'
        '        {\n'
        '            Bsnprintf(path, sizeof(path), "/media/fat/games/dnk%s/help/rtcm_%02d.pg", set, i);\n')
if _old in _s:
    open(_p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(_s.replace(_old, _new))
    print('source/duke3d/src/menus.cpp: the USB fallback now per set')

edit('source/duke3d/src/menus.h', [
    ('    MENU_F1HELP         = 401,\n',
     '    MENU_F1HELP         = 401,\n'
     '    MENU_MISTERHELP     = 402, // MiSTer: the RTCM help pages after F1HELP (patch_rtcmhelp.py)\n'),
])

edit('source/duke3d/src/menus.cpp', [
    # the panel, the loader and the paging
    ('static MenuPanel_t M_F1HELP = { NoTitle, MENU_STORY, MA_Return, MENU_STORY, MA_Advance, };\n',
     'static MenuPanel_t M_F1HELP = { NoTitle, MENU_STORY, MA_Return, MENU_STORY, MA_Advance, };\n'
     '#ifdef MISTER_HYBRID\n'
     '// MiSTer: help pages from the RTCM Knowledge Base (rtcmsite.neocities.org) after the game\'s own Help screens\n'
     '// (WindyCityJess, written with AI assistance, 2026-12-04; MiSTer_Tools/tools/rtcm_help, patch_rtcmhelp.py):\n'
     '// help/rtcm_NN.pg of the game\'s folder, each "MHPG", u16 width, u16 height, then the palette indices column\n'
     '// by column, loaded into spare tiles the first time they are wanted. Left / right page through them.\n'
     '#include <unistd.h>\n'
     'static MenuPanel_t M_MISTERHELP ={ NoTitle, MENU_F1HELP, MA_Return, MENU_STORY, MA_Advance, };\n'
     '#define MISTER_HELPTILE (MAXUSERTILES - 64)\n'
     'static int misterHelpCount = -1, misterHelpPage;\n'
     '\n'
     'static FILE *MiSTer_HelpOpen(int i)\n'
     '{\n'
     '    char path[BMAX_PATH];\n'
     '    Bsnprintf(path, sizeof(path), "help/rtcm_%02d.pg", i);\n'
     '    FILE *f = fopen(path, "rb");\n'
     '    if (!f)\n'
     '    {\n'
     '        // the data folder on a USB drive: the pages stay with the programs on the SD card\n'
     '        char cwd[BMAX_PATH];\n'
     '        char const *set = getcwd(cwd, sizeof(cwd)) ? strrchr(cwd, \'/\') : NULL;   // /EDuke32, /EDuke32_NAM, ...\n'
     '        if (set && !strncmp(set, "/EDuke32", 8))\n'
     '        {\n'
     '            Bsnprintf(path, sizeof(path), "/media/fat/games/dnk%s/help/rtcm_%02d.pg", set, i);\n'
     '            f = fopen(path, "rb");\n'
     '        }\n'
     '    }\n'
     '    return f;\n'
     '}\n'
     '\n'
     'static int MiSTer_HelpPages(void)\n'
     '{\n'
     '    if (misterHelpCount >= 0)\n'
     '        return misterHelpCount;\n'
     '    misterHelpCount = 0;\n'
     '    for (int i = 0; i < 64; i++)\n'
     '    {\n'
     '        FILE *f = MiSTer_HelpOpen(i);\n'
     '        if (!f)\n'
     '            break;\n'
     '        uint8_t h[8] = {};\n'
     '        int ok = fread(h, 1, 8, f) == 8 && !memcmp(h, "MHPG", 4);\n'
     '        int const w = h[4] | (h[5] << 8), ht = h[6] | (h[7] << 8);\n'
     '        ok = ok && w > 0 && w <= 640 && ht > 0 && ht <= 480;\n'
     '        intptr_t const p = ok ? tileCreate(MISTER_HELPTILE + i, w, ht) : 0;\n'
     '        ok = p && fread((void *)p, 1, w * ht, f) == (size_t)(w * ht);\n'
     '        fclose(f);\n'
     '        if (!ok)\n'
     '            break;\n'
     '        misterHelpCount = i + 1;\n'
     '    }\n'
     '    return misterHelpCount;\n'
     '}\n'
     '\n'
     '// a panel key on the F1 page, the story page or one of ours: 1 when the pages took it\n'
     'static int MiSTer_HelpStep(int32_t id, int dir)\n'
     '{\n'
     '    if (id != MENU_MISTERHELP && !(id == MENU_F1HELP && dir > 0) && !(id == MENU_STORY && dir < 0))\n'
     '        return 0;\n'
     '    int const n = MiSTer_HelpPages();\n'
     '    if (n <= 0)\n'
     '        return 0;\n'
     '    if (id == MENU_F1HELP)\n'
     '        misterHelpPage = 0, Menu_AnimateChange(MENU_MISTERHELP, MA_Advance);\n'
     '    else if (id == MENU_STORY)\n'
     '        misterHelpPage = n - 1, Menu_AnimateChange(MENU_MISTERHELP, MA_Return);\n'
     '    else if (misterHelpPage + dir < 0)\n'
     '        Menu_AnimateChange(MENU_F1HELP, MA_Return);\n'
     '    else if (misterHelpPage + dir >= n)\n'
     '        Menu_AnimateChange(MENU_STORY, MA_Advance);\n'
     '    else\n'
     '        misterHelpPage += dir;\n'
     '    return 1;\n'
     '}\n'
     '#endif\n'),
    # its place in the list of menus
    ('    { &M_F1HELP, MENU_F1HELP, MENU_MAIN, MA_Return, Panel },\n',
     '    { &M_F1HELP, MENU_F1HELP, MENU_MAIN, MA_Return, Panel },\n'
     '#ifdef MISTER_HYBRID\n'
     '    { &M_MISTERHELP, MENU_MISTERHELP, MENU_MAIN, MA_Return, Panel }, // MiSTer: the RTCM help pages\n'
     '#endif\n'),
    # drawn as the F1 page is
    ('    case MENU_F1HELP:\n'
     '        rotatesprite_fs(origin.x + (MENU_MARGIN_CENTER<<16), origin.y + (100<<16), 65536L,0,F1HELP,0,0,10+64);\n'
     '        break;\n',
     '    case MENU_F1HELP:\n'
     '        rotatesprite_fs(origin.x + (MENU_MARGIN_CENTER<<16), origin.y + (100<<16), 65536L,0,F1HELP,0,0,10+64);\n'
     '        break;\n'
     '#ifdef MISTER_HYBRID\n'
     '    case MENU_MISTERHELP: // the RTCM help page (MiSTer_HelpPages)\n'
     '        if (misterHelpPage < MiSTer_HelpPages())\n'
     '            rotatesprite_fs(origin.x + (MENU_MARGIN_CENTER<<16), origin.y + (100<<16), 65536L,0,\n'
     '                            MISTER_HELPTILE + misterHelpPage,0,0,10+64);\n'
     '        break;\n'
     '#endif\n'),
    # the panel keys
    ('                S_PlaySound(KICK_HIT);\n'
     '                Menu_AnimateChange(panel->previousID, panel->previousAnimation);\n',
     '                S_PlaySound(KICK_HIT);\n'
     '#ifdef MISTER_HYBRID\n'
     '                if (!MiSTer_HelpStep(cm->menuID, -1)) // the RTCM help pages (patch_rtcmhelp.py)\n'
     '#endif\n'
     '                Menu_AnimateChange(panel->previousID, panel->previousAnimation);\n'),
    ('                S_PlaySound(KICK_HIT);\n'
     '                Menu_AnimateChange(panel->nextID, panel->nextAnimation);\n',
     '                S_PlaySound(KICK_HIT);\n'
     '#ifdef MISTER_HYBRID\n'
     '                if (!MiSTer_HelpStep(cm->menuID, 1)) // the RTCM help pages (patch_rtcmhelp.py)\n'
     '#endif\n'
     '                Menu_AnimateChange(panel->nextID, panel->nextAnimation);\n'),
    # A game whose GRP has no Help pictures (Extreme Paintbrawl, 2026-12-04): the menu's Help opens our pages
    # straight away, and they wrap round among themselves instead of leading to the empty F1 / story pages.
    ('    else if (misterHelpPage + dir < 0)\n'
     '        Menu_AnimateChange(MENU_F1HELP, MA_Return);\n'
     '    else if (misterHelpPage + dir >= n)\n'
     '        Menu_AnimateChange(MENU_STORY, MA_Advance);\n',
     '    else if (misterHelpPage + dir < 0 && tilesiz[F1HELP].x <= 0)   // no pictures of the game\'s own: wrap\n'
     '        misterHelpPage = n - 1;\n'
     '    else if (misterHelpPage + dir >= n && tilesiz[F1HELP].x <= 0)\n'
     '        misterHelpPage = 0;\n'
     '    else if (misterHelpPage + dir < 0)\n'
     '        Menu_AnimateChange(MENU_F1HELP, MA_Return);\n'
     '    else if (misterHelpPage + dir >= n)\n'
     '        Menu_AnimateChange(MENU_STORY, MA_Advance);\n'),
    ('    MenuEntry_HideOnCondition(&ME_MAIN_HELP, G_GetLogoFlags() & LOGO_NOHELP);\n',
     '#ifdef MISTER_HYBRID\n'
     '    // no Help pictures in the GRP (Extreme Paintbrawl): Help opens the RTCM pages (patch_rtcmhelp.py)\n'
     '    if (tilesiz[TEXTSTORY].x <= 0 && MiSTer_HelpPages() > 0)\n'
     '        MEO_MAIN_HELP.linkID = MENU_MISTERHELP, misterHelpPage = 0;\n'
     '#endif\n'
     '    MenuEntry_HideOnCondition(&ME_MAIN_HELP, G_GetLogoFlags() & LOGO_NOHELP);\n'),
])
