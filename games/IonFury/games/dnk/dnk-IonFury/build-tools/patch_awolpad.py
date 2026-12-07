"""EDuke32 MiSTer (2026-11-19, Jess: "For AWOL gamepad mapping, make R2 aim down the sights,
make L3 apply bandage"): the engine has one pad table for every game of the core, and A.W.O.L.
renames Duke's functions in its CON (awol_tokens.con: 12 Aim_Down_Sights, 35 Use_Bandages, 17
Sprint, 11 Reload_Weapon, ...), so the buttons that sent Duke's Quick Kick / AutoRun did
nothing there. When the game is A.W.O.L. (known from the second CONFIG_ReadSetup, after the
groups are loaded) R2 is Aim_Down_Sights instead of Fire (Fire stays on R) and L3 is
Use_Bandages instead of the run toggle.
usage: patch_awolpad.py <eduke32 tree>  (idempotent)"""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'source/duke3d/src/config.cpp'); s = open(p, encoding='utf-8', newline='').read()
old = '''    for (auto const & digitalAxis : misterAxes)
        digitalAxis.apply();

    ud.config.JoystickAimAssist     = 1;
#ifdef MISTER_HYBRID
'''
new = '''    for (auto const & digitalAxis : misterAxes)
        digitalAxis.apply();

    // A.W.O.L. names its own functions (awol_tokens.con): R2 aims down the sights (12,
    // Fire stays on R) and L3 applies a bandage (35), where Duke's Fire and AutoRun were.
    // g_gameType is known at the second CONFIG_ReadSetup, after the groups are loaded.
    if (AWOL)
    {
        GameControllerDigitalAxisSetting const awolR2 = { CONTROLLER_AXIS_TRIGGERRIGHT, 1, 12 };
        awolR2.apply();
        GameControllerButtonSetting const awolL3 = { (GameControllerButton)MISTER_CB_L3, 35 };
        awolL3.apply();
    }

    ud.config.JoystickAimAssist     = 1;
#ifdef MISTER_HYBRID
'''
if new in s: print('already'); sys.exit()
assert s.count(old) == 1, 'MiSTer pad table end not found'
s = s.replace(old, new); open(p, 'w', encoding='utf-8', newline='').write(s); print('patched config.cpp (AWOL pad)')
