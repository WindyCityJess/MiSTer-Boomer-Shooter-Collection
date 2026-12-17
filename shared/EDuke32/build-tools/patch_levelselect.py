"""EDuke32 on the MiSTer: level select for levels already reached (QOL.txt "Level select: Replay any previously reached
level on demand", 2026-12-16). Each level the player enters raises that episode's furthest level (console variables
cl_mister_reached0..7, saved in the cfg). On the Select Skill screen, Left / Right pick the level to start at, from the
episode's first to its furthest; a line under the skills names it ("< E1L3 Death Row >"); the skill
chosen then starts there. User maps and episodes with nothing reached yet keep the first level. Every game of the
EDuke32 core. WindyCityJess, written with AI assistance, 2026-12-16. Idempotent. usage: patch_levelselect.py <tree>"""
import os, sys
TAG = 'patch_levelselect.py'
SRC = os.path.join(sys.argv[1], 'source', 'duke3d', 'src')

def patch(rel, edits):
    p = os.path.join(SRC, rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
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
        open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched' if n else 'already')

# the furthest level of each episode, saved
CV = '        { "cl_viewbob", "player head bobbing" CVAR_BOOL_OPTSTR, (void *)&ud.viewbob, CVAR_BOOL, 0, 1 },\n'
cvars = ''.join('        { "cl_mister_reached%d", "the furthest level reached in episode %d (level select, %s)", (void *)&mister_reached[%d], CVAR_INT, 0, MAXLEVELS-1 },\n'
                % (i, i + 1, TAG, i) for i in range(8))
patch('osdcmds.cpp', [
    (CV, CV + cvars, '"cl_mister_reached0"'),
    ('int32_t r_pr_defaultlights = 1;\n',
     'int32_t r_pr_defaultlights = 1;\nint32_t mister_reached[8];   // the furthest level of each episode (' + TAG + ')\n',
     'int32_t mister_reached[8];')])

patch('premap.cpp', [(
    'int G_EnterLevel(int gameMode)\n{\n',
    'int G_EnterLevel(int gameMode)\n{\n'
    '    {   // the furthest level reached in this episode, for level select (' + TAG + ')\n'
    '        extern int32_t mister_reached[8];\n'
    '        int const v = ud.volume_number, l = ud.level_number;\n'
    '        if (!Menu_HaveUserMap() && (unsigned)v < 8 && (unsigned)l < MAXLEVELS && g_mapInfo[v * MAXLEVELS + l].filename\n'
    '            && l > mister_reached[v])\n'
    '            mister_reached[v] = l;\n'
    '    }\n',
    'the furthest level reached in this episode')])

M = 'menus.cpp'
patch(M, [
    # Left / Right on the skill screen move the starting level
    ('                            Menu_RunInput_EntryLink_Activate(currentry);\n\n'
     '                            if (g_player[myconnectindex].ps->gm&MODE_MENU) // for skill selection\n'
     '                                S_PlaySound(PISTOL_BODYHIT);\n'
     '                        }\n',
     '                            Menu_RunInput_EntryLink_Activate(currentry);\n\n'
     '                            if (g_player[myconnectindex].ps->gm&MODE_MENU) // for skill selection\n'
     '                                S_PlaySound(PISTOL_BODYHIT);\n'
     '                        }\n'
     '                        else if (g_currentMenu == MENU_SKILL && (I_MenuLeft() || I_MenuRight()))\n'
     '                        {   // the level to start at: the episode\'s first to its furthest reached (' + TAG + ')\n'
     '                            extern int32_t mister_reached[8];\n'
     '                            int const v = ud.m_volume_number;\n'
     '                            int const top = (unsigned)v < 8 ? mister_reached[v] : 0;\n'
     '                            int l = ud.m_level_number + (I_MenuRight() ? 1 : -1);\n'
     '                            I_MenuLeftClear(); I_MenuRightClear();\n'
     '                            while (l > 0 && l <= top && !g_mapInfo[v * MAXLEVELS + l].filename)\n'
     '                                l += (l > ud.m_level_number) ? 1 : -1;\n'
     '                            if (l < 0) l = top;\n'
     '                            if (l > top) l = 0;\n'
     '                            ud.m_level_number = l;\n'
     '                            S_PlaySound(KICK_HIT);\n'
     '                        }\n',
     'the level to start at: the episode'),
    # the line under the skills
    ('    case MENU_PLAYER:\n        rotatesprite_fs(origin.x + (260<<16)',
     '    case MENU_SKILL:\n'
     '    {   // the level the skill starts at, when more than the first was reached (' + TAG + ')\n'
     '        extern int32_t mister_reached[8];\n'
     '        int const v = ud.m_volume_number;\n'
     '        if ((unsigned)v < 8 && mister_reached[v] > 0)\n'
     '        {\n'
     '            int const l = ud.m_level_number;\n'
     '            char const *name = g_mapInfo[v * MAXLEVELS + l].name;\n'
     '            Bsprintf(tempbuf, "< E%dL%d %.26s >", v + 1, l + 1, name ? name : "");   // fits the screen (SS1 2026-12-16)\n'
     '            mgametextcenter(origin.x, origin.y + (170<<16), tempbuf);\n'
     '        }\n'
     '    }\n'
     '        break;\n\n'
     '    case MENU_PLAYER:\n        rotatesprite_fs(origin.x + (260<<16)',
     'the level the skill starts at')])
