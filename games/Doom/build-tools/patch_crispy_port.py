"""Crispy Doom on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-16): the changes to
src/mister/mister_port.{c,h} that were made by hand in the build tree and no script carried:
- Freedoom: Phase 1 and Phase 2 in the game list (freedoom1.wad, freedoom2.wad; 2026-12-08);
- Rumble: the core's own Rumble line (bit 27) dropped, the hybrid library's Rumble line (bits 109:107) scales
  every MH_Rumble() call instead (2026-12-02).
usage: patch_crispy_port.py <crispydoom tree>  (idempotent)"""
import os, sys

R = sys.argv[1]

EDITS = {
    'src/mister/mister_port.h': [
        ('''    MISTER_OSD_NO_RUMBLE = 27, // Rumble: On, Off
''', '''    // bit 27 was Rumble (On, Off) up to 2026-12-02: the library applies the
    // framework's Rumble line (bits 109:107) to every MH_Rumble() call
'''),
    ],
    'src/mister/mister_port.c': [
        ('''static const char *const PlutoniaFiles[] = { "PLUTONIA.WAD", NULL };
''', '''static const char *const PlutoniaFiles[] = { "PLUTONIA.WAD", NULL };
// Freedoom (BSD license, free to share): Crispy knows both IWADs (d_iwad.c)
// (WindyCityJess, 2026-12-08)
static const char *const Freedoom1Files[] = { "freedoom1.wad", NULL };
static const char *const Freedoom2Files[] = { "freedoom2.wad", NULL };
'''),
        ('''      "to %s/." },
    { "heretic", "Heretic", HereticFiles, NULL,
''', '''      "to %s/." },
    { "freedoom1", "Freedoom - Phase 1", Freedoom1Files, NULL,
      "Freedoom: Phase 1 was not found. Copy freedoom1.wad to %s/." },
    { "freedoom2", "Freedoom - Phase 2", Freedoom2Files, NULL,
      "Freedoom: Phase 2 was not found. Copy freedoom2.wad to %s/." },
    { "heretic", "Heretic", HereticFiles, NULL,
'''),
        ('''    { PROGRAM_DOOM, 0, MISTER_EXP_NONE, NULL },                   // plutonia
''', '''    { PROGRAM_DOOM, 0, MISTER_EXP_NONE, NULL },                   // plutonia
    { PROGRAM_DOOM, 0, MISTER_EXP_NONE, NULL },                   // freedoom1
    { PROGRAM_DOOM, 0, MISTER_EXP_NONE, NULL },                   // freedoom2
'''),
        ('''    "HERETIC1.WAD, STRIFE0.WAD) to %s/."
''', '''    "HERETIC1.WAD, STRIFE0.WAD), or Freedoom's freedoom1.wad or " \\
    "freedoom2.wad, to %s/."
'''),
        ('''// Rumble: a jolt for each motor, its strength fading out from `start` to
// `end`; RumbleUpdate()''', '''// Rumble: a jolt for each motor, its strength fading out from `start` to
// `end`. The OSD's Rumble line (the strength, Off) is the hybrid library's:
// MH_Rumble() scales every call by it (2026-12-02).
// Fading: from `start` to
// `end`; RumbleUpdate()'''),
        ('''    if (!MH_IsOpen() || MiSTer_Option(MISTER_OSD_NO_RUMBLE) || ms <= 0)
''', '''    if (!MH_IsOpen() || ms <= 0)
'''),
        ('''    if (MiSTer_Option(MISTER_OSD_NO_RUMBLE))
        Jolts[0].end = Jolts[1].end = 0;
''', ''),
    ],
}

for rel, edits in EDITS.items():
    p = os.path.join(R, rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    done = 0
    for old, new in edits:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        if new and new in s:
            pass   # in already (checked first: some new texts contain their old text)
        elif old in s:
            assert s.count(old) == 1, (rel, old[:60])
            s = s.replace(old, new)
            done += 1
        elif not new:
            pass   # a pure deletion: gone already
        else:
            sys.exit('%s: neither the old nor the new text of an edit is there: %r' % (rel, old[:80]))
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print('%s: %s' % (rel, 'patched (%d)' % done if done else 'already'))
