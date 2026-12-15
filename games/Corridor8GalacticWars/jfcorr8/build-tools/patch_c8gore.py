"""Corridor 8: gore chunks are reused from a ring of 64 sprites (EFF_spawnBlood). A reused chunk kept
its old cstat: one that had landed carried SPRC_FLOORSPRITE, and when it hit a wall on its next flight
EFF_doStatusBlood added SPRC_WALLSPRITE, so it had both (cstat & 48 == 48), which the engine draws as a
voxel - Corridor 8 has none, the null model crashed drawsprite (les2 on the SS1, 2026-12-14;
patch_c8voxguard.py stops the crash, this removes the cause). A chunk now starts with cstat 0, and a
ring entry is reused only while it is still a gore chunk (a sprite number freed and taken by an item
is not turned into blood).
usage: patch_c8gore.py <tree>   (in q_c8full.sh; on a fresh tree)
WindyCityJess, 2026-12-15, developed with the assistance of AI."""
import os, sys
p = os.path.join(sys.argv[1], 'src', 'corr7eff.c')
s = open(p, encoding='latin1', newline='').read()

def sub(old, new):
    global s
    if s.count(old) != 1:
        sys.exit('patch_c8gore: %d matches for %r' % (s.count(old), old[:60]))
    s = s.replace(old, new)

sub('''          if ((j=goreSprite[goreCount]) >= 0) {
               if (spritePtr[j]->statnum == STAT_NONE) {''', '''          if ((j=goreSprite[goreCount]) >= 0) {
               if (spritePtr[j]->statnum == STAT_NONE && spritePtr[j]->picnum >= goreChunksBegPic
                   && spritePtr[j]->picnum <= goreChunksEndPic) {   // still a chunk (2026-12-15)''')
sub('''          spr=spritePtr[j];
          GAM_onGround(j,0);
          spr->picnum=goreChunksBegPic+(krand()%''', '''          spr=spritePtr[j];
          spr->cstat=0;   // not the flags of its last flight: floor + wall = a voxel (2026-12-15)
          GAM_onGround(j,0);
          spr->picnum=goreChunksBegPic+(krand()%''')
open(p, 'w', encoding='latin1', newline='').write(s)
print('patch_c8gore: done')
