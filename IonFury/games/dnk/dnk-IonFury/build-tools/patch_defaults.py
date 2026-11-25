"""MiSTer: the game's own defaults Jess wants on the SS1 (2026-11-16), for a
set folder without a settings.cfg yet: the widest field of view, 2x upscaling (the 3D view
drawn at half size and doubled: faster), weighted aiming and view centering at
their maximum, aim assist on. The OSD's own options (resolution, scandoubler,
stick sensitivity) are Main_MiSTer's, in /media/fat/config/<set>.CFG.
usage: patch_defaults.py <eduke32/source>
"""
import os, sys

root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8').read()
    for old, new in pairs:
        if new in s:
            continue
        assert s.count(old) == 1, f'{rel}: {old!r} x{s.count(old)}'
        s = s.replace(old, new)
    open(p, 'w', encoding='utf-8', newline='\n').write(s)

edit('duke3d/src/config.cpp', [
    ('''    ud.config.JoystickAimWeight = 4;
    ud.config.JoystickViewCentering = 4;
    ud.config.JoystickAimAssist = 1;
''', '''#ifdef MISTER_HYBRID
    // MiSTer: a gamepad game; weighted aiming and view centering all the way
    ud.config.JoystickAimWeight = 8;
    ud.config.JoystickViewCentering = 8;
#else
    ud.config.JoystickAimWeight = 4;
    ud.config.JoystickViewCentering = 4;
#endif
    ud.config.JoystickAimAssist = 1;
'''),
    ('''    ud.detail                 = 0;
''', '''#ifdef MISTER_HYBRID
    ud.detail                 = 2;  // MiSTer: the 3D view drawn at half size and doubled
#else
    ud.detail                 = 0;
#endif
'''),
    ('''    ud.fov                    = 90;
''', '''#ifdef MISTER_HYBRID
    ud.fov                    = 120; // MiSTer: the widest the menu allows
#else
    ud.fov                    = 90;
#endif
'''),
])
# the gamepad defaults are set in two more places (the modern/classic presets)
p = os.path.join(root, 'duke3d/src/config.cpp')
s = open(p, encoding='utf-8').read()
old = '''    ud.config.JoystickAimWeight     = 4;
    ud.config.JoystickViewCentering = 4;
'''
new = '''#ifdef MISTER_HYBRID
    ud.config.JoystickAimWeight     = 8;
    ud.config.JoystickViewCentering = 8;
#else
    ud.config.JoystickAimWeight     = 4;
    ud.config.JoystickViewCentering = 4;
#endif
'''
if new not in s:
    assert s.count(old) == 2, s.count(old)
    s = s.replace(old, new)
    open(p, 'w', encoding='utf-8', newline='\n').write(s)

# r_usenewaspect stays 1 (Auto): with 0 the engine assumes square pixels on a 640x200
# screen and the 3D view comes out narrow once the core shows it at 4:3 (2026-11-16 17:05)
print('patched')
