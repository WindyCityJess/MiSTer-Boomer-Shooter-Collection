"""PowerSlave (NBlood's pcexhumed) on the MiSTer: rumble for hits and recoil (QOL.txt "Rumble for hits / recoil", one
of Jess's priority items, 2026-12-16; the game had none). The way Blood rumbles (controls.cpp ctrlJoystickRumble):
the engine's joystick.rumbleHigh/Low/Time, sent to the pad by sdlayer, scaled by the OSD's Rumble line
(misterRumble(), bits 109:107, 0 = Off). A hit on the local player rumbles by its damage; each shot by the weapon
(the sword a tap, the M-60 and the flamethrower short, the cobra staff, grenades' throw and the Ra ring longer).
WindyCityJess, written with AI assistance, 2026-12-16. Idempotent. usage: patch_exrumble.py <nblood tree>"""
import os, sys
src = os.path.join(sys.argv[1], 'source', 'exhumed', 'src')
TAG = 'patch_exrumble.py'

def edit(name, old, new, done):
    p = os.path.join(src, name)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    if done in s:
        print(name, 'already'); return
    old, new = old.replace('\n', nl), new.replace('\n', nl)
    assert s.count(old) == 1, (name, old[:50], s.count(old))
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s.replace(old, new))
    print(name, 'patched')

HELPERS = '''
// Rumble for hits and recoil (''' + TAG + ''', 2026-12-16): as Blood's ctrlJoystickRumble, scaled by the OSD's line
static void MiSTer_Rumble(int nTime)
{
    int const strength = misterRumble();
    if (!CONTROL_JoystickEnabled || !joystick.hasRumble || !strength || nTime <= 0)
        return;
    int const nRumble = (nTime << 9) * strength / 100;
    nTime = (nTime < 28 ? 28 : nTime) << 3;
    joystick.rumbleHigh = UINT16_MAX > joystick.rumbleHigh + nRumble ? joystick.rumbleHigh + nRumble : UINT16_MAX;
    joystick.rumbleLow = UINT16_MAX > joystick.rumbleLow + nRumble ? joystick.rumbleLow + nRumble : UINT16_MAX;
    joystick.rumbleHigh >>= 1;
    joystick.rumbleTime = nTime > joystick.rumbleTime ? nTime : joystick.rumbleTime;
}

void MiSTer_RumbleHit(int nDamage)
{
    MiSTer_Rumble(nDamage < 6 ? 6 : nDamage > 48 ? 48 : nDamage);
}

void MiSTer_RumbleShot(int nWeapon)
{
    // sword, pistol, M-60, flamethrower, grenade, cobra staff, ring of Ra, manacle
    static const int strength[8] = { 6, 14, 8, 6, 12, 20, 18, 16 };
    MiSTer_Rumble(nWeapon >= 0 && nWeapon < 8 ? strength[nWeapon] : 10);
}
'''

p = os.path.join(src, 'mister_port.cpp')
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
if 'MiSTer_RumbleHit' not in s:
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s + HELPERS.replace('\n', nl))
    print('mister_port.cpp patched')
else:
    print('mister_port.cpp already')

# file-level declarations (mister_port.h's MiSTer part has no room: it ends in the PC's stubs)
DECL = 'void MiSTer_RumbleHit(int nDamage);   // ' + TAG + '\nvoid MiSTer_RumbleShot(int nWeapon);\n'
edit('player.cpp', '#include "player.h"\n', '#include "player.h"\n' + DECL, 'void MiSTer_RumbleHit(int nDamage);')
edit('gun.cpp', '#include "gun.h"\n', '#include "gun.h"\n' + DECL, 'void MiSTer_RumbleHit(int nDamage);')
edit('player.cpp',
     '                if (nPlayer == nLocalPlayer)\n                {\n                    TintPalette(nDamage, 0, 0);\n',
     '                if (nPlayer == nLocalPlayer)\n                {\n                    MiSTer_RumbleHit(nDamage);   // ' + TAG + '\n'
     '                    TintPalette(nDamage, 0, 0);\n', 'MiSTer_RumbleHit(nDamage);   //')
edit('gun.cpp',
     '            // end of switch, nw_break_2:\n',
     '            // end of switch, nw_break_2:\n'
     '            if (nPlayer == nLocalPlayer)\n                MiSTer_RumbleShot(nWeapon);   // ' + TAG + '\n',
     'MiSTer_RumbleShot(nWeapon);   //')
