"""patch_c8fov.py <tree>: QOL.txt "Widescreen + FOV slider" for Corridor 8: the jfSW core's Field of View line (status
bits 115:113: Game's, 80, 90, 100, 110, 120, 70, 16:9 Wide). The view's range is set before every drawrooms()
(the engine puts it back to 90 degrees whenever the view's size is set); "Game's" leaves the engine's own. The log
says "c8: field of view N (OSD)" when the line changes. In the game's drawing (corr7eng.c, before patch_c8rename.py);
idempotent. WindyCityJess, 2026-12-17, developed with the assistance of AI."""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'src', 'corr7eng.c')
if not os.path.exists(p):
    p = os.path.join(root, 'src', 'corr8eng.c')
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
if 'c8: field of view' in s:
    print(os.path.basename(p), 'already'); sys.exit(0)
a = 'drawrooms(renderX,renderY,renderZ,renderAng,hor,renderSect);'
assert s.count(a) == 1, s.count(a)
new = '''#ifdef MISTER_HYBRID
     {    // the OSD's Field of View line (patch_c8fov.py, 2026-12-17): 65536 is 90 degrees, the range goes with
          // the tangent of half the angle; 16:9 Wide is 90 degrees' height on a screen a third wider
          extern int MH_IsOpen(void); extern unsigned long long MH_OSDStatusHigh(void);
          static const int range[8] = { 0, 54991, 65536, 78102, 93595, 113512, 45889, 87381 };
          static const char *name[8] = { "the game's", "80", "90", "100", "110", "120", "70", "16:9 wide" };
          static int last = 0;
          int v = MH_IsOpen() ? (int)((MH_OSDStatusHigh() >> 49) & 7) : 0;
          if (v != last) { buildprintf("c8: field of view %s (OSD)\\n", name[v]); if (!v) setaspect(65536, yxaspect); last = v; }
          if (v && viewingrange != range[v]) setaspect(range[v], yxaspect);
     }
#endif
     '''
s = s.replace(a, new + a)
open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
print(os.path.basename(p), 'ok')