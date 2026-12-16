"""Blood and Redneck Rampage (NBlood) on the MiSTer: the company logos at start are skipped, the game's own title and
story stay (QOL.txt "Auto skip all game Manufacturer, Developer or Publisher startup animations, keep all game story
start up animations", Jess, 2026-12-16).
Blood: credLogosDos leaves out LOGO.SMK (Monolith) and GTI.SMK (GT Interactive), and their still-picture stand-ins;
the title picture with its thunder stays. Redneck Rampage: xatlogo.anm (Xatrix) is left out; rr_intro.anm (the story)
and redneck.anm (the game's title) stay. NBLOOD_LOGO=1 in the game's environment brings the logos back.
WindyCityJess, written with AI assistance, 2026-12-16. Idempotent. usage: patch_nbloodlogos.py <nblood tree>"""
import os, sys
TAG = 'patch_nbloodlogos.py'
SRC = os.path.join(sys.argv[1], 'source')

def patch(rel, edits):
    p = os.path.join(SRC, rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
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
        open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched' if n else 'already')

patch('blood/src/credits.cpp', [
    ('    char bShift = keystatus[sc_LeftShift] | keystatus[sc_RightShift];\n    if (bShift)\n        return;\n',
     '    char bShift = keystatus[sc_LeftShift] | keystatus[sc_RightShift];\n    if (bShift)\n        return;\n'
     '#ifdef MISTER_HYBRID\n'
     '    {   // the company logos skipped, the title kept; NBLOOD_LOGO=1 brings them back (' + TAG + ')\n'
     '        char const *e = getenv("NBLOOD_LOGO");\n'
     '        if (!(e && atoi(e)))\n'
     '            goto misterTitle;\n'
     '    }\n'
     '#endif\n',
     'goto misterTitle;'),
    ('    credReset();\n\n    videoClearScreen(gMenuColor);\n',
     '    credReset();\n\n#ifdef MISTER_HYBRID\nmisterTitle:\n#endif\n    videoClearScreen(gMenuColor);\n',
     'misterTitle:\n')])

patch('rr/src/screens.cpp', [
    ('        if (!I_CheckAllInput() && g_noLogoAnim == 0)\n        {\n            Net_GetPackets();\n            Anim_Play("xatlogo.anm");\n',
     '#ifdef MISTER_HYBRID\n'
     '        char const *misterLogo = getenv("NBLOOD_LOGO");   // Xatrix\'s logo skipped unless NBLOOD_LOGO=1 (' + TAG + ')\n'
     '        if (!I_CheckAllInput() && g_noLogoAnim == 0 && misterLogo && atoi(misterLogo))\n'
     '#else\n'
     '        if (!I_CheckAllInput() && g_noLogoAnim == 0)\n'
     '#endif\n'
     '        {\n            Net_GetPackets();\n            Anim_Play("xatlogo.anm");\n',
     'Xatrix\'s logo skipped')])
