"""EDuke32 on the MiSTer (Danik's eduke32; WindyCityJess, written with AI assistance, 2026-12-04; Jess: every game's
cheat codes in the OSD Cheat menu): the EDuke32 core's three new Cheats lines (core/EDuke32.sv of the fork):
Unlock Doors (bit 39, DNUNLOCK), Give Inventory (bit 40, DNITEMS) and Steroids (bit 41, DNHYPER). They are the
game's one-shot cheats, so a line runs its cheat once each time it goes On (Off does nothing); Ion Fury, NAM, WWII GI
and the Duke add-ons take the same engine cheats. Under MISTER_HYBRID in duke3d/src/mister_port.cpp (Danik's
UpdateCheats). Idempotent. usage: patch_cheatsextra.py <eduke32 tree>"""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'source', 'duke3d', 'src', 'mister_port.cpp')
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
n = 0

def edit(old, new, marker):
    global s, n
    old, new = old.replace('\n', nl), new.replace('\n', nl)
    if marker in s:
        return
    assert s.count(old) == 1, (old[:60], s.count(old))
    s = s.replace(old, new); n += 1

edit('#define TRIG_NEXTLEVEL  8\n',
     '#define TRIG_NEXTLEVEL  8\n'
     '// the one-shot lines (patch_cheatsextra.py, 2026-12-04): run once each time a line goes On\n'
     '#define OPT_UNLOCK     39\n#define OPT_ITEMS      40\n#define OPT_HYPER      41\n',
     '#define OPT_UNLOCK     39')
edit('    { OPT_NOMONSTERS, CHEAT_MONSTERS, 0 },\n};\n',
     '    { OPT_NOMONSTERS, CHEAT_MONSTERS, 0 },\n};\n'
     '// A line that runs a one-shot cheat each time it goes On (patch_cheatsextra.py)\n'
     'static CheatOption CheatPulses[] = {\n'
     '    { OPT_UNLOCK, CHEAT_UNLOCK, 0 },\n'
     '    { OPT_ITEMS, CHEAT_ITEMS, 0 },\n'
     '    { OPT_HYPER, CHEAT_HYPER, 0 },\n'
     '};\n',
     'static CheatOption CheatPulses[]')
edit('    if (!playing)\n        return;\n    if (triggers & TRIG_EVERYTHING)\n',
     '    if (!playing)\n        return;\n'
     '    for (auto &pulse : CheatPulses)   // the one-shot lines (patch_cheatsextra.py)\n'
     '    {\n'
     '        int const on = OSDOption(pulse.bit, 1);\n'
     '        if (on && !pulse.last && !G_CheatsRefused())\n'
     '            Cheat(pulse.cheat);\n'
     '        pulse.last = on;\n'
     '    }\n'
     '    if (triggers & TRIG_EVERYTHING)\n',
     'for (auto &pulse : CheatPulses)')
if n:
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
print('mister_port.cpp', 'patched' if n else 'already')
