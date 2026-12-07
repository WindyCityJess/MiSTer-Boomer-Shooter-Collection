"""Shadow Warrior on the MiSTer (Danik's jfSW_MiSTer; WindyCityJess, written with AI assistance, 2026-12-04; Jess:
every game's cheat codes in the OSD Cheat menu): the jfSW core's Shadow Warrior line, Full Map (status bit 49, the
SWMAP cheat), shown while the game sets menu-mask bit 3 (the core's "h3" line; core/jfSW.sv of the fork). The map
follows the line: on reveals the map (MapCheat), off hides it again. Runs after patch_swtriggerl.py from
build_sw.sh; idempotent. usage: patch_swcheatsextra.py <jfsw tree>"""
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

edit('src/mister_port.c', [
    ('int MiSTer_CheatTriggers(void)\n{\n    return MH_OSDTriggers();\n}\n',
     'int MiSTer_CheatTriggers(void)\n{\n    return MH_OSDTriggers();\n}\n\n'
     '// the core\'s Shadow Warrior line Full Map (bit 49; patch_swcheatsextra.py, 2026-12-04)\n'
     'int MiSTer_CheatFullMap(void)\n{\n    return MH_OSD_GAME_BITS(MH_OSDStatus(), 49, 1);\n}\n',
     'MiSTer_CheatFullMap(void)\n{'),
    ('    MH_SetMenuMask(lines > 200 ? 0 : 1);\n',
     '    MH_SetMenuMask((lines > 200 ? 0 : 1) | (1 << 3));   // bit 3: the core shows its Shadow Warrior cheat line (patch_swcheatsextra.py)\n',
     '(lines > 200 ? 0 : 1) | (1 << 3)'),
])
edit('src/mister_port.h', [
    ('int MiSTer_CheatTriggers(void);\n',
     'int MiSTer_CheatTriggers(void);\nint MiSTer_CheatFullMap(void);   // the core\'s Full Map line (patch_swcheatsextra.py)\n',
     'int MiSTer_CheatFullMap(void);'),
])
edit('src/cheats.c', [
    ('    if (triggers & MISTER_CHEAT_GIVEALL)\n        ItemCheat(pp, "");\n',
     '    {   // the core\'s Full Map line, as it stands (patch_swcheatsextra.py, 2026-12-04)\n'
     '        static int lastmap = -1;\n'
     '        int map = MiSTer_CheatFullMap();\n'
     '        if (map != lastmap)\n'
     '            {\n'
     '            if ((lastmap >= 0 || map) && ((automapping != 0) != (map != 0)))\n'
     '                MapCheat(pp, "");\n'
     '            lastmap = map;\n'
     '            }\n'
     '    }\n'
     '    if (triggers & MISTER_CHEAT_GIVEALL)\n        ItemCheat(pp, "");\n',
     "the core's Full Map line, as it stands"),
])
