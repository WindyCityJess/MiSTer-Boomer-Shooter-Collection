"""PowerSlave (NBlood's exhumed) on the MiSTer, a test switch: a file ex_test_level.txt in the game's data folder (HOME,
the launcher's DATADIR) holding a level number makes the game start that level at once, past the title and the menu, as
the command line's "-<level>" does (forcelevel). For checking Game Speed, View Bob and Screen Flashes on the SS1 from the
log (patch_nbloodspeed.py, patch_exhumedcomfort.py) without a person: the virtual pad's presses end on QUIT GAME in the
main menu. A file, not an environment variable: Danik's NBlood dispatcher starts pcexhumed with a fixed command line
and this set's launcher reads no env file. The test script writes the file and deletes it after. Nothing changes
without the file. Logged "mister: test level N (ex_test_level.txt)". WindyCityJess, written with AI assistance,
2026-12-17. Idempotent. usage: patch_extest.py <nblood tree>"""
import os, sys
TAG = 'patch_extest.py'
p = os.path.join(sys.argv[1], 'source', 'exhumed', 'src', 'exhumed.cpp')
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
if TAG in s:
    print('exhumed.cpp already'); sys.exit(0)
nl = '\r\n' if '\r\n' in s else '\n'
old = '    // loc_11811:\n    if (forcelevel > -1)\n'.replace('\n', nl)
assert s.count(old) == 1, s.count(old)
new = ('#ifdef MISTER_HYBRID\n'
       '    {   // test switch: ex_test_level.txt in the data folder starts that level (' + TAG + ')\n'
       '        const char *home = getenv("HOME");\n'
       '        char name[512];\n'
       '        snprintf(name, sizeof name, "%s/ex_test_level.txt", home ? home : ".");\n'
       '        FILE *f = fopen(name, "r");\n'
       '        int lv = -1;\n'
       '        if (f) { if (fscanf(f, "%d", &lv) != 1) lv = -1; fclose(f); }\n'
       '        if (lv > 0 && lv < 32) {\n'
       '            forcelevel = lv;\n'
       '            printf("mister: test level %d (ex_test_level.txt)\\n", lv);\n'
       '            fflush(stdout);\n'
       '        }\n'
       '    }\n'
       '#endif\n' + old.replace(nl, '\n')).replace('\n', nl)
s = s.replace(old, new)
open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
print('exhumed.cpp patched')
