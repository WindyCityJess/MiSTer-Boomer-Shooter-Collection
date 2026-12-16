"""ECWolf (Wolfenstein 3D, Spear of Destiny, Dune II's ECWolf set) on the MiSTer: Options > Display Options "Screen
Flashes" On/Off under View Bob (QOL.txt "Motion-comfort toggles", one of Jess's priority items, 2026-12-16). Off, the
full-screen red of a hit and the gold of a pickup are left out: UpdatePaletteShifts drops its damage and bonus counts
before it blends. Saved in ecwolf.cfg as MiSTerFlashes (1 = on, the game as it was). Runs after patch_ecdisplay.py
(its View Bob line). WindyCityJess, written with AI assistance, 2026-12-16. Idempotent. usage: patch_ecflashes.py <tree>"""
import os, sys
TAG = 'patch_ecflashes.py'
SRC = os.path.join(sys.argv[1], 'src')

def patch(rel, edits):
    p = os.path.join(SRC, rel)
    s = open(p, encoding='utf-8', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    n = 0
    for old, new, done in edits:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        if done in s:
            continue
        assert s.count(old) == 1, (rel, old[:60], s.count(old))
        s = s.replace(old, new)
        n += 1
    if n:
        open(p, 'w', encoding='utf-8', newline='').write(s)
    print(rel, 'patched' if n else 'already')

patch('c_cvars.cpp', [
    ('fixed movebob = FRACUNIT;\n',
     'fixed movebob = FRACUNIT;\nbool misterFlashes = true;   // Options > Display Options > Screen Flashes (' + TAG + ')\n',
     'bool misterFlashes = true;'),
    ('\tconfig.CreateSetting("MoveBob", FRACUNIT);\n',
     '\tconfig.CreateSetting("MoveBob", FRACUNIT);\n\tconfig.CreateSetting("MiSTerFlashes", 1);\n',
     'CreateSetting("MiSTerFlashes"'),
    ('\tmovebob = config.GetSetting("MoveBob")->GetInteger();\n',
     '\tmovebob = config.GetSetting("MoveBob")->GetInteger();\n'
     '\tmisterFlashes = config.GetSetting("MiSTerFlashes")->GetInteger() != 0;\n',
     'misterFlashes = config.GetSetting("MiSTerFlashes")'),
    ('\tconfig.GetSetting("MoveBob")->SetValue(movebob);\n',
     '\tconfig.GetSetting("MoveBob")->SetValue(movebob);\n'
     '\tconfig.GetSetting("MiSTerFlashes")->SetValue(misterFlashes ? 1 : 0);\n',
     'GetSetting("MiSTerFlashes")->SetValue')])

patch('wl_play.cpp', [
    ('void UpdatePaletteShifts (void)\n{\n\tint red, white;\n',
     'void UpdatePaletteShifts (void)\n{\n\tint red, white;\n'
     '\textern bool misterFlashes;   // Screen Flashes off: no red / gold blend (' + TAG + ')\n'
     '\tif (!misterFlashes)\n\t\tbonuscount = damagecount = 0;\n',
     'if (!misterFlashes)')])

patch('wl_menu.cpp', [
    ('\t\tdisplayMenu.addItem(new BooleanMenuItem("View Bob", misterBob, SetMisterBob));\n',
     '\t\tdisplayMenu.addItem(new BooleanMenuItem("View Bob", misterBob, SetMisterBob));\n'
     '\t\textern bool misterFlashes;   // ' + TAG + '\n'
     '\t\tdisplayMenu.addItem(new BooleanMenuItem("Screen Flashes", misterFlashes));\n',
     '"Screen Flashes"')])
