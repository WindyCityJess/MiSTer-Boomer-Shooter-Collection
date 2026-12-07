"""Corridor 8 on the MiSTer (2026-11-24): a hitscan that hits nothing has no sector.

WEP_hitscanExplode() (corr7wep.c) inserted the impact sprite with hitscan()'s sector, -1 when
the shot ended outside the map (an enemy firing at the sky or into the void), and
ENG_insertsprite() then read sectorPtr[-1]->floorshade: SIGSEGV at address 0x1c (Jess's crash,
21:47, ENG_insertsprite <- WEP_hitscanExplode <- WEP_spriteFireWeapon). No sector, no impact.
usage: patch_c8hitscan.py <jfcorr8 tree>   (idempotent)"""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'src/corr7wep.c')
s = open(p, encoding='utf-8', errors='replace', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
old = ('     weap=weaponPtr[weapon];' + nl + '     s=ENG_insertsprite(sect,STAT_HITSCANEXPLODE);' + nl)
new = ('     if (sect < 0 || sect >= numsectors) {   // MiSTer: the shot ended outside the map (2026-11-24)' + nl +
       '          return;' + nl + '     }' + nl + old)
if new in s:
    print('already'); sys.exit(0)
assert s.count(old) == 1, s.count(old)
open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new))
print('corr7wep.c: WEP_hitscanExplode skips a shot with no sector')
