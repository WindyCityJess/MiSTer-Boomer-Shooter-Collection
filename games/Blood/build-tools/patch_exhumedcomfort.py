"""PowerSlave (NBlood's exhumed) on the MiSTer: the NBloodD core's OSD lines "View Bob" (bit 53) and "Screen Flashes"
(bit 54), shown for PowerSlave alone (QOL.txt "Motion-comfort toggles", one of Jess's priority items, 2026-12-16;
PowerSlave's own menu has no options page for them). View Bob Off: no camera bob (view.cpp zbob) and no weapon bob
(gun.cpp). Screen Flashes Off: TintPalette does nothing: the pickup, hit and Ramses tints. On is 0 for both (the
game as it was). The core's lines: games/Blood/build-tools/nblood_core_comfort.patch. WindyCityJess, written with AI
assistance, 2026-12-16. Idempotent. usage: patch_exhumedcomfort.py <nblood tree>"""
import os, sys
TAG = 'patch_exhumedcomfort.py'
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

patch('build/include/mister.h', [(
    '    MISTER_OPT_SKILL         = 50,',
    '    MISTER_OPT_EX_NOBOB      = 53, // PowerSlave: View Bob Off (' + TAG + ')\n'
    '    MISTER_OPT_EX_NOFLASH    = 54, // PowerSlave: Screen Flashes Off\n'
    '    MISTER_OPT_SKILL         = 50,',
    'MISTER_OPT_EX_NOBOB')])

patch('exhumed/src/mister_port.cpp', [(
    'void MiSTer_Playing(void)\n{\n',
    '// the OSD comfort lines (' + TAG + ')\n'
    'int MiSTer_NoBob(void) { return MH_IsOpen() && misterOption(MISTER_OPT_EX_NOBOB, 1); }\n'
    'int MiSTer_NoFlash(void) { return MH_IsOpen() && misterOption(MISTER_OPT_EX_NOFLASH, 1); }\n\n'
    'void MiSTer_Playing(void)\n{\n',
    'int MiSTer_NoBob(void)')])

# both lines in the launcher's log when play starts and whenever one changes, as Game Speed is logged
# ("mister: view bob off, screen flashes on"; Jess, 2026-12-17: proof on the SS1 without a camera)
patch('exhumed/src/mister_port.cpp', [(
    'void MiSTer_Playing(void)\n{\n    PlayingTime = (int)totalclock;\n',
    'void MiSTer_Playing(void)\n{\n    PlayingTime = (int)totalclock;\n'
    '    {   // the comfort lines in the log (' + TAG + ')\n'
    '        static int lastComfort = -1;\n'
    '        int comfort = MiSTer_NoBob() | (MiSTer_NoFlash() << 1);\n'
    '        if (comfort != lastComfort) {\n'
    '            printf("mister: view bob %s, screen flashes %s\\n", (comfort & 1) ? "off" : "on", (comfort & 2) ? "off" : "on");\n'
    '            fflush(stdout);\n'
    '            lastComfort = comfort;\n'
    '        }\n'
    '    }\n',
    'the comfort lines in the log')])

# the menu's pad keys while the title demo plays: the demo counts as playing (PlayingSeen), so A / B and the d-pad
# were held back over it, and a menu opened over the demo missed presses (SS1 tests, 2026-12-16)
patch('exhumed/src/mister_port.cpp', [(
    '        if (!((buttons ^ last) & bit) || (k.menu && PlayingSeen))\n',
    '        if (!((buttons ^ last) & bit) || (k.menu && PlayingSeen && !bPlayback))   // not in the demo (' + TAG + ')\n',
    '(k.menu && PlayingSeen && !bPlayback)')])

patch('exhumed/src/mister_port.h', [(
    'void MiSTer_Playing(void);\n',
    'void MiSTer_Playing(void);\nint MiSTer_NoBob(void), MiSTer_NoFlash(void);   // ' + TAG + '\n',
    'int MiSTer_NoBob(void)')])

patch('exhumed/src/view.cpp', [(
    '    zbob = Sin(2 * bobangle) >> 3;\n',
    '#ifdef MISTER_HYBRID\n    zbob = MiSTer_NoBob() ? 0 : Sin(2 * bobangle) >> 3;   // OSD View Bob (' + TAG + ')\n#else\n'
    '    zbob = Sin(2 * bobangle) >> 3;\n#endif\n',
    'MiSTer_NoBob() ? 0 : Sin(2 * bobangle)')])

patch('exhumed/src/gun.cpp', [(
    '    int nVal = totalvel[nLocalPlayer] >> 1;\n',
    '#ifdef MISTER_HYBRID\n    extern int MiSTer_NoBob(void);\n    int nVal = MiSTer_NoBob() ? 0 : totalvel[nLocalPlayer] >> 1;   // OSD View Bob (' + TAG + ')\n#else\n'
    '    int nVal = totalvel[nLocalPlayer] >> 1;\n#endif\n',
    'MiSTer_NoBob() ? 0 : totalvel')])

patch('exhumed/src/light.cpp', [(
    'void TintPalette(int r, int g, int b)\n{\n',
    'void TintPalette(int r, int g, int b)\n{\n'
    '#ifdef MISTER_HYBRID\n    extern int MiSTer_NoFlash(void);\n    if (MiSTer_NoFlash())   // OSD Screen Flashes Off (' + TAG + ')\n        return;\n#endif\n',
    'if (MiSTer_NoFlash())')])
