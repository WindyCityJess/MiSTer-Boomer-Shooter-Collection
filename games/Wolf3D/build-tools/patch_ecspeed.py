"""ECWolf (Wolfenstein 3D, Spear of Destiny, Corridor 7, Dune II's ECWolf set) on the MiSTer: the OSD Cheats page's
Game Speed line (QOL.txt "Fast-forward / turbo" and the cheat menu's "slower game speed"; WindyCityJess, written with
AI assistance, 2026-12-15). Bits 43:41 of the ECWolf core (cores/ecwolf_MiSTer core/ECWolf.sv): 100%, 150%, 200%,
50%, 75%. MiSTer_FrameTics, the game's tics from the core's fields, counts each field as that share of its time while
a level is played (PlayLoop, misterInPlay) and no demo plays: the title pages, intermissions and the title's demos keep
their own pace (scaled, they moved the menu presses of a test: Read This!, the quit prompt; SS1, 2026-12-15).
Idempotent. usage: patch_ecspeed.py <ecwolf tree>"""
import os, sys
src = os.path.join(sys.argv[1], 'src')
TAG = 'patch_ecspeed.py'

def load(rel):
    p = os.path.join(src, rel)
    s = open(p, encoding='utf-8', newline='').read()
    return p, s, ('\r\n' if '\r\n' in s else '\n')

# mister.cpp: the speed in MiSTer_FrameTics
p, s, nl = load('mister/mister.cpp')
new = ('\t// the OSD Cheats page\'s Game Speed, bits 43:41 (' + TAG + ', 2026-12-15): 100, 150, 200, 50, 75 %, while a\n'
       '\t// level is played (misterInPlay, PlayLoop) and no demo plays\n'
       '\tstatic const uint32_t speed[8] = { 100, 150, 200, 50, 75, 100, 100, 100 };\n'
       '\tconst uint32_t pct = misterInPlay && !demoplayback ? speed[MH_OSD_GAME_BITS(MH_OSDStatus(), 41, 3) & 7] : 100;\n'
       '\tTicAccum += (uint32_t)((uint64_t)fields * ticsPerField * pct / 100);\n').replace('\n', nl)
MEASURE = ('\t{\t// every 600 fields (10 s) at another speed: the game\'s clock against the fields (the log\'s proof, 2026-12-16)\n'
           '\t\tstatic uint64_t m_raw, m_scaled;\n'
           '\t\tstatic uint32_t m_fields;\n'
           '\t\tm_raw += (uint64_t)fields * ticsPerField;\n'
           '\t\tm_scaled += (uint64_t)fields * ticsPerField * pct / 100;\n'
           '\t\tif ((m_fields += fields) >= 600)\n'
           '\t\t{\n'
           '\t\t\tif (pct != 100 && m_raw)\n'
           '\t\t\t\tprintf("mister: game clock %.2fx real\\n", (double)m_scaled / (double)m_raw);\n'
           '\t\t\tfflush(stdout);\n'
           '\t\t\tm_raw = m_scaled = 0;\n'
           '\t\t\tm_fields = 0;\n'
           '\t\t}\n'
           '\t}\n').replace('\n', nl)
accum = '\tTicAccum += (uint32_t)((uint64_t)fields * ticsPerField * pct / 100);\n'.replace('\n', nl)
if 'misterInPlay && !demoplayback' in s and 'game clock %.2fx' not in s:
    assert s.count(accum) == 1
    open(p, 'w', encoding='utf-8', newline='').write(s.replace(accum, accum + MEASURE))
    print('mister.cpp measured')
elif 'misterInPlay && !demoplayback' in s:
    print('mister.cpp already')
else:
    if TAG in s:   # an earlier version: replaced
        i = s.index('\t// the OSD Cheats page\'s Game Speed, bits 43:41')
        j = s.index('/ 100);', i) + len('/ 100);') + len(nl)
        old = s[i:j]
    else:
        old = '\tTicAccum += fields * ticsPerField;\n'.replace('\n', nl)
        assert s.count(old) == 1, s.count(old)
    s = s.replace(old, new + MEASURE)
    decl = 'bool MiSTer_FrameTics(unsigned &tics, int &frac)'
    assert s.count(decl) == 1
    s = s.replace(decl, 'bool misterInPlay;   // PlayLoop runs (' + TAG + ')' + nl + nl + decl)
    open(p, 'w', encoding='utf-8', newline='').write(s)
    print('mister.cpp patched')

# wl_play.cpp: misterInPlay while PlayLoop runs
p, s, nl = load('wl_play.cpp')
if TAG in s:
    print('wl_play.cpp already')
else:
    a = '\tplaystate = ex_stillplaying;\n\tResetTimeCount();\n'.replace('\n', nl)
    b = '\twhile (!playstate && !startgame);\n\n\tif (playstate != ex_died)\n'.replace('\n', nl)
    assert s.count(a) == 1 and s.count(b) == 1, (s.count(a), s.count(b))
    s = s.replace(a, ('\textern bool misterInPlay;   // Game Speed applies (' + TAG + ')\n\tmisterInPlay = true;\n').replace('\n', nl) + a)
    s = s.replace(b, '\twhile (!playstate && !startgame);\n\tmisterInPlay = false;\n\n\tif (playstate != ex_died)\n'.replace('\n', nl))
    open(p, 'w', encoding='utf-8', newline='').write(s)
    print('wl_play.cpp patched')
