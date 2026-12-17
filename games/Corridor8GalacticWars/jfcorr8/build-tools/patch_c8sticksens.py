"""patch_c8sticksens.py <tree>: QOL.txt "L/R stick sensitivity 25-300% in the OSD" for Corridor 8: the jfSW core's
L. / R. Stick Sensitivity lines (status bits 28:26 and 31:29: 100, 125, 150, 200, 300, 25, 50, 75 %). The game takes
the sticks as keys once they are pushed past a quarter of their travel; the lines scale the stick's travel before
that test, so at 200% an eighth is enough and at 50% it takes half; a stick pushed nearly all the way always counts. The log says "c8: stick sensitivity left N%,
right N% (OSD)" when the lines change. In c8_padkeys (c8port.c); idempotent.
WindyCityJess, 2026-12-17, developed with the assistance of AI."""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'src', 'c8port.c')
s = open(p, encoding='utf-8', newline='').read()
if 'stick sensitivity left' in s:
    print('c8port.c already'); sys.exit(0)
a = '        int down = v > 8192;\n'
assert s.count(a) == 1, s.count(a)
new = '''#ifdef MISTER_HYBRID
        {   // the OSD's L. / R. Stick Sensitivity lines (patch_c8sticksens.py, 2026-12-17): axes 0, 1 the left stick
            extern int MH_IsOpen(void); extern unsigned long long MH_OSDStatus(void);
            static const int pct[8] = { 100, 125, 150, 200, 300, 25, 50, 75 };
            static int lastl = 100, lastr = 100;
            unsigned long long st = MH_IsOpen() ? MH_OSDStatus() : 0;
            int l = pct[(st >> 26) & 7], r = pct[(st >> 29) & 7];
            if (l != lastl || r != lastr) { buildprintf("c8: stick sensitivity left %d%%, right %d%% (OSD)\\n", l, r); lastl = l; lastr = r; }
            {   // (a stick pushed nearly all the way always counts: at 25% the test would ask for more than its travel)
                int raw = v;
                v = v * (sticks[k].axis < 2 ? l : r) / 100;
                if (raw > 26000 && v <= 8192) v = 8193;
            }
        }
#endif
'''
s = s.replace(a, new + a)
open(p, 'w', encoding='utf-8', newline='').write(s)
print('c8port.c ok')