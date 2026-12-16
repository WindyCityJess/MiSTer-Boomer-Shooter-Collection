"""Screamer (OpenScreamer) on the MiSTer: the publisher's and developer's cards at the start of the opening race are
skipped (QOL.txt "Auto skip all game Manufacturer, Developer or Publisher startup animations, keep all game story
start up animations", Jess, 2026-12-16). The opening race shows LOGOL.SPR sprite 0 ("Virgin Interactive
Entertainment presents") with ATTR.TXT's first block and sprite 1 with its second, then the SCREAMER logo with the
rest; the race now starts at the third block, the SCREAMER logo and the credits after it, the race itself as it was.
OS_LOGO=1 in the game's environment brings the two cards back. WindyCityJess, written with AI assistance,
2026-12-16. Idempotent. usage: patch_screamerlogos.py <openscreamer tree>"""
import os, sys
TAG = 'patch_screamerlogos.py'
p = os.path.join(sys.argv[1], 'port', 'src', 'main.c')
s = open(p, encoding='utf-8', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
if TAG in s:
    print('main.c already'); sys.exit(0)
old = '    g_nattr = text_lines("build/dec/LOCAL/ATTR.TXT", g_attr, 200);\n'.replace('\n', nl)
new = ('    g_nattr = text_lines("build/dec/LOCAL/ATTR.TXT", g_attr, 200);\n'
       '#ifdef MISTER_HYBRID\n'
       '    if (!(getenv("OS_LOGO") && atoi(getenv("OS_LOGO")))) {\n'
       '        /* the publisher\'s and developer\'s cards (blocks 0 and 1) skipped: from the SCREAMER logo (' + TAG + ') */\n'
       '        while (g_in.block < 2 && g_in.line < g_nattr) {\n'
       '            while (g_in.line < g_nattr && g_attr[g_in.line][0] != \'#\') g_in.line++;\n'
       '            g_in.line++; g_in.block++;\n'
       '        }\n'
       '        if (g_in.line >= g_nattr) g_in.line = 0, g_in.block = 0;   /* (not the expected text: as it was) */\n'
       '    }\n'
       '#endif\n').replace('\n', nl)
assert s.count(old) == 1, s.count(old)
open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new))
print('main.c patched')
