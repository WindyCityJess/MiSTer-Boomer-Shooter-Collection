"""NBloodD on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-04; Jess: "Update Redneck Rampage Rides
Again / Blood / powerslave menu item Help with information from https://rtcmsite.neocities.org/knowledge-base/
build-games/<game>, give attribution credit"): help pages from the RTCM Knowledge Base, its facts in our own words
with its screenshots and sprites, credited on every page (MiSTer_Tools/tools/rtcm_help/make_help_pages.py rrra |
blood | powerslave), in the data folder's help/RRRA, help/BLOOD and help/EX. Each file is "MHPG", u16 width,
u16 height and the picture's palette indices column by column, loaded into spare tiles (MAXUSERTILES-64 on) the
first time they are wanted; when the data folder is on a USB drive they are read from the SD card's
games/dnk/NBloodD/help.
- Redneck Rampage Rides Again (rednukem, RRRA only): the main menu's Help shows the game's pages, then ours
  before it comes round to the story page again (left / right, as the game's own).
- Blood and Cryptic Passage (nblood-bin): the main menu's HELP pages on through ours after the game's four
  (left / right / Enter, as the game's own).
- PowerSlave (pcexhumed): its menu had no help; a HELP item (the volume screen's blank button with the word in the
  game's font, hotkey H) between Volume and Quit opens our pages: right / down / Enter next, left / up back, Esc
  closes. Also in the menu of a running game.
Under MISTER_HYBRID. Idempotent. usage: patch_nbloodhelp.py <NBlood tree (the nblood folder)>"""
import os
import sys

root = sys.argv[1]


def edit(rel, pairs):
    p = os.path.join(root, rel)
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


def loader(folder, guard='1'):
    """the shared C++ loader: MiSTer_HelpPages() loads help/<folder>/rtcm_NN.pg into MISTER_HELPTILE on"""
    return r'''#ifdef MISTER_HYBRID
// MiSTer: help pages from the RTCM Knowledge Base (rtcmsite.neocities.org), credited on every page (WindyCityJess,
// written with AI assistance, 2026-12-04; MiSTer_Tools/tools/rtcm_help, Blood/build-tools/patch_nbloodhelp.py):
// help/@DIR@/rtcm_NN.pg of the data folder, each "MHPG", u16 width, u16 height, then the palette indices column by
// column, loaded into spare tiles the first time they are wanted.
#include <unistd.h>
#define MISTER_HELPTILE (MAXUSERTILES - 64)
static int misterHelpCount = -1;

static FILE *MiSTer_HelpOpen(int i)
{
    char path[256];
    snprintf(path, sizeof(path), "help/@DIR@/rtcm_%02d.pg", i);
    FILE *f = fopen(path, "rb");
    if (!f)
    {
        // the data folder on a USB drive: the pages stay with the programs on the SD card
        char cwd[256];
        char const *set = getcwd(cwd, sizeof(cwd)) ? strrchr(cwd, '/') : NULL;
        if (set && !strcmp(set, "/NBloodD"))
        {
            snprintf(path, sizeof(path), "/media/fat/games/dnk/NBloodD/help/@DIR@/rtcm_%02d.pg", i);
            f = fopen(path, "rb");
        }
    }
    return f;
}

static int MiSTer_HelpPages(void)
{
    if (misterHelpCount >= 0)
        return misterHelpCount;
    misterHelpCount = 0;
    if (!(@GUARD@))
        return 0;
    for (int i = 0; i < 64; i++)
    {
        FILE *f = MiSTer_HelpOpen(i);
        if (!f)
            break;
        uint8_t h[8] = {};
        int ok = fread(h, 1, 8, f) == 8 && !memcmp(h, "MHPG", 4);
        int const w = h[4] | (h[5] << 8), ht = h[6] | (h[7] << 8);
        ok = ok && w > 0 && w <= 640 && ht > 0 && ht <= 480;
        intptr_t const p = ok ? tileCreate(MISTER_HELPTILE + i, w, ht) : 0;
        ok = p && fread((void *)p, 1, w * ht, f) == (size_t)(w * ht);
        fclose(f);
        if (!ok)
            break;
        misterHelpCount = i + 1;
    }
    return misterHelpCount;
}
#endif
'''.replace('@DIR@', folder).replace('@GUARD@', guard)


# ---------------------------------------------------------------- Redneck Rampage Rides Again (rednukem)
edit('source/rr/src/menus.h', [
    ('    MENU_F1HELP2        = 402,\n',
     '    MENU_F1HELP2        = 402,\n'
     '    MENU_MISTERHELP     = 403, // MiSTer: the RTCM help pages (patch_nbloodhelp.py)\n'),
])
edit('source/rr/src/menus.cpp', [
    ('static MenuPanel_t M_F1HELP2 = { NoTitle, MENU_F1HELP, MA_Return, MENU_STORY, MA_Advance, };\n',
     'static MenuPanel_t M_F1HELP2 = { NoTitle, MENU_F1HELP, MA_Return, MENU_STORY, MA_Advance, };\n'
     + loader('RRRA', 'RRRA') +
     '#ifdef MISTER_HYBRID\n'
     'static MenuPanel_t M_MISTERHELP = { NoTitle, MENU_F1HELP, MA_Return, MENU_STORY, MA_Advance, };\n'
     'static int32_t misterHelpFrom = MENU_F1HELP, misterHelpPage;\n'
     '\n'
     '// a panel key on a Help page: our pages sit between the last of the game\'s pages and the story page\n'
     'static int MiSTer_HelpStep(MenuPanel_t const *panel, int32_t id, int dir)\n'
     '{\n'
     '    if (id != MENU_MISTERHELP && !(dir > 0 && id != MENU_STORY && panel->nextID == MENU_STORY)\n'
     '        && !(dir < 0 && id == MENU_STORY && panel->previousID != MENU_STORY))\n'
     '        return 0;\n'
     '    int const n = MiSTer_HelpPages();\n'
     '    if (n <= 0)\n'
     '        return 0;\n'
     '    if (id == MENU_STORY)\n'
     '        misterHelpFrom = panel->previousID, misterHelpPage = n - 1, Menu_AnimateChange(MENU_MISTERHELP, MA_Return);\n'
     '    else if (id != MENU_MISTERHELP)\n'
     '        misterHelpFrom = id, misterHelpPage = 0, Menu_AnimateChange(MENU_MISTERHELP, MA_Advance);\n'
     '    else if (misterHelpPage + dir < 0)\n'
     '        Menu_AnimateChange(misterHelpFrom, MA_Return);\n'
     '    else if (misterHelpPage + dir >= n)\n'
     '        Menu_AnimateChange(MENU_STORY, MA_Advance);\n'
     '    else\n'
     '        misterHelpPage += dir;\n'
     '    return 1;\n'
     '}\n'
     '#endif\n'),
    ('    { &M_F1HELP2, MENU_F1HELP2, MENU_MAIN, MA_Return, Panel },\n',
     '    { &M_F1HELP2, MENU_F1HELP2, MENU_MAIN, MA_Return, Panel },\n'
     '#ifdef MISTER_HYBRID\n'
     '    { &M_MISTERHELP, MENU_MISTERHELP, MENU_MAIN, MA_Return, Panel }, // MiSTer: the RTCM help pages\n'
     '#endif\n'),
    ('    case MENU_F1HELP2:\n'
     '        rotatesprite_fs(origin.x + (MENU_MARGIN_CENTER<<16), origin.y + (100<<16), 65536L,0,RRTILE1636,0,0,10+64);\n'
     '        break;\n',
     '    case MENU_F1HELP2:\n'
     '        rotatesprite_fs(origin.x + (MENU_MARGIN_CENTER<<16), origin.y + (100<<16), 65536L,0,RRTILE1636,0,0,10+64);\n'
     '        break;\n'
     '#ifdef MISTER_HYBRID\n'
     '    case MENU_MISTERHELP: // the RTCM help page (MiSTer_HelpPages)\n'
     '        if (misterHelpPage < MiSTer_HelpPages())\n'
     '            rotatesprite_fs(origin.x + (MENU_MARGIN_CENTER<<16), origin.y + (100<<16), 65536L,0,\n'
     '                            MISTER_HELPTILE + misterHelpPage,0,0,10+64);\n'
     '        break;\n'
     '#endif\n'),
    ('                S_PlaySound(RR ? 335 : (REALITY ? 0x33 : PISTOL_BODYHIT));\n'
     '                Menu_AnimateChange(panel->previousID, panel->previousAnimation);\n',
     '                S_PlaySound(RR ? 335 : (REALITY ? 0x33 : PISTOL_BODYHIT));\n'
     '#ifdef MISTER_HYBRID\n'
     '                if (!MiSTer_HelpStep(panel, cm->menuID, -1)) // the RTCM help pages (patch_nbloodhelp.py)\n'
     '#endif\n'
     '                Menu_AnimateChange(panel->previousID, panel->previousAnimation);\n'),
    ('                S_PlaySound(RR ? 335 : (REALITY ? 0x33 : PISTOL_BODYHIT));\n'
     '                Menu_AnimateChange(panel->nextID, panel->nextAnimation);\n',
     '                S_PlaySound(RR ? 335 : (REALITY ? 0x33 : PISTOL_BODYHIT));\n'
     '#ifdef MISTER_HYBRID\n'
     '                if (!MiSTer_HelpStep(panel, cm->menuID, 1)) // the RTCM help pages (patch_nbloodhelp.py)\n'
     '#endif\n'
     '                Menu_AnimateChange(panel->nextID, panel->nextAnimation);\n'),
])

# ---------------------------------------------------------------- Blood and Cryptic Passage (nblood-bin)
edit('source/blood/src/menu.cpp', [
    ('void SetupHelpOrderMenu(void)\n'
     '{\n',
     loader('BLOOD') +
     '#ifdef MISTER_HYBRID\n'
     '// one item of the HELP menu a page, paged as the game\'s own (CGameMenuItemQAV::Event)\n'
     'class CGameMenuItemMiSTerHelp : public CGameMenuItem\n'
     '{\n'
     'public:\n'
     '    int nPage;\n'
     '    CGameMenuItemMiSTerHelp() { nPage = 0; m_pzText = NULL; m_nFont = 0; m_nX = m_nY = m_nWidth = 0; bEnable = 0; }\n'
     '    virtual void Draw(void)\n'
     '    {\n'
     '        videoClearScreen(0);\n'
     '        if (nPage < MiSTer_HelpPages())\n'
     '            rotatesprite(160<<16, 100<<16, 65536, 0, MISTER_HELPTILE + nPage, 0, 0, 2+8+64, 0, 0, xdim-1, ydim-1);\n'
     '    }\n'
     '    virtual bool Event(CGameMenuEvent &event)\n'
     '    {\n'
     '        switch (event.at0)\n'
     '        {\n'
     '        case kMenuEventLeft:\n'
     '        case kMenuEventBackSpace:\n'
     '            pMenu->FocusPrevItem();\n'
     '            return false;\n'
     '        case kMenuEventRight:\n'
     '        case kMenuEventEnter:\n'
     '        case kMenuEventSpace:\n'
     '            pMenu->FocusNextItem();\n'
     '            return false;\n'
     '        }\n'
     '        return CGameMenuItem::Event(event);\n'
     '    }\n'
     '};\n'
     'static CGameMenuItemMiSTerHelp itemMiSTerHelp[64];\n'
     '#endif\n'
     '\n'
     'void SetupHelpOrderMenu(void)\n'
     '{\n'),
    ('    itemHelp3BQAV.bEnable = 1;\n'
     '    itemHelp3BQAV.bNoDraw = 1;\n'
     '}\n',
     '    itemHelp3BQAV.bEnable = 1;\n'
     '    itemHelp3BQAV.bNoDraw = 1;\n'
     '#ifdef MISTER_HYBRID\n'
     '    for (int i = 0; i < MiSTer_HelpPages(); i++)   // the RTCM pages after the game\'s four (patch_nbloodhelp.py)\n'
     '    {\n'
     '        itemMiSTerHelp[i].nPage = i;\n'
     '        menuOrder.Add(&itemMiSTerHelp[i], false);\n'
     '        itemMiSTerHelp[i].bEnable = 1;\n'
     '        itemMiSTerHelp[i].bNoDraw = 1;\n'
     '    }\n'
     '#endif\n'
     '}\n'),
])

# ---------------------------------------------------------------- PowerSlave (pcexhumed)
edit('source/exhumed/src/menu.cpp', [
    ('short nMenuKeys[] = { sc_N, sc_L, sc_M, sc_V, sc_Q, sc_None };',
     '#ifdef MISTER_HYBRID\n'
     'short nMenuKeys[] = { sc_N, sc_L, sc_M, sc_V, sc_H, sc_Q, sc_None }; // MiSTer: H for HELP (patch_nbloodhelp.py)\n'
     '#else\n'
     'short nMenuKeys[] = { sc_N, sc_L, sc_M, sc_V, sc_Q, sc_None };\n'
     '#endif\n'
     '//'),
    ('    kMenuVolume,\n'
     '    kMenuQuitGame,\n',
     '    kMenuVolume,\n'
     '#ifdef MISTER_HYBRID\n'
     '    kMenuHelp,     // MiSTer: the RTCM help pages (patch_nbloodhelp.py)\n'
     '#endif\n'
     '    kMenuQuitGame,\n'),
    ('void ClearCinemaSeen()\n',
     loader('EX') +
     '#ifdef MISTER_HYBRID\n'
     '// the pages, one on the screen at a time: right / down / Enter / Space next, left / up back, Esc closes\n'
     'static void menu_MiSTerHelp(void)\n'
     '{\n'
     '    int const n = MiSTer_HelpPages();\n'
     '    int page = 0;\n'
     '\n'
     '    KB_ClearKeysDown();\n'
     '    while (n > 0)\n'
     '    {\n'
     '        HandleAsync();\n'
     '        videoClearScreen(0);\n'
     '        rotatesprite(160 << 16, 100 << 16, 65536, 0, MISTER_HELPTILE + page, 0, 0, 2 + 8 + 64, 0, 0, xdim - 1, ydim - 1);\n'
     '        videoNextPage();\n'
     '        int dir = 0;\n'
     '        if (KB_KeyDown[sc_Escape])\n'
     '        {\n'
     '            KB_KeyDown[sc_Escape] = 0;\n'
     '            PlayLocalSound(StaticSound[kSoundSwitchFoot], 0);\n'
     '            break;\n'
     '        }\n'
     '        if (KB_KeyDown[sc_RightArrow] || KB_KeyDown[sc_DownArrow] || KB_KeyDown[sc_Return] || KB_KeyDown[sc_Space])\n'
     '            dir = 1;\n'
     '        else if (KB_KeyDown[sc_LeftArrow] || KB_KeyDown[sc_UpArrow])\n'
     '            dir = -1;\n'
     '        if (dir)\n'
     '        {\n'
     '            KB_KeyDown[sc_RightArrow] = KB_KeyDown[sc_DownArrow] = KB_KeyDown[sc_Return] = KB_KeyDown[sc_Space] = 0;\n'
     '            KB_KeyDown[sc_LeftArrow] = KB_KeyDown[sc_UpArrow] = 0;\n'
     '            page = (page + dir + n) % n;\n'
     '            PlayLocalSound(StaticSound[kSoundSwitchWtr1], 0);\n'
     '        }\n'
     '    }\n'
     '    menu_ResetKeyTimer();\n'
     '}\n'
     '#endif\n'
     '\n'
     'void ClearCinemaSeen()\n'),
    ('    short ptr[5];\n',
     '    short ptr[kMenuMaxItems];   // MiSTer: one more with HELP (was 5)\n'),
    ('        int y = 65 - tilesiz[kMenuNewGameTile].y / 2;\n',
     '#ifdef MISTER_HYBRID\n'
     '        int const kStep = 19;      // six items with HELP: a little closer, a little higher (patch_nbloodhelp.py)\n'
     '        int y = 58 - tilesiz[kMenuNewGameTile].y / 2;\n'
     '#else\n'
     '        int const kStep = 22;\n'
     '        int y = 65 - tilesiz[kMenuNewGameTile].y / 2;\n'
     '#endif\n'),
    ('            picanm[j + kMenuNewGameTile].xofs = 0;\n'
     '            picanm[j + kMenuNewGameTile].yofs = 0;\n'
     '            rotatesprite(160 << 16, (y + tilesiz[j + kMenuNewGameTile].y) << 16, zoomsize, 0, kMenuNewGameTile + j, shade, 0, 2, 0, 0, xdim, ydim);\n'
     '\n'
     '            y += 22;\n',
     '#ifdef MISTER_HYBRID\n'
     '            // HELP: the blank button with the word on it; the items after it are the tiles one back\n'
     '            int const nTile = j == kMenuHelp ? kMenuBlankTitleTile : kMenuNewGameTile + j - (j > kMenuHelp);\n'
     '            picanm[nTile].xofs = 0;\n'
     '            picanm[nTile].yofs = 0;\n'
     '            rotatesprite(160 << 16, (y + tilesiz[nTile].y) << 16, zoomsize, 0, nTile, shade, 0, 2, 0, 0, xdim, ydim);\n'
     '            if (j == kMenuHelp && zoomsize >= 0x10000)\n'
     '                myprintext(160 - MyGetStringWidth("HELP") / 2, y + tilesiz[nTile].y - 4, "HELP", shade);\n'
     '#else\n'
     '            picanm[j + kMenuNewGameTile].xofs = 0;\n'
     '            picanm[j + kMenuNewGameTile].yofs = 0;\n'
     '            rotatesprite(160 << 16, (y + tilesiz[j + kMenuNewGameTile].y) << 16, zoomsize, 0, kMenuNewGameTile + j, shade, 0, 2, 0, 0, xdim, ydim);\n'
     '#endif\n'
     '\n'
     '            y += kStep;\n'),
    ('        int markerY = (22 * nMenu) + 53;\n',
     '#ifdef MISTER_HYBRID\n'
     '        int markerY = (kStep * nMenu) + 46;\n'
     '#else\n'
     '        int markerY = (22 * nMenu) + 53;\n'
     '#endif\n'),
    ('            l = 4;\n'
     'LABEL_21:\n',
     '            l = kMenuQuitGame;   // was 4: HELP comes before QUIT on the MiSTer\n'
     'LABEL_21:\n'),
    ('                case kMenuQuitGame:\n'
     '                {\n'
     '                    StopAllSounds();\n',
     '#ifdef MISTER_HYBRID\n'
     '                case kMenuHelp:            // the RTCM help pages (patch_nbloodhelp.py)\n'
     '                {\n'
     '                    menu_MiSTerHelp();\n'
     '                    menu_ResetZoom();\n'
     '                    menu_ResetKeyTimer();\n'
     '                    break;\n'
     '                }\n'
     '#endif\n'
     '                case kMenuQuitGame:\n'
     '                {\n'
     '                    StopAllSounds();\n'),
])
