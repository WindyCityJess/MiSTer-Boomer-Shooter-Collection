"""Corridor 8: a sprite with both the wall and the floor flag (cstat & 48 == 48) is drawn as a voxel,
and the game has no voxels: drawsprite read the model through a null pointer (SIGSEGV in drawsprite,
les2 on the SS1, 2026-12-14). No map has such a sprite; the game makes one at run time (to be found:
the first one is logged with its number, picture, flags, status and tags). The engine now skips a
voxel sprite with no model.
usage: patch_c8voxguard.py <tree>   (in q_c8full.sh; on a fresh tree)
WindyCityJess, 2026-12-14, developed with the assistance of AI."""
import os, sys
p = os.path.join(sys.argv[1], 'jfbuild', 'src', 'engine.c')
s = open(p, encoding='latin1', newline='').read()
old = '\t\tlongptr = (int *)voxoff[vtilenum][0];\n'
if s.count(old) != 1:
    sys.exit('patch_c8voxguard: voxel model line not found')
loop = '\t\tfor(i=0;i<MAXVOXMIPS;i++)\n\t\t\tif (!voxoff[vtilenum][i])\n'
if s.count(loop) != 1:
    sys.exit('patch_c8voxguard: voxel load loop not found')
s = s.replace(loop, '\t\tif ((unsigned)vtilenum >= MAXVOXELS) return;   // a picture number past the voxel table (2026-12-14)\n' + loop)
s = s.replace(old, old + '''\t\tif (!longptr) {   // no model: nothing to draw (Corridor 8 has no voxels, 2026-12-14)
\t\t\tstatic int told;
\t\t\tif (!told) {
\t\t\t\ttold = 1;
\t\t\t\tfprintf(stderr, "voxel sprite without a model: sprite %d pic %d cstat %d stat %d lotag %d owner %d\\n",
\t\t\t\t\t(int)tspr->owner, (int)tspr->picnum, (int)tspr->cstat,
\t\t\t\t\t(tspr->owner >= 0 && tspr->owner < MAXSPRITES) ? (int)sprite[tspr->owner].statnum : -1,
\t\t\t\t\t(int)tspr->lotag, (int)tspr->owner);
\t\t\t}
\t\t\treturn;
\t\t}
''')
open(p, 'w', encoding='latin1', newline='').write(s)
print('patch_c8voxguard: done')
