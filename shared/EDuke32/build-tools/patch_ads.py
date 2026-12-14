"""EDuke32 and NBlood on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-04; Jess: "Give all games an aim
down the barrel option like AWOL"): a click of R3 aims down the barrel, another click lets go. While aiming the field
of view narrows to MISTER_ADS_FOV percent of the game's setting (the zoom), the right stick turns and looks at half
speed (sdlayer.cpp scales its axes), and the weapon in hand is drawn pulled toward the middle of the screen (Duke,
Ion Fury, NAM, WWII GI, Redneck Rampage: G_DrawWeaponTile; Blood and PowerSlave keep their weapon where it is).
The quick load stays on Start + R3; R3 alone no longer reaches the game (Quick Kick keeps L2 in Duke; Blood's
Turn around and PowerSlave's Look straight ahead had R3 and lose it on the pad). A set can switch the feature off
with MISTER_NO_ADS=1 in its eduke32_env.sh: A.W.O.L. has its own aim down sights on R2. Under MISTER_HYBRID.
Idempotent. usage: patch_ads.py <eduke32 or nblood tree>"""
import os, sys
root = sys.argv[1]
FOV_PERCENT = 60

def edit(rel, pairs, must=True):
    p = os.path.join(root, rel)
    if not os.path.exists(p):
        if must:
            raise SystemExit('missing ' + p)
        return
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read(); n = 0
    nl = '\r\n' if '\r\n' in s else '\n'
    for old, new in pairs:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        marker = next((l for l in new.splitlines() if l.strip() and l not in old and not l.strip().startswith('#')
                       and l.strip().strip('{}();') != ''), None)
        if new in s or (marker and marker in s):
            continue
        if 'misterAds ^= 1' in new and 'patch_r3center.py' in s:   # the R3 toggle moved to L3 + R3 (2026-12-14)
            continue
        assert s.count(old) == 1, (rel, old[:60], s.count(old))
        s = s.replace(old, new); n += 1
    if n:
        open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched' if n else 'already')

# ---------------------------------------------------------------- the build layer: the toggle and the stick
edit('source/build/include/mister.h', [
    ('extern int misterQuickSave;\n',
     'extern int misterQuickSave;\n'
     '// Aim down the barrel: 1 while R3 has been clicked (another click clears it); the games narrow their field of\n'
     '// view to MISTER_ADS_FOV percent of the setting and pull the weapon toward the middle (patch_ads.py, 2026-12-04)\n'
     'extern int misterAds;\n#define MISTER_ADS_FOV %d\n' % FOV_PERCENT),
])
edit('source/build/src/sdlayer.cpp', [
    ('int misterQuickSave = 0;   // Start + L3 = 1, Start + R3 = 2 (patch_quicksave_pad.py)\n',
     'int misterQuickSave = 0;   // Start + L3 = 1, Start + R3 = 2 (patch_quicksave_pad.py)\n'
     'int misterAds = 0;         // R3 alone: aim down the barrel on / off (patch_ads.py)\n'),
    ('''            if (l3) bits |= 1 << MISTER_CB_L3;
            if (r3) bits |= 1 << MISTER_CB_R3;
''', '''            if (l3) bits |= 1 << MISTER_CB_L3;
            // R3 alone aims down the barrel (misterAds, a toggle); it no longer reaches the game as a button
            // (WindyCityJess, 2026-12-04)
            if (r3 && !r3Was && !getenv("MISTER_NO_ADS")) misterAds ^= 1;
'''),
    ('''    for (int i = 0; i < joystick.numAxes; i++)
        joystick.pAxis[i] = SDL_JoystickGetAxis(joydev, i);
}
''', '''    for (int i = 0; i < joystick.numAxes; i++)
        joystick.pAxis[i] = SDL_JoystickGetAxis(joydev, i);
    // aiming down the barrel: the right stick (axes 2 and 3) turns and looks at half speed
    if (misterAds && joystick.numAxes >= 4)
    {
        joystick.pAxis[2] /= 2;
        joystick.pAxis[3] /= 2;
    }
}
'''),
])

# ---------------------------------------------------------------- the games: the field of view, the weapon
FOV_BLOCK = '''    // Aim down the barrel (R3, misterAds in sdlayer.cpp): the field of view narrowed to MISTER_ADS_FOV percent
    // of the setting while aiming, the setting put back after (WindyCityJess, 2026-12-04)
    {
        static int adsWas = 0, fovBase = 0;
        if (misterAds && !adsWas) fovBase = ud.fov;
        if (misterAds) ud.fov = fovBase * MISTER_ADS_FOV / 100;
        else if (adsWas) ud.fov = fovBase;
        adsWas = misterAds;
    }
'''
for rel in ('source/duke3d/src/mister_port.cpp', 'source/rr/src/mister_port.cpp'):
    edit(rel, [('void MiSTer_UpdateOptions(void)\n{\n', 'void MiSTer_UpdateOptions(void)\n{\n' + FOV_BLOCK)], must=False)
WEAPON = '''#ifdef MISTER_HYBRID
    // aiming down the barrel: the weapon pulled toward the middle of the screen (a third of the way out)
    if (misterAds)
        weaponX = 160 + (weaponX - 160) / 3;
#endif
'''
edit('source/duke3d/src/player.cpp', [
    ('static void G_DrawWeaponTile(int weaponX, int weaponY, int weaponTile, int weaponShade, int weaponBits, int weaponPal, int uniqueID = 0)\n{\n',
     'static void G_DrawWeaponTile(int weaponX, int weaponY, int weaponTile, int weaponShade, int weaponBits, int weaponPal, int uniqueID = 0)\n{\n' + WEAPON),
], must=False)
edit('source/rr/src/player.cpp', [
    ('static void G_DrawWeaponTile(int weaponX, int weaponY, int weaponTile, int weaponShade, int weaponBits, int weaponPal, int weaponScale = 65536)\n{\n',
     'static void G_DrawWeaponTile(int weaponX, int weaponY, int weaponTile, int weaponShade, int weaponBits, int weaponPal, int weaponScale = 65536)\n{\n' + WEAPON),
], must=False)
# Blood and PowerSlave: the field of view where they turn gFov into the renderer's range
edit('source/blood/src/view.cpp', [
    ('        const int viewingRange_fov = Blrintf(float(viewingrange) * tanf(gFov * (PI/360.f)));\n',
     '        // aiming down the barrel (R3, misterAds): the field of view narrowed (WindyCityJess, 2026-12-04)\n'
     '        const int viewingRange_fov = Blrintf(float(viewingrange) * tanf((misterAds ? gFov * MISTER_ADS_FOV / 100 : gFov) * (PI/360.f)));\n'),
], must=False)
# PowerSlave's Look Straight Ahead moves from R3 (now aim down the barrel) to the free L2
edit('source/exhumed/src/mister_port.cpp', [
    ('    JoystickDigitalFunctions[CONTROLLER_AXIS_TRIGGERRIGHT][1] = gamefunc_Fire;\n',
     '    JoystickDigitalFunctions[CONTROLLER_AXIS_TRIGGERRIGHT][1] = gamefunc_Fire;\n'
     '    JoystickDigitalFunctions[CONTROLLER_AXIS_TRIGGERLEFT][1] = gamefunc_Look_Straight;   // L2: R3 aims down the barrel since 2026-12-04 (WindyCityJess)\n'),
], must=False)
edit('source/exhumed/src/view.cpp', [
    ('        int const vr = Blrintf(65536.f * tanf(gFov * (fPI / 360.f)));\n',
     '        // aiming down the barrel (R3, misterAds): the field of view narrowed (WindyCityJess, 2026-12-04)\n'
     '        int const vr = Blrintf(65536.f * tanf((misterAds ? gFov * MISTER_ADS_FOV / 100 : gFov) * (fPI / 360.f)));\n'),
], must=False)
