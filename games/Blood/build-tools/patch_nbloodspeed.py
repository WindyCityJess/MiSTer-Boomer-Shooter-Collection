"""NBlood (Blood, Redneck Rampage, PowerSlave) on the MiSTer: the OSD Cheats page's Game Speed line, as the EDuke32
core's (QOL.txt "Fast-forward / turbo" and the cheat menu's "slower game speed"; WindyCityJess, written with AI
assistance, 2026-12-15). Bits 49:47 of the NBloodD core (cores/NBlood_MiSTer core/NBlood.sv): 100%, 150%, 200%,
50%, 75%. The game's clock runs at that share of its 120 Hz while a level is played alone; menus, demos and the title
keep 120 Hz. Redneck Rampage through its own G_InitTimer; Blood and PowerSlave by timerInit (PowerSlave's tick
handler set again, timerInit clears it). Idempotent. usage: patch_nbloodspeed.py <nblood tree>"""
import os, sys
src = os.path.join(sys.argv[1], 'source')
TAG = 'patch_nbloodspeed.py'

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

PCT = '    static int const percent[8] = { 100, 150, 200, 50, 75, 100, 100, 100 };\n'
ANCHOR = 'static void UpdateSticks(void)\n'
FN = 'static void UpdateSpeed(void)'

def speed_fn(play, apply):
    return ('// Game Speed (' + TAG + '): the game\'s clock at 100, 150, 200, 50 or 75 % of 120 Hz while a level is\n'
            '// played alone; 120 Hz again in the menus, demos and the title\n'
            + FN + '\n{\n' + PCT +
            '    static int applied = 120;\n'
            '    int const play = ' + play + ';\n'
            '    int const want = play ? 120 * percent[misterOption(MISTER_OPT_SPEED, 3)] / 100 : 120;\n'
            '    if (want == applied)\n        return;\n' + apply +
            '    printf("mister: game speed %d tics a second\\n", want);   // stdout: the launcher\'s log, every game\n'
            '    fflush(stdout);\n'
            '    applied = want;\n}\n\n')

# after Blood's block, which patch_nblood_mister.py checks as one piece
GIVE_END = '200% Armor (GRISWOLD), All Armor (CLARICE)\n'
patch('build/include/mister.h', [(
    GIVE_END,
    GIVE_END + '    MISTER_OPT_SPEED         = 47, // 3 bits, every game: Game Speed 100/150/200/50/75 % (' + TAG + ')\n',
    'MISTER_OPT_SPEED')])
patch('rr/src/mister_port.cpp', [
    (ANCHOR, speed_fn('(g_player[myconnectindex].ps->gm & MODE_GAME)\n'
                      '                     && !(g_player[myconnectindex].ps->gm & (MODE_DEMO | MODE_MENU | MODE_EOL))\n'
                      '                     && numplayers < 2 && ud.recstat == 0',
                      '    G_InitTimer(want);\n') + ANCHOR, FN),
    ('    UpdateCheats();\n', '    UpdateCheats();\n    UpdateSpeed();\n', '    UpdateSpeed();\n')])
patch('blood/src/mister_port.cpp', [
    (ANCHOR, speed_fn('gGameStarted && !gDemo.at1 && gGameOptions.nGameType == kGameTypeSinglePlayer\n'
                      '                     && gInputMode == INPUT_MODE_0 && !gGameMenuMgr.m_bActive',
                      '    timerInit(want);\n') + ANCHOR, FN),
    ('    UpdateCheats();\n', '    UpdateCheats();\n    UpdateSpeed();\n', '    UpdateSpeed();\n')])
patch('exhumed/src/mister_port.cpp', [
    (ANCHOR, 'void timerhandler();\nextern short bPlayback;   // bInDemo stays set in a game started over the title demo\n\n' +
     speed_fn('PlayingSeen && !bPlayback && !nNetPlayerCount',
              '    timerInit(want);\n    timerSetCallback(timerhandler);\n') + ANCHOR, FN),
    ('    UpdateCheats();\n    UpdateMenuKeys();\n', '    UpdateCheats();\n    UpdateSpeed();\n    UpdateMenuKeys();\n',
     '    UpdateSpeed();\n')])
# PowerSlave: the game's own move tick says "in play" too. A game started from the menu ran with PlayingSeen 0
# throughout (SS1 debug log, 2026-12-16: seen 0, opt 2, while a level's music played), so Game Speed never left 120.
patch('exhumed/src/exhumed.cpp', [
    ('static void GameMove(void)\n{\n    FixPalette();\n',
     'static void GameMove(void)\n{\n#ifdef MISTER_HYBRID\n    MiSTer_Playing();   // a level is being played (' + TAG + ')\n#endif\n    FixPalette();\n',
     'MiSTer_Playing();   // a level is being played')])
