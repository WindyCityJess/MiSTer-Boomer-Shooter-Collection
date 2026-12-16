"""ChocolateQuake (Quake, Scourge of Armagon, Dissolution of Eternity) on the MiSTer: the OSD Cheats page's Game Speed
line (QOL.txt "Fast-forward / turbo" and the cheat menu's "slower game speed"; WindyCityJess, written with AI
assistance, 2026-12-15). Bits 39:37 of the ChocolateQuake core (cores/ChocolateQuake_MiSTer core/ChocolateQuake.sv):
100%, 150%, 200%, 50%, 75%. MiSTer_FieldsToSeconds, the time Host_Frame runs each frame (main.c), is that share of
the fields' time. Idempotent. usage: patch_quakespeed.py <chocolatequake tree>"""
import os, sys
p = os.path.join(sys.argv[1], 'src', 'mister', 'src', 'mister_port.c')
TAG = 'patch_quakespeed.py'
s = open(p, encoding='utf-8', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
old = '    return fields * (FIELD_USEC / 1e6);\n'.replace('\n', nl)
new = ('    {   // the OSD Cheats page\'s Game Speed, bits 39:37 (' + TAG + ', 2026-12-15): 100, 150, 200, 50, 75 %\n'
       '        static const int speed[8] = { 100, 150, 200, 50, 75, 100, 100, 100 };\n'
       '        int const pct = MH_IsOpen() ? speed[MH_OSD_GAME_BITS(MH_OSDStatus(), 37, 3) & 7] : 100;\n'
       '        return fields * (FIELD_USEC / 1e6) * pct / 100;\n'
       '    }\n').replace('\n', nl)
if TAG in s:
    print('mister_port.c already')
else:
    assert s.count(old) == 1, s.count(old)
    open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new))
    print('mister_port.c patched')

# 2026-12-16: every 10 s at another speed, the log says how fast the game's time ran against the fields
p2 = p
s = open(p2, encoding='utf-8', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
ret = '        return fields * (FIELD_USEC / 1e6) * pct / 100;\n'.replace('\n', nl)
if 'game clock %.2fx' in s:
    print('mister_port.c measured already')
else:
    assert s.count(ret) == 1
    meas = ('        {   // the log\'s proof of the line (' + TAG + ', 2026-12-16)\n'
            '            static double m_raw, m_scaled;\n'
            '            m_raw += fields * (FIELD_USEC / 1e6);\n'
            '            m_scaled += fields * (FIELD_USEC / 1e6) * pct / 100;\n'
            '            if (m_raw >= 10.0) {\n'
            '                if (pct != 100)\n'
            '                    printf("mister: game clock %.2fx real\\n", m_scaled / m_raw);\n'
            '                fflush(stdout);\n'
            '                m_raw = m_scaled = 0;\n'
            '            }\n'
            '        }\n').replace('\n', nl)
    open(p2, 'w', encoding='utf-8', newline='').write(s.replace(ret, meas + ret))
    print('mister_port.c measured')
