"""Crispy Doom on the MiSTer (ItsDanik/crispy-doom, mister branch; 2026-11-19): the d-pad walks
and strafes instead of walking and turning (Jess: the left stick and the d-pad move and strafe,
the right stick turns and looks) in Doom and Doom II. Heretic, Hexen and Strife keep Danik's
d-pad (inventory, fly up, jump, mission objectives): Jess rolled their change back.
usage: patch_doomdpad.py <crispy-doom tree>  (idempotent)"""
import os, sys
root = sys.argv[1]
def edit(rel, pairs):
    p = os.path.join(root, rel); s = open(p, encoding='utf-8', errors='replace').read(); n = 0
    for old, new in pairs:
        # done already, or done and changed later (patch_doomsticks.py scales the sticks there; 2026-12-15)
        if new in s or '(the d-pad strafes instead of turning, Jess, 2026-11-19)' in s: continue
        assert s.count(old) == 1, (rel, old[:60], s.count(old))
        s = s.replace(old, new); n += 1
    if n: open(p, 'w', encoding='utf-8', newline='\n').write(s)
    print(rel, 'patched %d' % n if n else 'already')
edit('src/i_joystick.c', [
    ('''    // turn: the right stick, or the d-pad all the way
    ev.data2 = (hat & SDL_HAT_LEFT) && !mister_dpad_actions ? -FRACUNIT :
               (hat & SDL_HAT_RIGHT) && !mister_dpad_actions ? FRACUNIT : MiSTer_Axis(2);
    // forward and back: the left stick, or the d-pad
    ev.data3 = (hat & SDL_HAT_UP) && !mister_dpad_actions ? -FRACUNIT :
               (hat & SDL_HAT_DOWN) && !mister_dpad_actions ? FRACUNIT : MiSTer_Axis(1);
    ev.data4 = MiSTer_Axis(0);
''', '''    // turn: the right stick (the d-pad strafes instead of turning, Jess, 2026-11-19)
    ev.data2 = MiSTer_Axis(2);
    // forward and back: the left stick, or the d-pad (unless the d-pad is the inventory: Strife)
    ev.data3 = (hat & SDL_HAT_UP) && !(mister_dpad_actions & MISTER_DPAD_INVENTORY) ? -FRACUNIT :
               (hat & SDL_HAT_DOWN) && !(mister_dpad_actions & MISTER_DPAD_INVENTORY) ? FRACUNIT : MiSTer_Axis(1);
    // strafe: the left stick, or the d-pad
    ev.data4 = (hat & SDL_HAT_LEFT) && !(mister_dpad_actions & MISTER_DPAD_INVENTORY) ? -FRACUNIT :
               (hat & SDL_HAT_RIGHT) && !(mister_dpad_actions & MISTER_DPAD_INVENTORY) ? FRACUNIT : MiSTer_Axis(0);
'''),
])
# Heretic, Hexen and Strife keep Danik's d-pad (inventory, fly, jump; Jess rolled them back, 2026-11-19):
# only Doom and Doom II get the strafing d-pad; the i_joystick.c change leaves games with
# MISTER_DPAD_INVENTORY alone.
