"""Dark Forces (The Force Engine) on the MiSTer: the OSD lines of the collection's standard (Jess, 2026-12-14):
Rumble 100/125/150/200%, Off, 25/50/75% at status bits 109:107 (was On / Strong / Off at 46:45; the game scales its
rumble by the percentage), R. Stick Sensitivity at 27:25 (was Look Sensitivity 100..300, 50, 75; now the full list
100,125,150,200,300,25,50,75) and L. Stick Sensitivity at 49:47 (new; the left stick's ctrlSensitivity[0]).
The core's lines: tfe_core_lines.patch. Idempotent. usage: patch_tfe_osdlines.py <TheForceEngine dir>"""
import os, sys
root = os.path.join(sys.argv[1], 'TFE_MiSTer')

def rep(rel, a, b, done=None):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', newline='').read(); nl = '\r\n' if '\r\n' in s else '\n'
    a, b = a.replace('\n', nl), b.replace('\n', nl)
    if b in s or (done and done in s):   # done: a later step's text, which replaced this step's (2026-12-15)
        print(rel, 'already'); return
    assert s.count(a) == 1, (rel, a[:60])
    open(p, 'w', encoding='utf-8', newline='').write(s.replace(a, b)); print(rel, 'patched')

rep('misterOsd.cpp', '\tstatic const f32 c_lookSensitivity[8] = { 1.0f, 1.25f, 1.5f, 2.0f, 3.0f, 0.5f, 0.75f, 1.0f };\n',
    '\t// L. / R. Stick Sensitivity, the collection\'s list (2026-12-14): 100,125,150,200,300,25,50,75 %\n'
    '\tstatic const f32 c_lookSensitivity[8] = { 1.0f, 1.25f, 1.5f, 2.0f, 3.0f, 0.25f, 0.5f, 0.75f };\n')
rep('misterOsd.cpp', '\t\tconfig->ctrlSensitivity[1] = c_lookSensitivity[bits(status, 25, 3)];\n',
    '\t\tconfig->ctrlSensitivity[0] = c_lookSensitivity[bits(status, 47, 3)];\t// L. Stick Sensitivity (bits 49:47)\n'
    '\t\tconfig->ctrlSensitivity[1] = c_lookSensitivity[bits(status, 25, 3)];\t// R. Stick Sensitivity (bits 27:25)\n')
rep('misterRumble.cpp', '\t\tstatic const s32 c_scale[4] = { 1, 2, 0, 0 };\n\t\treturn active() ? c_scale[(MH_OSDStatus() >> 45) & 3] : 0;\n',
    '\t\t// the OSD\'s Rumble line, bits 109:107 (2026-12-14): a percentage, 0 off\n'
    '\t\tstatic const s32 c_percent[8] = { 100, 125, 150, 200, 0, 25, 50, 75 };\n'
    '\t\treturn active() ? c_percent[(MH_OSDStatusHigh() >> (107 - 64)) & 7] : 0;\n',
    done='Off only: the library scales MH_Rumble()')
rep('misterRumble.cpp', '\t\t\tconst s32 level = levels[m] * scale > 255 ? 255 : levels[m] * scale;\n',
    '\t\t\tconst s32 level = levels[m] * scale / 100 > 255 ? 255 : levels[m] * scale / 100;\n')
# The build links the collection's hybrid library (the EDuke32 SDL prefix), whose MH_Rumble() already scales by the
# same line (MH_RumbleStrength): the game keeps only Off (0) and otherwise its own 100 %, so not twice.
rep('misterRumble.cpp', '\t\treturn active() ? c_percent[(MH_OSDStatusHigh() >> (107 - 64)) & 7] : 0;\n',
    '\t\t// Off only: the library scales MH_Rumble() by the line itself (MH_RumbleStrength), so not twice here\n'
    '\t\treturn active() && c_percent[(MH_OSDStatusHigh() >> (107 - 64)) & 7] ? 100 : 0;\n')
