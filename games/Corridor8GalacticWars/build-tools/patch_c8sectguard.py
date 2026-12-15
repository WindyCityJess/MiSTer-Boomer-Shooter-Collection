"""Corridor 8: PLR_movePlayer read sectorPtr[sect] right after clipmove / pushmove, and pushmove leaves
sect at -1 when it cannot free the player (it then kills the player as crushed): sectorPtr[-1] is no
sector and the game crashed on its floorstat (SIGSEGV, address 0xe; les2 on the SS1, 2026-12-15). When
the move ends in no sector the player now stays where the frame began.
usage: patch_c8sectguard.py <tree>   (in q_c8full.sh before patch_c8rename.py; on a fresh tree)
WindyCityJess, 2026-12-15, developed with the assistance of AI."""
import os, sys
p = os.path.join(sys.argv[1], 'src', 'corr7plr.c')
s = open(p, encoding='latin1', newline='').read()
old = '''     getzrange(x,y,z,sect,&globhiz,&globhihit,&globloz,&globlohit,clipdist,0);
     sectPtr=sectorPtr[sect];'''
new = '''     if (sect < 0) {   // the move ended in no sector: stay where the frame began (2026-12-15)
          x=spr->x;
          y=spr->y;
          z=spr->z-playerHeight;
          sect=spr->sectnum;
     }
     getzrange(x,y,z,sect,&globhiz,&globhihit,&globloz,&globlohit,clipdist,0);
     sectPtr=sectorPtr[sect];'''
if s.count(old) != 1:
    sys.exit('patch_c8sectguard: %d matches' % s.count(old))
s = s.replace(old, new)
open(p, 'w', encoding='latin1', newline='').write(s)
print('patch_c8sectguard: done')
