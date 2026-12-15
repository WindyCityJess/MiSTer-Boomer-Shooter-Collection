"""Crispy Doom on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-14; Jess approved the collection's
standard stick lines): the OSD's Turn Sensitivity (bits 39:37) becomes R. Stick Sensitivity and Look Sensitivity
(bits 42:40) becomes L. Stick Sensitivity, both 100, 125, 150, 200, 300, 25, 50, 75% (indexes 3 and 4 were 175 and
200%). The right stick's value sets both the turn and the look (Crispy's joystick_turn_sensitivity and
joystick_look_sensitivity, still in percent with JOYSTICK_SENSITIVITY_UNIT 150); the left stick's scales the
left stick's forward / back and strafe axes in the ev_joystick event (the d-pad, which feeds the same axes, stays
full speed; the games clamp the axis to FRACUNIT after joystick_move_sensitivity). Doom, Heretic, Hexen and Strife
alike. Idempotent. usage: patch_doomsticks.py <crispydoom tree>"""
import os, sys

TAG = 'patch_doomsticks.py'


def patch(rel, pairs):
    p = os.path.join(sys.argv[1], rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
    if TAG in s:
        print(rel, 'already')
        return
    nl = '\r\n' if '\r\n' in s else '\n'
    for old, new in pairs:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        assert s.count(old) == 1, (rel, 'anchor', s.count(old), old[:60])
        s = s.replace(old, new)
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched')


patch('src/mister/mister_port.h', [
    ('''    // the right stick's sensitivities, 3 bits each
    MISTER_OSD_TURN = 37,
    MISTER_OSD_LOOK = 40
};''', '''    // R. Stick Sensitivity (turn and look) and L. Stick Sensitivity (move
    // and strafe), 3 bits each (patch_doomsticks.py, 2026-12-14; were Turn
    // and Look Sensitivity)
    MISTER_OSD_RSTICK = 37,
    MISTER_OSD_LSTICK = 40
};'''),
    ('''int MiSTer_Sensitivity(int bit);
''', '''int MiSTer_Sensitivity(int bit);
// R. Stick or L. Stick Sensitivity (MISTER_OSD_RSTICK, MISTER_OSD_LSTICK) in
// percent: 100, 125, 150, 200, 300, 25, 50, 75; 100 without the core
// (patch_doomsticks.py, 2026-12-14). MiSTer_Sensitivity() is this, 150
// without the core
int MiSTer_StickPercent(int bit);
'''),
])

patch('src/mister/mister_port.c', [
    ('''    // the OSD lists them from the default, 100%: 100..200, then 25..75
    if (!MH_IsOpen())
        return 150;
    return 25 * ((MH_OSD_GAME_BITS(MH_OSDStatus(), bit, 3) + 3) % 8 + 1);
}
''', '''    if (!MH_IsOpen())
        return 150;
    return MiSTer_StickPercent(bit);
}

int MiSTer_StickPercent(int bit)
{
    // the collection's stick lines, listed from the default, 100%
    // (patch_doomsticks.py, WindyCityJess, 2026-12-14)
    static const int percent[8] = { 100, 125, 150, 200, 300, 25, 50, 75 };

    if (!MH_IsOpen())
        return 100;
    return percent[MH_OSD_GAME_BITS(MH_OSDStatus(), bit, 3) & 7];
}
'''),
])

patch('src/i_joystick.c', [
    ('''    // the OSD's Turn Sensitivity and Look Sensitivity; the move's is the
    // game's
    joystick_turn_sensitivity = MiSTer_Sensitivity(MISTER_OSD_TURN);
    joystick_look_sensitivity = MiSTer_Sensitivity(MISTER_OSD_LOOK);
''', '''    // the OSD's R. Stick Sensitivity: the right stick's turn and look alike;
    // L. Stick Sensitivity scales the left stick below (lstick). The move's
    // own joystick_move_sensitivity is the game's (patch_doomsticks.py,
    // WindyCityJess, 2026-12-14)
    int lstick = MiSTer_StickPercent(MISTER_OSD_LSTICK);
    joystick_turn_sensitivity = MiSTer_Sensitivity(MISTER_OSD_RSTICK);
    joystick_look_sensitivity = joystick_turn_sensitivity;
'''),
    ('''(hat & SDL_HAT_DOWN) && !(mister_dpad_actions & MISTER_DPAD_INVENTORY) ? FRACUNIT : MiSTer_Axis(1);''',
     '''(hat & SDL_HAT_DOWN) && !(mister_dpad_actions & MISTER_DPAD_INVENTORY) ? FRACUNIT : MiSTer_Axis(1) * lstick / 100;'''),
    ('''(hat & SDL_HAT_RIGHT) && !(mister_dpad_actions & MISTER_DPAD_INVENTORY) ? FRACUNIT : MiSTer_Axis(0);''',
     '''(hat & SDL_HAT_RIGHT) && !(mister_dpad_actions & MISTER_DPAD_INVENTORY) ? FRACUNIT : MiSTer_Axis(0) * lstick / 100;'''),
])
