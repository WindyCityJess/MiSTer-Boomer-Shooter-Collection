"""EDuke32 and NBlood on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-03; Jess: "Add Key Combination
of Start+L3 to Quick Save (flash banner at top of screen) and Start+R3 to Quick Load"). The shared build layer
(source/build: sdlayer.cpp's controller bits) sets misterQuickSave to 1 when L3 is clicked while Start (the
core's Menu button) is held, to 2 for R3; Start alone reaches the game on its release, and not at all after a
combo, so the menu does not open first. Each game's MiSTer_UpdateOptions() takes it: Duke Nukem 3D and its
mods, Ion Fury and Redneck Rampage through g_doQuickSave (the engine's quick save / quick load, "Game saved"
quote), Blood through gDoQuickSave; PowerSlave has no quick save (the value is dropped). Idempotent.
usage: patch_quicksave_pad.py <eduke32 or nblood tree>"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs, must=True):
    p = os.path.join(root, rel)
    if not os.path.exists(p):
        if must:
            raise SystemExit('missing ' + p)
        return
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
    print(rel, 'patched' if n else 'already')

edit('source/build/include/mister.h', [
    ('extern int misterStickDpad;\n',
     'extern int misterStickDpad;\n'
     '// Start + L3 clicked: 1 (the quick save), Start + R3: 2 (the quick load); the game takes it and clears it\n'
     'extern int misterQuickSave;\n'),
])
edit('source/build/src/sdlayer.cpp', [
    ('int misterStickDpad = 1;\n',
     'int misterStickDpad = 1;\n'
     'int misterQuickSave = 0;   // Start + L3 = 1, Start + R3 = 2 (patch_quicksave_pad.py)\n'),
    ('''    if (button(MISTER_J1_MENU))       bits |= 1 << MISTER_CB_MENU;
    if (button(MISTER_JOY_L3))        bits |= 1 << MISTER_CB_L3;
    if (button(MISTER_JOY_R3))        bits |= 1 << MISTER_CB_R3;
''', '''    // Start + L3 is the quick save, Start + R3 the quick load (misterQuickSave, taken by the game's
    // MiSTer_UpdateOptions); Start alone reaches the game on its release, so the menu does not open first
    // (WindyCityJess, 2026-12-03)
    {
        static int menuWas, combo, pulse, l3Was, r3Was;
        int const menu = button(MISTER_J1_MENU), l3 = button(MISTER_JOY_L3), r3 = button(MISTER_JOY_R3);

        if (menu)
        {
            if (l3 && !l3Was) { misterQuickSave = 1; combo = 1; }
            if (r3 && !r3Was) { misterQuickSave = 2; combo = 1; }
        }
        else
        {
            if (menuWas && !combo) pulse = 2;
            combo = 0;
            if (l3) bits |= 1 << MISTER_CB_L3;
            if (r3) bits |= 1 << MISTER_CB_R3;
        }
        if (pulse) { bits |= 1 << MISTER_CB_MENU; pulse--; }
        menuWas = menu; l3Was = l3; r3Was = r3;
    }
'''),
])

DUKE_TAKE = '''void MiSTer_UpdateOptions(void)
{
    // Start + L3 / Start + R3 (sdlayer.cpp): the quick save and the quick load, in play
    if (misterQuickSave)
    {
        int const gm = g_player[myconnectindex].ps->gm;
        if ((gm & MODE_GAME) && !(gm & MODE_MENU))
            g_doQuickSave = misterQuickSave;
        misterQuickSave = 0;
    }
'''
for rel in ('source/duke3d/src/mister_port.cpp', 'source/rr/src/mister_port.cpp'):
    edit(rel, [('void MiSTer_UpdateOptions(void)\n{\n', DUKE_TAKE)], must=False)
edit('source/blood/src/mister_port.cpp', [
    ('void MiSTer_UpdateOptions(void)\n{\n', '''void MiSTer_UpdateOptions(void)
{
    // Start + L3 / Start + R3 (sdlayer.cpp): the quick save and the quick load, in play
    if (misterQuickSave)
    {
        if (gGameStarted && !gDemo.at1 && gInputMode == INPUT_MODE_0 && gMe && gMe->pXSprite && gMe->pXSprite->health > 0)
            gDoQuickSave = misterQuickSave;
        misterQuickSave = 0;
    }
'''),
], must=False)
edit('source/exhumed/src/mister_port.cpp', [
    ('void MiSTer_UpdateOptions(void)\n{\n', '''void MiSTer_UpdateOptions(void)
{
    misterQuickSave = 0; // PowerSlave has no quick save: Start + L3 / R3 do nothing here
'''),
], must=False)
