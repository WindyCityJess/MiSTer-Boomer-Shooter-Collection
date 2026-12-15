"""EDuke32 on the MiSTer: the OSD Cheats page's Difficulty line (QOL.txt "Mid-game difficulty switching"; WindyCityJess,
written with AI assistance, 2026-12-15). Bits 47:45 of the EDuke32 core (shared/EDuke32/core/EDuke32.sv): As chosen,
1, 2, 3, 4, 5. Picking a number in a game sets the game's skill to it (the game's own skill names; a number past the
game's last skill is its last), with a message; "As chosen" leaves the skill alone. Picked in the title, it applies
once a game runs. The skill decides which monsters a level spawns, so the whole change shows from the next level
(or a restart of this one); what the game checks while playing (CON "ifskill", Damn I'm Good's refusal of cheats)
follows at once. Every game of the EDuke32 core. Idempotent. usage: patch_middifficulty.py <eduke32 tree>"""
import os, sys
p = os.path.join(sys.argv[1], 'source', 'duke3d', 'src', 'mister_port.cpp')
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
TAG = 'patch_middifficulty.py'

def edit(old, new):
    global s
    old, new = old.replace('\n', nl), new.replace('\n', nl)
    assert s.count(old) == 1, (old[:60], s.count(old))
    s = s.replace(old, new)

if TAG in s:
    print('mister_port.cpp already'); sys.exit(0)
edit('#define OPT_SPEED      42', '#define OPT_SKILL      45 // Difficulty, bits 47:45 (' + TAG + ', 2026-12-15)\n'
     '#define OPT_SPEED      42')
edit('static void UpdateCheats(void)\n{\n',
     '// Difficulty (' + TAG + '): the number picked on the OSD becomes the game\'s skill, once, when the line\n'
     '// changes (picked in the title: once a game runs)\n'
     'static void UpdateDifficulty(void)\n'
     '{\n'
     '    static int last = -1;\n'
     '    auto const pPlayer = g_player[myconnectindex].ps;\n'
     '    int const want = OSDOption(OPT_SKILL, 3);\n'
     '    int const playing = (pPlayer->gm & MODE_GAME) && !(pPlayer->gm & (MODE_DEMO | MODE_EOL | MODE_RESTART))\n'
     '                        && numplayers < 2 && ud.recstat == 0;\n'
     '    if (last < 0)\n'
     '        last = want;    // the setting the game started with is no change\n'
     '    if (!playing || want == last)\n'
     '        return;\n'
     '    last = want;\n'
     '    if (want == 0 || want > 5)\n'
     '        return;         // As chosen\n'
     '    int skills = 0;\n'
     '    while (skills < MAXSKILLS && g_skillNames[skills][0])\n'
     '        skills++;\n'
     '    int const skill = want < skills ? want : skills;\n'
     '    if (skill < 1)\n'
     '        return;\n'
     '    ud.player_skill = ud.m_player_skill = skill;\n'
     '    Bsprintf(apStrings[QUOTE_RESERVED4], "Difficulty: %s", g_skillNames[skill - 1]);\n'
     '    P_DoQuote(QUOTE_RESERVED4, pPlayer);\n'
     '}\n\n'
     'static void UpdateCheats(void)\n{\n')
edit('    UpdateSpeed();\n', '    UpdateSpeed();\n    UpdateDifficulty();\n')
open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
print('mister_port.cpp patched')
