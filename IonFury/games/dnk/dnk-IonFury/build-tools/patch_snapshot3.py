"""MiSTer, the renderer's copy of the world: only the sprites that are in a
sector (walking the sector lists, a few thousand) instead of all 16384
(720 KB a frame, ~2 ms of the game's thread). Deleted sprites are in no
sector and are never drawn.
usage: patch_snapshot3.py <eduke32/source>
"""
import os, sys

root = sys.argv[1]
p = os.path.join(root, 'duke3d/src/mister_port.cpp')
s = open(p, encoding='utf-8').read()
old = '''    Bmemcpy(renderWorld.sprite, sprite, sizeof(spritetype) * MAXSPRITES);
    Bmemcpy(renderWorld.headspritesect, headspritesectStorage, sizeof(int16_t) * (MAXSECTORS + 1));
    Bmemcpy(renderWorld.prevspritesect, prevspritesectStorage, sizeof(int16_t) * MAXSPRITES);
    Bmemcpy(renderWorld.nextspritesect, nextspritesectStorage, sizeof(int16_t) * MAXSPRITES);
'''
new = '''    Bmemcpy(renderWorld.headspritesect, headspritesectStorage, sizeof(int16_t) * (MAXSECTORS + 1));
    Bmemcpy(renderWorld.prevspritesect, prevspritesectStorage, sizeof(int16_t) * MAXSPRITES);
    Bmemcpy(renderWorld.nextspritesect, nextspritesectStorage, sizeof(int16_t) * MAXSPRITES);
    // the sprites that are in a sector: the lists, from the game's thread's arrays
    for (int s = 0; s < numsectors; s++)
        for (int i = headspritesectStorage[s], n = 0; i >= 0 && n < MAXSPRITES; i = nextspritesectStorage[i], n++)
            renderWorld.sprite[i] = sprite[i];
'''
if new in s:
    print('already patched'); sys.exit(0)
assert s.count(old) == 1
s = s.replace(old, new)
open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('patched')
