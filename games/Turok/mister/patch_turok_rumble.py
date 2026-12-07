"""Turok on the MiSTer: gamepad rumble (WindyCityJess, written with AI assistance, 2026-12-02). The service is
in mister/gfx_mister.cpp (turok_rumble(strong, weak, ms): the hybrid library's MH_Rumble() fed at every frame
presented while a burst lasts, told 0 when it is over; the OSD's Rumble line scales it, Off stops it). This
hooks the game: a burst per shot in CTMove__FireBullet (by weapon: the minigun light and short, the shotguns
heavier, rockets and grenades heavy, the shockwave and chronoscepter heaviest), a light one for the knife, a
heavy one when Turok is hurt (harder for a bigger hit, half of it when the armor takes it). Runs after
patch_turok_mister.py from tools/build_mister.sh; idempotent.
usage: patch_turok_rumble.py <turok-port tree>"""
import os, sys
root = sys.argv[1]
T = os.path.join(root, 'src', 'PR', 'tengine')

def edit(rel, pairs):
    p = os.path.join(T, rel); s = open(p, encoding='latin1', newline='').read(); n = 0
    nl = '\r\n' if '\r\n' in s else '\n'
    for old, new in pairs:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        if new in s:
            continue
        assert s.count(old) == 1, (rel, old[:60], s.count(old))
        s = s.replace(old, new); n += 1
    if n:
        open(p, 'w', encoding='latin1', newline='').write(s)
    print(rel, 'patched' if n else 'already')

DECL = 'void turok_rumble(int strong, int weak, int ms); /* MiSTer: mister/gfx_mister.cpp */'

edit('tmove.c', [
    ('''	// get instance pointer to turok
	pIns = CEngineApp__GetPlayer(pApp);
	if ( pIns == NULL ) return;

	// do weapon projectile particle fire (straight ahead out of gun)
''', '''	// get instance pointer to turok
	pIns = CEngineApp__GetPlayer(pApp);
	if ( pIns == NULL ) return;

	{	/* MiSTer: the pad rumbles with the shot, by weapon (patch_turok_rumble.py) */
		''' + DECL + '''
		switch ( WFired )
		{
			case TWEAPON_MINIGUN:				turok_rumble(0, 110, 60); break;
			case TWEAPON_ASSAULTRIFLE:
			case TWEAPON_MACHINEGUN:			turok_rumble(0, 130, 70); break;
			case TWEAPON_TEKBOW:				turok_rumble(0, 120, 100); break;
			case TWEAPON_RIOTSHOTGUN:
			case TWEAPON_AUTOMATICSHOTGUN:		turok_rumble(40, 210, 140); break;
			case TWEAPON_GRENADELAUNCHER:
			case TWEAPON_ROCKET:				turok_rumble(90, 230, 190); break;
			case TWEAPON_SHOCKWAVE:
			case TWEAPON_CHRONOSCEPTER:			turok_rumble(180, 255, 300); break;
			default:							turok_rumble(0, 150, 100); break;
		}
	}

	// do weapon projectile particle fire (straight ahead out of gun)
'''),
])

edit('aiweap.c', [
    ('''		CScene__DoSoundEffect(&GetApp()->m_Scene, SwishSoundNum , 0, NULL, &vPos, 0);
''', '''		CScene__DoSoundEffect(&GetApp()->m_Scene, SwishSoundNum , 0, NULL, &vPos, 0);
		{	/* MiSTer: the knife swings (patch_turok_rumble.py) */
			''' + DECL + '''
			turok_rumble(0, 110, 90);
		}
'''),
])

edit('ai.c', [
    ('''			//CTurokMovement.ArmorAmount = max(0, CTurokMovement.ArmorAmount - hits);
			CTurokMovement.ArmorAmount -= hits ;
''', '''			//CTurokMovement.ArmorAmount = max(0, CTurokMovement.ArmorAmount - hits);
			CTurokMovement.ArmorAmount -= hits ;
			{	/* MiSTer: the armor takes it, half the shake (patch_turok_rumble.py) */
				''' + DECL + '''
				int strong = 60 + hits * 4;
				turok_rumble(strong > 255 ? 255 : strong, 50, 180);
			}
'''),
    ('''			AI_GetDyn(pAI)->m_Health = max(0, AI_GetDyn(pAI)->m_Health - hits);
''', '''			AI_GetDyn(pAI)->m_Health = max(0, AI_GetDyn(pAI)->m_Health - hits);
			{	/* MiSTer: hit, harder for a bigger one (patch_turok_rumble.py) */
				''' + DECL + '''
				int strong = 90 + hits * 8;
				turok_rumble(strong > 255 ? 255 : strong, 60, 220);
			}
'''),
])
