"""Shadow Warrior (jfsw) on the MiSTer: the jfSW core's View Bob line (bit 61: On, Off; QOL.txt "Motion comfort toggles",
one of Jess's priority items, 2026-12-16). Off draws the view without the walking bob (draw.c adds the player's
bob_z to the camera height; the game's movement and its demos are unchanged, only the picture).
WindyCityJess, written with AI assistance, 2026-12-16. Idempotent. usage: patch_swbob.py <jfsw tree>"""
import os, sys
root = sys.argv[1]
TAG = 'patch_swbob.py'

def edit(rel, old, new, done):
    p = os.path.join(root, rel)
    s = open(p, encoding='latin1', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    if done in s:
        print(rel, 'already'); return
    old, new = old.replace('\n', nl), new.replace('\n', nl)
    assert s.count(old) == 1, (rel, s.count(old))
    open(p, 'w', encoding='latin1', newline='').write(s.replace(old, new))
    print(rel, 'patched')

edit('src/mister_port.c', 'int MiSTer_CheatTriggers(void)\n{',
     '// the jfSW core\'s View Bob line, bit 61: 1 = Off (' + TAG + ', 2026-12-16)\n'
     'int MiSTer_ViewBobOff(void)\n{\n    return MH_IsOpen() && MH_OSD_GAME_BITS(MH_OSDStatus(), 61, 1);\n}\n\n'
     'int MiSTer_CheatTriggers(void)\n{', 'int MiSTer_ViewBobOff(void)')
edit('src/draw.c', '        tz += camerapp->bob_z;\n',
     '        {\n            extern int MiSTer_ViewBobOff(void);   // ' + TAG + ': View Bob Off on the OSD\n'
     '            if (!MiSTer_ViewBobOff())\n                tz += camerapp->bob_z;\n        }\n',
     'MiSTer_ViewBobOff())')
