"""Shadow Warrior on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-03): Start + L3 is the quick save
(F6: the save menu the first time, then the slot last used), Start + R3 the quick load (F9); the engine layer sets
misterquicksave (Witchaven/build-tools/patch_padquicksave.py on jfsw/jfbuild). Under MISTER_HYBRID. Idempotent.
usage: patch_swquicksave.py <jfsw tree>"""
import os, sys
p = os.path.join(sys.argv[1], 'src/game.c')
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read(); n = 0
nl = '\r\n' if '\r\n' in s else '\n'

def edit(old, new):
    global s, n
    old, new = old.replace('\n', nl), new.replace('\n', nl)
    if new in s:
        return
    assert s.count(old) == 1, (old[:60], s.count(old))
    s = s.replace(old, new); n += 1

edit('''        // F6 option menu
        if (KEY_PRESSED(KEYSC_F6))
            {
            extern BOOL QuickSaveMode;
            KEY_PRESSED(KEYSC_F6) = 0;
''', '''#ifdef MISTER_HYBRID
        // Start + L3 is the quick save (F6), Start + R3 the quick load (F9): patch_padquicksave.py sets
        // misterquicksave in the engine layer (WindyCityJess, 2026-12-03)
        { extern int misterquicksave;
          if (misterquicksave == 1) KEY_PRESSED(KEYSC_F6) = 1;
          else if (misterquicksave == 2) KEY_PRESSED(KEYSC_F9) = 1;
          misterquicksave = 0; }
#endif
        // F6 option menu
        if (KEY_PRESSED(KEYSC_F6))
            {
            extern BOOL QuickSaveMode;
            KEY_PRESSED(KEYSC_F6) = 0;
''')
if n:
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
print('game.c', 'patched' if n else 'already')
