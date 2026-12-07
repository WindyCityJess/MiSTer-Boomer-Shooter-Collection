"""MiSTer: rumble straight to the hybrid library, and no shrunken view in Ion Fury.

- The rumble went through SDL's virtual joystick, which skips a request equal
  to the last one and stops on its own timer; with the library's 2-second
  effects that left rumbles unheard. The game now calls MH_Rumble() itself
  (sdlayer.cpp), with its own stop when the time is up.
- Ion Fury draws its own HUD and never wants the engine's shrunken view
  (screen size 8 and up): the Shrink Screen key left a black strip at the
  bottom at 200 lines. The size is kept at 4 or below (premap.cpp).
usage: patch_rumble3.py <eduke32/source>
"""
import os, sys

root = sys.argv[1]

def load(rel):
    p = os.path.join(root, rel)
    return p, open(p, encoding='utf-8').read()

def save(p, s):
    open(p, 'w', encoding='utf-8', newline='\n').write(s)

def replace_once(s, old, new, what):
    if new in s:
        return s
    assert s.count(old) == 1, f'{what}: expected 1 occurrence, got {s.count(old)}'
    return s.replace(old, new)

p, s = load('build/src/sdlayer.cpp')
s = replace_once(s, '''            auto dorumble = [](uint16_t const low, uint16_t const high, uint32_t const time)
            {
                if (controller)
                    SDL_GameControllerRumble(controller, low, high, time);
                else
                    SDL_JoystickRumble(joydev, low, high, time);
            };
''', '''            auto dorumble = [](uint16_t const low, uint16_t const high, uint32_t const time)
            {
#ifdef MISTER_HYBRID
                // straight to the library: SDL skips a request equal to the
                // last one and stops on its own timer, which left rumbles unheard
                if (MH_IsOpen())
                {
                    MH_Rumble(low >> 8, high >> 8);
                    return;
                }
#endif
                if (controller)
                    SDL_GameControllerRumble(controller, low, high, time);
                else
                    SDL_JoystickRumble(joydev, low, high, time);
            };
''', 'direct rumble')
save(p, s)

p, s = load('duke3d/src/premap.cpp')
s = replace_once(s, '''    if ((ud.screen_size = clamp(ud.screen_size, 0, 64)) == 0)
        renderFlushPerms();
''', '''    if ((ud.screen_size = clamp(ud.screen_size, 0, 64)) == 0)
        renderFlushPerms();
#ifdef MISTER_HYBRID
    // Ion Fury draws its own HUD and never wants the engine's shrunken view
    // (a black strip at the bottom at 200 lines, nothing in it)
    if (FURY && ud.screen_size > 4)
        ud.screen_size = 4;
#endif
''', 'screen size')
save(p, s)
print('patched')
