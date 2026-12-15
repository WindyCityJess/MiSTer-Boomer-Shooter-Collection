"""Corridor 8 on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-02): the menu of a running mission
has no QUIT (Jess: "Remove End Game and Quit Game from every in game menu"; leaving a game is the OSD's Reset
or another core). The title menu keeps QUIT. Under MISTER_HYBRID. Idempotent. usage: patch_c8quit.py <jfcorr8 tree>"""
import os, sys
p = os.path.join(sys.argv[1], 'src/corr7men.c')
s = open(p, encoding='latin1', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
old = '''     {1,MENUOPTION_NONE,"QUIT",0,0,0,0,FONT_BIGFONT}
},*menu2Names[NUMMENUOPTIONS];
'''.replace('\n', nl)
new = '''#ifdef MISTER_HYBRID
     {0,MENUOPTION_NONE,"QUIT",0,0,0,0,FONT_BIGFONT}   // MiSTer: no QUIT in the menu of a running mission (WindyCityJess, 2026-12-02)
#else
     {1,MENUOPTION_NONE,"QUIT",0,0,0,0,FONT_BIGFONT}
#endif
},*menu2Names[NUMMENUOPTIONS];
'''.replace('\n', nl)
if new in s:
    print('corr7men.c already')
else:
    assert s.count(old) == 1, s.count(old)
    open(p, 'w', encoding='latin1', newline='').write(s.replace(old, new))
    print('corr7men.c patched')
