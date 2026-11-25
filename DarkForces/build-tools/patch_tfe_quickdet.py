"""Dark Forces on the MiSTer (The Force Engine, ItsDanik's mister branch), Jess 2026-11-24:
L2 = the quick thermal detonator.

Press L2: the thermal detonator comes up (the weapon switch) and is armed as if Fire were held;
hold L2: it charges, as the game does for Fire ("thrown harder the longer the fire button is
held"); release L2: the throw, and three quarters of a second later the weapon it replaced comes
back. A tap on L2 throws harder than a tap on Fire: the quick throw's charge starts at 75 of the
game's 116 (Fire's tap is 58); holding L2 still goes to the full 116. Alt Fire stays on L1 (L2
had doubled it). The action is IADF_QUICK_DET, appended to the action list so saved bindings keep
their numbers; the MiSTer pad table binds it to the left trigger axis.
Files: TFE_Input/inputMapping.h, TFE_MiSTer/misterInput.cpp, TFE_DarkForces/player.cpp,
TFE_DarkForces/weaponFireFunc.cpp. usage: patch_tfe_quickdet.py <theforceengine/TheForceEngine>  (idempotent)"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
    nl = '\r\n' if s.count('\r\n') > s.count('\n') // 2 else '\n'
    n = 0
    for old, new in pairs:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        if new in s: continue
        assert s.count(old) == 1, f'{rel}: {old[:70]!r} x{s.count(old)}'
        s = s.replace(old, new); n += 1
    if n: open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched' if n else 'already')

edit('TFE_Input/inputMapping.h', [
    ('\t\tIADF_DEMO_SPEEDUP,\n\t\tIADF_DEMO_SLOWDOWN,\n\n\t\tIA_COUNT,',
     '\t\tIADF_DEMO_SPEEDUP,\n\t\tIADF_DEMO_SLOWDOWN,\n\n\t\t// MiSTer: the quick thermal detonator (L2): up, charged while held, thrown on release, the previous weapon back\n\t\tIADF_QUICK_DET,\n\n\t\tIA_COUNT,'),
])
edit('TFE_MiSTer/misterInput.cpp', [
    ('\t\t{ IADF_SECONDARY_FIRE,   ITYPE_CONTROLLER_AXIS, AXIS_LEFT_TRIGGER },\n\t};',
     '\t\t{ IADF_QUICK_DET,        ITYPE_CONTROLLER_AXIS, AXIS_LEFT_TRIGGER },	// L2: the quick thermal detonator (Jess, 2026-11-24); Alt Fire stays on L1\n\t};'),
])
edit('TFE_DarkForces/weaponFireFunc.cpp', [
    ('\t\t\telse\n\t\t\t{\n\t\t\t\tproj->duration = 0xffffffff;\n\t\t\t\tproj->bounceCnt = 0;\n\t\t\t\tdt = max(dt, FIXED(58));\n\t\t\t}\n\t\t\tdt = min(dt, FIXED(116));',
     '\t\t\telse\n\t\t\t{\n\t\t\t\tproj->duration = 0xffffffff;\n\t\t\t\tproj->bounceCnt = 0;\n\t\t\t\tdt = max(dt, FIXED(58));\n#ifdef MISTER_HYBRID\n\t\t\t\t// the quick detonator (L2, player.cpp): a tap lobs harder than Fire\'s tap\n\t\t\t\tif (s_quickDetMinCharge) { dt = max(dt, s_quickDetMinCharge); }\n#endif\n\t\t\t}\n\t\t\tdt = min(dt, FIXED(116));'),
    ('\tstatic s32 s_thermalDetNumFrames = 0;',
     '\tstatic s32 s_thermalDetNumFrames = 0;\n#ifdef MISTER_HYBRID\n\tfixed16_16 s_quickDetMinCharge = 0;	// the quick detonator\'s least charge (player.cpp), 0 = the game\'s\n#endif'),
])
STATE = '''
#ifdef MISTER_HYBRID
		// MiSTer (Jess, 2026-11-24): the quick thermal detonator on L2. Press: the detonator comes up and is armed as
		// if Fire were held; hold: it charges, as Fire does; release: the throw; then the weapon it replaced comes back.
		{
			extern fixed16_16 s_quickDetMinCharge;
			const bool held = inputMapping_getActionState(IADF_QUICK_DET) != 0;
			if (s_quickDetState == 0)
			{
				if (held && !s_playerDying && s_playerWeaponTask && s_playerInfo.ammoDetonator > 0 && !s_weaponFiring && !s_weaponFiringSec
					&& s_playerInfo.curWeapon != WPN_THERMAL_DET && s_playerInfo.newWeapon == -1)
				{
					s_quickDetPrev = s_playerInfo.curWeapon;
					s_playerInfo.newWeapon = WPN_THERMAL_DET;	// the weapon select below makes the switch
					s_quickDetStarted = JFALSE;
					s_quickDetState = 1;
					s_quickDetTick = s_curTick;
					s_quickDetMinCharge = FIXED(75);
				}
			}
			else if (s_quickDetState == 1)
			{
				// armed from the press on: the weapon task keeps "shooting" through the switch and the detonator
				// comes up charging. Held, or not yet started: keep Fire down; released after the start: let go.
				if (s_weaponFiring) { s_quickDetStarted = JTRUE; }
				if (held || !s_quickDetStarted) { s_playerPrimaryFire = JTRUE; }
				else { s_quickDetState = 2; s_quickDetTick = s_curTick; }
				if (!held && !s_quickDetStarted && s_curTick - s_quickDetTick > TICKS_PER_SECOND * 3) { s_quickDetState = 2; s_quickDetTick = s_curTick; }	// never came up
			}
			else if (s_quickDetState == 2)
			{
				// the throw is on its way: after its animation, the previous weapon
				if (!s_weaponFiring && s_curTick - s_quickDetTick > TICKS_PER_SECOND * 3 / 4)
				{
					if (s_quickDetPrev >= 0 && s_quickDetPrev < WPN_COUNT && s_playerInfo.curWeapon == WPN_THERMAL_DET && s_playerInfo.newWeapon == -1)
					{
						s_playerInfo.newWeapon = s_quickDetPrev;
					}
					s_quickDetState = 0;
					s_quickDetMinCharge = 0;
				}
			}
		}
#endif
		if (s_playerPrimaryFire)
		{
			s_playerPrimaryFire = JFALSE;
			if (!s_weaponFiring && s_playerWeaponTask)'''
edit('TFE_DarkForces/player.cpp', [
    ('\t\tif (s_playerPrimaryFire)\n\t\t{\n\t\t\ts_playerPrimaryFire = JFALSE;\n\t\t\tif (!s_weaponFiring && s_playerWeaponTask)', STATE),
    ('\tvoid handlePlayerActions()\n\t{',
     '#ifdef MISTER_HYBRID\n\tstatic s32   s_quickDetState = 0;		// 0 idle, 1 up and held, 2 thrown: waiting to switch back\n\tstatic s32   s_quickDetPrev = -1;\n\tstatic JBool s_quickDetStarted = JFALSE;\n\tstatic Tick  s_quickDetTick = 0;\n#endif\n\n\tvoid handlePlayerActions()\n\t{'),
])
