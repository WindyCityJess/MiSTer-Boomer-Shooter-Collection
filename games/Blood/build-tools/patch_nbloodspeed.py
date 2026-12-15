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
    p = os.path.join(src, rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    if TAG in s:
        print(rel, 'already'); return
    for old, new in edits:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        assert s.count(old) == 1, (rel, old[:60], s.count(old))
        s = s.replace(old, new)
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched')

PCT = '    static int const percent[8] = { 100, 150, 200, 50, 75, 100, 100, 100 };\n'

def speed_fn(play, apply):
    return ('// Game Speed (' + TAG + '): the game\'s clock at 100, 150, 200, 50 or 75 % of 120 Hz while a level is\n'
            '// played alone; 120 Hz again in the menus, demos and the title\n'
            'static void UpdateSpeed(void)\n{\n' + PCT +
            '    static int applied = 120;\n'
            '    int const play = ' + play + ';\n'
            '    int const want = play ? 120 * percent[misterOption(MISTER_OPT_SPEED, 3)] / 100 : 120;\n'
            '    if (want == applied)\n        return;\n' + apply +
            '    applied = want;\n}\n\n')

patch('build/include/mister.h', [(
    '    MISTER_OPT_BLOOD_GIVE    = 44,',
    '    MISTER_OPT_SPEED         = 47, // 3 bits, every game: Game Speed 100/150/200/50/75 % (' + TAG + ')\n'
    '    MISTER_OPT_BLOOD_GIVE    = 44,')])
patch('rr/src/mister_port.cpp', [
    ('static void UpdateCheats(void)\n',
     speed_fn('(g_player[myconnectindex].ps->gm & MODE_GAME)\n'
              '                     && !(g_player[myconnectindex].ps->gm & (MODE_DEMO | MODE_MENU | MODE_EOL))\n'
              '                     && numplayers < 2 && ud.recstat == 0',
              '    G_InitTimer(want);\n') + 'static void UpdateCheats(void)\n'),
    ('    UpdateCheats();\n', '    UpdateCheats();\n    UpdateSpeed();\n')])
patch('blood/src/mister_port.cpp', [
    ('static void UpdateCheats(void)\n',
     speed_fn('gGameStarted && !gDemo.at1 && gGameOptions.nGameType == kGameTypeSinglePlayer\n'
              '                     && gInputMode == INPUT_MODE_0 && !gGameMenuMgr.m_bActive',
              '    timerInit(want);\n') + 'static void UpdateCheats(void)\n'),
    ('    UpdateCheats();\n', '    UpdateCheats();\n    UpdateSpeed();\n')])
patch('exhumed/src/mister_port.cpp', [
    ('static void UpdateCheats(void)\n',
     'void timerhandler();\n\n' +
     speed_fn('PlayingSeen && !bInDemo && !nNetPlayerCount',
              '    timerInit(want);\n    timerSetCallback(timerhandler);\n') + 'static void UpdateCheats(void)\n'),
    ('    UpdateCheats();\n    UpdateMenuKeys();\n', '    UpdateCheats();\n    UpdateSpeed();\n    UpdateMenuKeys();\n')])
