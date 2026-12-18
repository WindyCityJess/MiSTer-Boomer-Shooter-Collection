"""patch_c8center.py <jfcorr8 tree>: QOL.txt C4 for Corridor 8: a center-view button on the pad. R3 clicked is the
aim down the barrel as before (patch_padads.py); R3 held for a third of a second presses the game's own LOOK CENTER
key for as long as it stays held, and puts the aim back as it was before the press. The log says
"c8: view centered (R3 held)". In c8_padkeys (c8port.c), after patch_c8runtoggle.py; idempotent.
WindyCityJess, 2026-12-17, developed with the assistance of AI."""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'src', 'c8port.c')
s = open(p, encoding='utf-8', newline='').read()
if 'view centered (R3 held)' in s:
    print('c8port.c already'); sys.exit(0)
a = '#endif\n    lastb = b;\n'
assert s.count(a) == 1, s.count(a)
new = '''#endif
    // R3 held a third of a second: the game's LOOK CENTER key (QOL.txt center view, patch_c8center.py 2026-12-17);
    // the click's aim down the barrel is put back as it was
#ifdef MISTER_HYBRID
    {
        extern int MH_ReadStickButtons(int *l3, int *r3);
        extern int misterads;
        static int prev_r3, centering, since;
        int l3 = 0, r3 = 0;
        MH_ReadStickButtons(&l3, &r3);
        if (r3 && !prev_r3) since = (int)totalclock;
        if (r3 && !centering && (int)totalclock - since >= 40) {
            centering = 1;
            misterads ^= 1;
            buildprintf("c8: view centered (R3 held)\\n");
        }
        if (!r3 && centering) { centering = 0; keystatus[(unsigned char)keys[KEYCNTR]] = 0; }
        if (centering) keystatus[(unsigned char)keys[KEYCNTR]] = 1;
        prev_r3 = r3;
    }
#endif
    lastb = b;
'''
s = s.replace(a, new)
open(p, 'w', encoding='utf-8', newline='').write(s)
print('c8port.c ok')
