"""TekWar on the MiSTer: the publisher's logo film at start is skipped, the story films stay (QOL.txt "Auto skip all
game Manufacturer, Developer or Publisher startup animations, keep all game story start up animations", Jess,
2026-12-16; Jess 2026-12-17: "TekWars intro video is not decoding correctly ... the second one worked"). The start
played TVOPEN.SMK ("IntraCorp Entertainment presents a Capstone Release", the film that showed wrongly on the SS1),
then INTRO.SMK (William Shatner); TEKNDIE / TEKINTRO played only if TVOPEN failed. Now: TEKINTRO ("William Shatner's
TekWar ... Presents", the title) and INTRO. TEKWAR_LOGO=1 in the game's environment brings back the original order.
WindyCityJess, written with AI assistance, 2026-12-17. Idempotent. usage: patch_teklogos.py <jftekwar tree>"""
import os, sys
TAG = 'patch_teklogos.py'
p = os.path.join(sys.argv[1], 'src', 'tekgame.c')
s = open(p, encoding='latin1', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
if TAG in s:
    print('tekgame.c already'); sys.exit(0)
old = ('          i = smkplayseq("tvopen");\n'
       '          if (i < 1) i = smkplayseq("tekndie");\n'
       '          if (i < 1) i = smkplayseq("tekintro");\n'
       '          smkplayseq("intro");\n').replace('\n', nl)
new = ('          if( getenv("TEKWAR_LOGO") && atoi(getenv("TEKWAR_LOGO")) ) {\n'
       '               i = smkplayseq("tvopen");\n'
       '               if (i < 1) i = smkplayseq("tekndie");\n'
       '               if (i < 1) i = smkplayseq("tekintro");\n'
       '          }\n'
       '          else {   // the publisher\'s logo (TVOPEN) skipped: the title, then the Shatner intro (' + TAG + ')\n'
       '               // the first film right after the mode change came out wrong on the SS1 while the next was fine\n'
       '               // (Jess, 2026-12-17): ~1.5 s of black frames first, so the core and the sound have settled\n'
       '               int w;\n'
       '               for( w=0; w < 90; w++ ) {\n'
       '                    clearallviews(0);\n'
       '                    nextpage();\n'
       '                    handleevents();\n'
       '               }\n'
       '               keystatus[0x1]=keystatus[0x1c]=keystatus[0x39]=keystatus[0x9c]=0;   // no stale key skips a film\n'
       '               smkplayseq("tekintro");\n'
       '               keystatus[0x1]=keystatus[0x1c]=keystatus[0x39]=keystatus[0x9c]=0;\n'
       '          }\n'
       '          smkplayseq("intro");\n').replace('\n', nl)
assert s.count(old) == 1, s.count(old)
open(p, 'w', encoding='latin1', newline='').write(s.replace(old, new))
print('tekgame.c patched')
