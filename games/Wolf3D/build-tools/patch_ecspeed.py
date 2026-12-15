"""ECWolf (Wolfenstein 3D, Spear of Destiny, Corridor 7, Dune II's ECWolf set) on the MiSTer: the OSD Cheats page's
Game Speed line (QOL.txt "Fast-forward / turbo" and the cheat menu's "slower game speed"; WindyCityJess, written with
AI assistance, 2026-12-15). Bits 43:41 of the ECWolf core (cores/ecwolf_MiSTer core/ECWolf.sv): 100%, 150%, 200%,
50%, 75%. MiSTer_FrameTics, the game's tics from the core's fields, counts each field as that share of its time.
Idempotent. usage: patch_ecspeed.py <ecwolf tree>"""
import os, sys
p = os.path.join(sys.argv[1], 'src', 'mister', 'mister.cpp')
TAG = 'patch_ecspeed.py'
s = open(p, encoding='utf-8', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
old = '\tTicAccum += fields * ticsPerField;\n'.replace('\n', nl)
new = ('\t// the OSD Cheats page\'s Game Speed, bits 43:41 (' + TAG + ', 2026-12-15): 100, 150, 200, 50, 75 %\n'
       '\tstatic const uint32_t speed[8] = { 100, 150, 200, 50, 75, 100, 100, 100 };\n'
       '\tTicAccum += (uint32_t)((uint64_t)fields * ticsPerField * speed[MH_OSD_GAME_BITS(MH_OSDStatus(), 41, 3) & 7] / 100);\n'
       ).replace('\n', nl)
if TAG in s:
    print('mister.cpp already')
else:
    assert s.count(old) == 1, s.count(old)
    open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new))
    print('mister.cpp patched')
