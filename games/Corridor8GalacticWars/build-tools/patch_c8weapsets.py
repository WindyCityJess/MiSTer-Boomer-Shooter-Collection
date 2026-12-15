"""Corridor 8: each side its own weapons (the design packet's alien weapon list).
corr8.ini [ALIENWEAPON1]-[ALIENWEAPON10] are read into weaponPtr[MAXWEAPONS..2*MAXWEAPONS-1] (a missing
section copies the human weapon); c8design.c (DSN_weaponIndex, DSN_enemyWeapon) picks the alien entry where a
weapon is shot or drawn: the player's on the Axis side, the alien enemies' on the Allied side. The weapon
numbers stay 0-9 for the keys, the menus and the saved games (only the human table is saved, as before).
Alien guns and their shots are drawn in a green-tinted palette (DSN_weaponPal).
usage: patch_c8weapsets.py <tree>   (after patch_c8design.py, before patch_c8rename.py)
WindyCityJess, 2026-12-15, developed with the assistance of AI."""
import os, sys
src = os.path.join(sys.argv[1], 'src')

def sub(name, old, new, count=1):
    p = os.path.join(src, name); s = open(p, encoding='latin1', newline='').read()
    n = s.count(old)
    if n != count:
        sys.exit('patch_c8weapsets: %s: %d matches (want %d) for %r' % (name, n, count, old[:70]))
    s = s.replace(old, new); open(p, 'w', encoding='latin1', newline='').write(s)

# the table: the human weapons, then the alien ones
sub('corr7.h', 'struct weaponData weaponParms[MAXWEAPONS],\n     *weaponPtr[MAXWEAPONS];',
    'struct weaponData weaponParms[MAXWEAPONS*2],   // the alien weapons after the human ones (2026-12-15)\n     *weaponPtr[MAXWEAPONS*2];')
sub('corr7wep.c', 'struct weaponData weaponParms[MAXWEAPONS],\n     *weaponPtr[MAXWEAPONS];',
    'struct weaponData weaponParms[MAXWEAPONS*2],   // the alien weapons after the human ones (2026-12-15)\n     *weaponPtr[MAXWEAPONS*2];')
sub('corr7gam.c', '     for (i=0 ; i < MAXWEAPONS ; i++) {\n          weaponPtr[i]=&weaponParms[i];',
    '     for (i=0 ; i < MAXWEAPONS*2 ; i++) {\n          weaponPtr[i]=&weaponParms[i];')
sub('corr7gam.c', '''          for (i=0 ; i < MAXWEAPONS ; i++) {
               memset(weaponPtr[i],0,sizeof(struct weaponData));
               sprintf(tempbuf,"WEAPON%d",i+1);
               if (!hmiINILocateSection(&weapIns,tempbuf)) {
                    continue;
               }''', '''          for (i=0 ; i < MAXWEAPONS*2 ; i++) {
               memset(weaponPtr[i],0,sizeof(struct weaponData));
               if (i >= MAXWEAPONS) {   // the alien weapons (2026-12-15)
                    sprintf(tempbuf,"ALIENWEAPON%d",i-MAXWEAPONS+1);
               }
               else {
                    sprintf(tempbuf,"WEAPON%d",i+1);
               }
               if (!hmiINILocateSection(&weapIns,tempbuf)) {
                    if (i >= MAXWEAPONS) {
                         DSN_copyWeapon(weaponPtr[i],weaponPtr[i-MAXWEAPONS]);
                    }
                    continue;
               }''')
sub('corr7gam.c', '''     for (i=0 ; i < MAXWEAPONS ; i++) {
          if (weaponPtr[i]->name != NULL) {
               free(weaponPtr[i]->name);''', '''     for (i=0 ; i < MAXWEAPONS*2 ; i++) {
          if (weaponPtr[i]->name != NULL) {
               free(weaponPtr[i]->name);''')

# the player's weapon: the side's entry where it is shot, its shots explode, and it is drawn
sub('corr7wep.c', '     return(weaponPtr[currentWeapon[s]]);', '     return(weaponPtr[DSN_weaponIndex(s,currentWeapon[s])]);')
sub('corr7wep.c', '     return(WEP_getWeaponAmmoType(currentWeapon[s]));', '     return(WEP_getWeaponAmmoType(DSN_weaponIndex(s,currentWeapon[s])));')
sub('corr7wep.c', '     w=currentWeapon[snum];\n     if (w >= 0 && w < MAXWEAPONS) {',
    '     w=DSN_weaponIndex(snum,currentWeapon[snum]);\n     if (w >= 0 && w < MAXWEAPONS*2) {')
sub('corr7wep.c', '     weap=currentWeapon[owner];\n     weapPtr=weaponPtr[weap];',
    '     weap=DSN_weaponIndex(owner,currentWeapon[owner]);   // the side\'s weapon; the shot keeps its number (2026-12-15)\n     weapPtr=weaponPtr[weap];')
sub('corr7wep.c', '     spr->picnum=weapPtr->projectilePic;\n',
    '     spr->picnum=weapPtr->projectilePic;\n     spr->pal=DSN_weaponPal(weap);   // alien shots green (2026-12-15)\n')
sub('corr7wep.c', '     weapon=currentWeapon[snum];\n     weapPtr=weaponPtr[weapon];',
    '     weapon=DSN_weaponIndex(snum,currentWeapon[snum]);\n     weapPtr=weaponPtr[weapon];')
sub('corr7eng.c', 'WEP_drawWeapon(snum,currentWeapon[snum],fireFrame[snum]);',
    'WEP_drawWeapon(snum,DSN_weaponIndex(snum,currentWeapon[snum]),fireFrame[snum]);')
sub('corr7wep.c', '0,0,2,windowx1,windowy1,windowx2,windowy2);', '0,DSN_weaponPal(weapon),2,windowx1,windowy1,windowx2,windowy2);', count=3)
sub('corr7wep.c', '0,0,2+16,windowx1,windowy1,windowx2,windowy2);', '0,DSN_weaponPal(weapon),2+16,windowx1,windowy1,windowx2,windowy2);')

# the enemies: the aliens (the Allied side's enemies) carry the alien weapons
sub('corr7act.c', '     WEP_addHeatSource(s);\n     WEP_defaultAmmo(s);\n     attackers[s]=-1;',
    '     currentWeapon[s]=DSN_enemyWeapon(s,currentWeapon[s]);   // alien enemies, alien weapons (2026-12-15)\n     WEP_addHeatSource(s);\n     WEP_defaultAmmo(s);\n     attackers[s]=-1;')
print('patch_c8weapsets: the alien weapon set')
