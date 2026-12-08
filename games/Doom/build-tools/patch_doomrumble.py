"""Crispy Doom on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-08; Jess: "Doom rumbles but it
needs to be increased"): stronger and longer jolts for shots, hits and hard landings in all four programs (Doom,
Heretic, Hexen, Strife share mister_port.c). The OSD's Rumble line (100%..200%, the library's scaling) still
applies on top; levels stop at 255.
  shot weight 1 (fist, pistol, chaingun, plasma, chainsaw)  0/90 70ms     -> 120/180 100ms
  shot weight 2 (shotgun)                                    110/150 140ms -> 200/230 180ms
  shot weight 3 (rocket, super shotgun)                      180/160 200ms -> 255/240 260ms
  shot weight 4 (BFG going off)                              255/220 400ms -> 255/255 550ms
  hit of n points    40+6n / 80+4n, 120+5n ms -> 90+8n / 140+6n, 160+6n ms (600 -> 750 ms from 96 points)
  hard landing       60+12(s-8) / 60           -> 110+14(s-8) / 110, a little longer
Idempotent. usage: patch_doomrumble.py <crispydoom tree>"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read(); n = 0
    nl = '\r\n' if '\r\n' in s else '\n'
    for old, new in pairs:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        if new in s:
            continue
        assert s.count(old) == 1, (rel, old[:60], s.count(old))
        s = s.replace(old, new); n += 1
    if n:
        open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched %d' % n if n else 'already')

edit('src/mister/mister_port.c', [
    ('        MiSTer_Rumble(40 + damage * 6, 80 + damage * 4,\n'
     '                      damage < 96 ? 120 + damage * 5 : 600);\n',
     '        // stronger (Jess, 2026-12-08, patch_doomrumble.py)\n'
     '        MiSTer_Rumble(90 + damage * 8, 140 + damage * 6,\n'
     '                      damage < 96 ? 160 + damage * 6 : 750);\n'),
    ('    case 1: MiSTer_Rumble(0, 90, 70); break;\n'
     '    case 2: MiSTer_Rumble(110, 150, 140); break;\n'
     '    case 3: MiSTer_Rumble(180, 160, 200); break;\n'
     '    case 4: MiSTer_Rumble(255, 220, 400); break;\n',
     '    // stronger (Jess, 2026-12-08, patch_doomrumble.py)\n'
     '    case 1: MiSTer_Rumble(120, 180, 100); break;\n'
     '    case 2: MiSTer_Rumble(200, 230, 180); break;\n'
     '    case 3: MiSTer_Rumble(255, 240, 260); break;\n'
     '    case 4: MiSTer_Rumble(255, 255, 550); break;\n'),
    ('        MiSTer_Rumble(60 + (speed - 8) * 12, 60,\n'
     '                      speed < 40 ? 100 + (speed - 8) * 6 : 300);\n',
     '        // stronger (Jess, 2026-12-08, patch_doomrumble.py)\n'
     '        MiSTer_Rumble(110 + (speed - 8) * 14, 110,\n'
     '                      speed < 40 ? 140 + (speed - 8) * 7 : 380);\n'),
])
