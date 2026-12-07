"""The jfbuild ports on the MiSTer: Shadow Warrior, TekWar, Witchaven, Witchaven II, Corridor 8, Fate, Rock'n Shaolin,
Skilander (WindyCityJess, written with AI assistance, 2026-12-04; Jess's goal: every game function on the pad, the
same way in every game): the left trigger (L2, axis 4) becomes a pad bit of its own, MISTERJOY_TRIGGERL (bit 10 of
joyb, free between the eight actions and the d-pad), so a game can give it a function. Two ways, the game's choice:
the engine presses a key for it (misterjoytriggerlkey, a Build scan code the game sets, as misterjoydpadstrafekey:
TekWar's crouch, Shadow Warrior's Previous Weapon), or the game reads joyb's bit 10 itself (the Witchavens' and
Corridor 8's next-weapon cycle). Every edit stands on its own (Danik's jfsw engine has no pad-keys block).
Idempotent. usage: patch_padtriggerl.py <tree with jfbuild/>"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read(); n = 0
    nl = '\r\n' if '\r\n' in s else '\n'
    for old, new, marker in pairs:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        if marker in s:
            continue
        assert s.count(old) == 1, (rel, old[:60], s.count(old))
        s = s.replace(old, new); n += 1
    if n:
        open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched' if n else 'already')

edit('jfbuild/include/sdlayer.h', [
    ('\tMISTERJOY_NUMACTIONS = 8,\n',
     '\tMISTERJOY_NUMACTIONS = 8,\n'
     '\tMISTERJOY_TRIGGERL = 10,   // the left trigger (L2, axis 4) as a bit of its own (patch_padtriggerl.py, 2026-12-04)\n',
     'MISTERJOY_TRIGGERL = 10'),
])
JOYB = '\tjoyb = b;\n'
edit('jfbuild/src/sdlayer2.c', [
    # above the pad's variables (patch_padquicksave.py's block follows that line and must stay whole)
    ('static int misterjoybuttons = 0, misterjoyhat = 0, misterjoystickdpad = 1;\n',
     'int misterjoytriggerlkey = 0;   // L2 as a key: the Build scan code a game sets (0 = none; patch_padtriggerl.py)\n'
     'static int misterjoybuttons = 0, misterjoyhat = 0, misterjoystickdpad = 1;\n',
     'int misterjoytriggerlkey = 0;'),
    (JOYB,
     '\t// L2 (axis 4) as a pad bit of its own (MISTERJOY_TRIGGERL; WindyCityJess, 2026-12-04)\n'
     '\tif (joyaxis[4] > 8192) b |= 1 << MISTERJOY_TRIGGERL;\n' + JOYB,
     'as a pad bit of its own (MISTERJOY_TRIGGERL'),
    (JOYB,
     '\t// L2 as the game\'s key (misterjoytriggerlkey, a scan code the game sets; patch_padtriggerl.py)\n'
     '\t{\n'
     '\t\tstatic int l2keyWas = 0;\n'
     '\t\tint l2key = joyaxis[4] > 8192;\n'
     '\t\tif (misterjoytriggerlkey && l2key != l2keyWas) keystatus[misterjoytriggerlkey & 0xff] = l2key;\n'
     '\t\tl2keyWas = l2key;\n'
     '\t}\n' + JOYB,
     "L2 as the game's key (misterjoytriggerlkey"),
])
