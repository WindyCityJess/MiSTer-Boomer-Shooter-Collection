"""patch_c8msgtext.py <jfcorr8 tree>: Corridor 8's message lines (the weapon's name at a change, the mission lines) were
hard to read: the text's colour cycles through sixteen shades of the message colour, down to a dark blue, straight on
the picture. Now each line has a black copy one pixel right and down under it (a shadow), and the colour cycles
through the eight brighter shades only. In EFF_showMessages (corr7eff.c before patch_c8rename.py); idempotent.
Seen on the SS1 2026-12-17 ("M-12 PUMP BLASTER" in dark blue over the floor above the status bar).
WindyCityJess, 2026-12-17, developed with the assistance of AI."""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'src', 'corr7eff.c')
if not os.path.exists(p):
    p = os.path.join(root, 'src', 'corr8eff.c')
s = open(p, encoding='utf-8', errors='replace', newline='').read()
if 'a shadow under the line' in s:
    print('messages already'); sys.exit(0)
old = '''                    printext256(windowx1,windowy2-((j+1)<<3),
                                PMSGCOLOR-(cycle&15)-i,
                                -1,msg->buf,0);
'''
crlf = '\r\n' in s
if crlf:
    old = old.replace('\n', '\r\n')
assert s.count(old) == 1, s.count(old)
new = '''                    // a shadow under the line, and the brighter half of the colour's shades (patch_c8msgtext.py)
                    printext256(windowx1+1,windowy2-((j+1)<<3)+1,
                                0,
                                -1,msg->buf,0);
                    printext256(windowx1,windowy2-((j+1)<<3),
                                PMSGCOLOR-(cycle&7)-(i < 4 ? i : 4),
                                -1,msg->buf,0);
'''
if crlf:
    new = new.replace('\n', '\r\n')
s = s.replace(old, new)
open(p, 'w', encoding='utf-8', newline='').write(s)
print('messages ok')
