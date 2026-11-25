"""MiSTer, Ion Fury: rumble when the player shoots and when they take damage.

Ion Fury fires its weapons from its scripts (eshoot), past the hardcoded
weapons' P_DoWeaponRumble(), and takes the player's damage in its scripts
(EVENT_INCURDAMAGE returns -1), past the rumble in P_IncurDamage(): only the
death and explosions reached the controller. The recoil is added where the
scripts' shots start (A_ShootWithZvel()), the damage rumble where the health
is compared to the last tick's (P_ProcessInput()), with EDuke32's own
strengths.
usage: patch_rumble.py <eduke32/source>
"""
import os, sys

root = sys.argv[1]
p = os.path.join(root, 'duke3d/src/player.cpp')
s = open(p, encoding='utf-8').read()

def replace_once(s, old, new, what):
    if new in s:
        return s
    assert s.count(old) == 1, f'{what}: expected 1 occurrence, got {s.count(old)}'
    return s.replace(old, new)

s = replace_once(s, '''        shootAng = fix16_to_int(pPlayer->q16ang);

        pPlayer->crack_time = PCRACKTIME;
    }
''', '''        shootAng = fix16_to_int(pPlayer->q16ang);

        pPlayer->crack_time = PCRACKTIME;

#ifdef MISTER_HYBRID
        // Ion Fury shoots from its scripts, past P_DoWeaponRumble(): the recoil here
        if (FURY && playerNum == myconnectindex)
        {
            int const base = A_CheckSpriteTileFlags(projecTile, SFLAG_PROJECTILE) ? Proj_GetProjectile(projecTile)->extra
                                                                                   : G_DefaultActorHealthForTile(projecTile);
            int const dmg = clamp(base, FF_WEAPON_DMG_MIN, FF_WEAPON_DMG_MAX);
            I_AddForceFeedback(dmg << FF_WEAPON_DMG_SCALE, dmg << FF_WEAPON_DMG_SCALE, max<int>(FF_WEAPON_MAX_TIME, dmg << FF_WEAPON_TIME_SCALE));
        }
#endif
    }
''', 'recoil')
s = replace_once(s, '''    pPlayer->last_extra = pSprite->extra;
    pPlayer->loogcnt    = (pPlayer->loogcnt > 0) ? pPlayer->loogcnt - 1 : 0;
''', '''#ifdef MISTER_HYBRID
    // Ion Fury takes the damage in its scripts (EVENT_INCURDAMAGE returns -1,
    // past the rumble in P_IncurDamage()): rumble for the health lost this tick
    if (FURY && playerNum == myconnectindex && pSprite->extra > 0 && pSprite->extra < pPlayer->last_extra)
    {
        int const dmg = pPlayer->last_extra - pSprite->extra;
        I_AddForceFeedback(dmg << FF_PLAYER_DMG_SCALE, dmg << FF_PLAYER_DMG_SCALE, dmg << FF_PLAYER_TIME_SCALE);
    }
#endif
    pPlayer->last_extra = pSprite->extra;
    pPlayer->loogcnt    = (pPlayer->loogcnt > 0) ? pPlayer->loogcnt - 1 : 0;
''', 'damage')
open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('patched')
