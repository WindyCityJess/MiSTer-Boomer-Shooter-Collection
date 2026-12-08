"""Crispy Doom on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-04; Jess: "Crispydoom allows jump
but there is no button mapped to it"): L3 (a click of the left stick, SDL button 30) is the jump button in Doom,
for the Crispness option Allow Jumping. Hexen and Strife keep jumping on Prev Weapon (mister_dpad_actions),
Heretic has no jump. L3 held together with Start is the quick save combo (patch_quicksave_pad.py), not a jump.
Idempotent. usage: patch_doomjump.py <crispydoom tree>"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read(); n = 0
    # i_joystick.c with the house layout (patch_doompad_house.py, 2026-12-08), which goes on after this patch and
    # rewrote its lines: this patch is in
    if rel.endswith('i_joystick.c') and 'house layout of the ports' in s:
        print(rel, 'already (the house layout)'); return
    nl = '\r\n' if '\r\n' in s else '\n'
    for old, new in pairs:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        # the mark of an applied edit: the first line of the new text that is not in the old one and is not a bare
        # directive or brace ("#ifdef MISTER_HYBRID" or "{" are everywhere: such a mark skipped the edit, 2026-12-04)
        marker = next((l for l in new.splitlines() if l.strip() and l not in old and not l.strip().startswith('#')
                       and l.strip().strip('{}();') != ''), None)
        if new in s or (marker and marker in s):
            continue
        assert s.count(old) == 1, (rel, old[:60], s.count(old))
        s = s.replace(old, new); n += 1
    if n:
        open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched' if n else 'already')

edit('src/mister/mister_port.h', [
    ('    MISTER_JOY_L2,\n', '    MISTER_JOY_L2,\n    // L3 (a click of the left stick) as a button of its own: the jump in Doom (WindyCityJess, 2026-12-04)\n    MISTER_JOY_L3,\n'),
])
edit('src/i_joystick.c', [
    ('    joybjump = -1;\n    // Heretic, Hexen, Strife: the d-pad for the inventory, flying up (Run\n',
     '    joybjump = MISTER_JOY_L3;   // Doom: L3 jumps when Crispy\'s Allow Jumping is on (WindyCityJess, 2026-12-04)\n    // Heretic, Hexen, Strife: the d-pad for the inventory, flying up (Run\n'),
    ('        startWas = start; l3Was = l3; r3Was = r3;\n',
     '        startWas = start; l3Was = l3; r3Was = r3;\n        // L3 on its own is a button of the game (the jump in Doom), not with Start (WindyCityJess, 2026-12-04)\n        if (l3 && !start) buttons |= 1u << MISTER_JOY_L3;\n'),
])
