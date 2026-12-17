"""patch_c8runtoggle.py <tree>: QOL.txt "Toggle/hold, auto-run (L3)" for Corridor 8: L3 (the left stick's click)
switches running on and off. While it is on the run key is held for the game, and L, the run button, walks
instead. The game's log says "c8: run on (L3)" / "c8: run off (L3)". In c8_padkeys (c8port.c), after
patch_c8triggerl.py; idempotent. WindyCityJess, 2026-12-17, developed with the assistance of AI."""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'src', 'c8port.c')
s = open(p, encoding='utf-8', newline='').read()
if 'run on / off (L3)' in s:
    print('c8port.c already'); sys.exit(0)
a = '    lastb = b;\n'
assert s.count(a) == 1, s.count(a)
new = '''    // L3: run on / off (L3) (QOL.txt toggle run, patch_c8runtoggle.py 2026-12-17): while on, the run key is down
    // for the game unless L is held, which then walks
#ifdef MISTER_HYBRID
    {
        extern int MH_ReadStickButtons(int *l3, int *r3);
        static int prev_l3, run_on;
        int l3 = 0, r3 = 0;
        MH_ReadStickButtons(&l3, &r3);
        if (l3 && !prev_l3) {
            run_on = !run_on;
            buildprintf("c8: run %s (L3)\\n", run_on ? "on" : "off");
            if (!run_on) keystatus[(unsigned char)keys[KEYRUN]] = (b >> 5) & 1;
        }
        prev_l3 = l3;
        if (run_on) keystatus[(unsigned char)keys[KEYRUN]] = !((b >> 5) & 1);
    }
#endif
'''
s = s.replace(a, new + a)
open(p, 'w', encoding='utf-8', newline='').write(s)
print('c8port.c ok')