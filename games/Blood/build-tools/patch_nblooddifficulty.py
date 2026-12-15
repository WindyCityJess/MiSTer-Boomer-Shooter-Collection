"""NBlood (Blood, Redneck Rampage) on the MiSTer: the OSD Cheats page's Difficulty line (QOL.txt "Mid-game difficulty
switching"; WindyCityJess, written with AI assistance, 2026-12-15). Bits 52:50 of the NBloodD core (cores/NBlood_MiSTer
core/NBlood.sv): As chosen, 1, 2, 3, 4, 5. Picking a number in a game sets the game's difficulty, once, with a
message; "As chosen" leaves it alone; picked in the title, it applies once a game runs.
Blood: nDifficulty (enemies' aim, speed and attacks, at once), nDifficultyQuantity (which enemies a level spawns: the
next level) and nDifficultyHealth (their damage: at once, the table recomputed as at a level's start).
Redneck Rampage: the skill, as in the EDuke32 core (the whole change from the next level). PowerSlave has no
difficulty setting. Idempotent. usage: patch_nblooddifficulty.py <nblood tree>"""
import os, sys
src = os.path.join(sys.argv[1], 'source')
TAG = 'patch_nblooddifficulty.py'

def patch(rel, edits):
    # Each edit is skipped when its result ("done") is there already. Blood's Cheats block is rewritten by
    # patch_nblood_mister.py at every build, so the function goes after it (before UpdateSticks), and a call or a
    # line is never added twice (2026-12-15).
    p = os.path.join(src, rel)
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

ANCHOR = 'static void UpdateSticks(void)\n'
FN = 'static void UpdateDifficulty(void)'
HEAD = ('// Difficulty (' + TAG + '): the number picked on the OSD becomes the game\'s difficulty, once, when the\n'
        '// line changes (picked in the title: once a game runs)\n'
        + FN + '\n{\n'
        '    static int last = -1;\n'
        '    int const want = misterOption(MISTER_OPT_SKILL, 3);\n')
BODY = ('    if (last < 0)\n        last = want;    // the setting the game started with is no change\n'
        '    if (!playing || want == last)\n        return;\n'
        '    last = want;\n'
        '    if (want == 0 || want > 5)\n        return;         // As chosen\n')
CALL = ('    UpdateSpeed();\n', '    UpdateSpeed();\n    UpdateDifficulty();\n', '    UpdateDifficulty();\n')

patch('build/include/mister.h', [(
    '(patch_nbloodspeed.py)\n',
    '(patch_nbloodspeed.py)\n'
    '    MISTER_OPT_SKILL         = 50, // 3 bits: Difficulty, As chosen, 1..5 (' + TAG + ')\n', 'MISTER_OPT_SKILL')])
patch('blood/src/mister_port.cpp', [
    (ANCHOR, HEAD +
     '    int const playing = gGameStarted && !gDemo.at1 && gGameOptions.nGameType == kGameTypeSinglePlayer\n'
     '                        && gInputMode != INPUT_MODE_3;\n' + BODY +
     '    static char const *const names[5] = { "Still Kicking", "Pink On The Inside", "Lightly Broiled", "Well Done",\n'
     '                                          "Extra Crispy" };\n'
     '    int const d = want - 1;\n'
     '    gSkill = d;\n'
     '    gGameOptions.nDifficulty = gGameOptions.nDifficultyQuantity = gGameOptions.nDifficultyHealth = d;\n'
     '    for (int i = 0; i < kDudeMax - kDudeBase; i++)   // the enemies\' damage, as actInit does it\n'
     '        for (int j = 0; j < kDamageMax; j++)\n'
     '            dudeInfo[i].curDamage[j] = mulscale8(DudeDifficulty[d], dudeInfo[i].startDamage[j]);\n'
     '    static char msg[64];\n'
     '    Bsnprintf(msg, sizeof(msg), "Difficulty: %s", names[d]);\n'
     '    viewSetMessage(msg);\n'
     '}\n\n' + ANCHOR, FN),
    CALL])
patch('rr/src/mister_port.cpp', [
    (ANCHOR, HEAD +
     '    auto const pPlayer = g_player[myconnectindex].ps;\n'
     '    int const playing = (pPlayer->gm & MODE_GAME) && !(pPlayer->gm & (MODE_DEMO | MODE_EOL | MODE_RESTART))\n'
     '                        && numplayers < 2 && ud.recstat == 0;\n' + BODY +
     '    int skills = 0;\n'
     '    while (skills < MAXSKILLS && g_skillNames[skills][0])\n        skills++;\n'
     '    int const skill = want < skills ? want : skills;\n'
     '    if (skill < 1)\n        return;\n'
     '    ud.player_skill = ud.m_player_skill = skill;\n'
     '    Bsprintf(apStrings[QUOTE_RESERVED4], "Difficulty: %s", g_skillNames[skill - 1]);\n'
     '    P_DoQuote(QUOTE_RESERVED4, pPlayer);\n'
     '}\n\n' + ANCHOR, FN),
    CALL])
