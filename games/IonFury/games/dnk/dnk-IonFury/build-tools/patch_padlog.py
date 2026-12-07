"""EDuke32 MiSTer (2026-11-18 evening): a pad log for the button-by-button test (Jess:
"start each core, press each controller button and have the game tell you what
triggered"). MISTER_HYBRID_PADLOG=1 in the set's eduke32_env.sh logs every SDL joystick
button and trigger-axis edge the engine sees ("mister pad: joystick button 2 down",
"mister pad: joystick axis 5 pressed") and every game function edge the game reads
("mister pad: gamefunc_Fire down"), so the log says which button did what.
usage: patch_padlog.py <eduke32 tree>  (idempotent)"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, rel); s = open(p, encoding='utf-8', newline='').read(); crlf = '\r\n' in s
    for old, new in pairs:
        if crlf: old, new = old.replace('\n', '\r\n'), new.replace('\n', '\r\n')
        if new in s: continue
        assert s.count(old) == 1, f'{rel}: {old[:70]!r} x{s.count(old)}'
        s = s.replace(old, new)
    open(p, 'w', encoding='utf-8', newline='').write(s); print('patched', rel)

edit('source/build/src/sdlayer.cpp', [
    ('''        case SDL_JOYAXISMOTION:
#if SDL_MAJOR_VERSION >= 2
            if (joystick.isGameController)
                break;
            fallthrough__;
        case SDL_CONTROLLERAXISMOTION:
#endif
            if (appactive && ev->jaxis.axis < joystick.numAxes)
            {
                joystick.pAxis[ev->jaxis.axis] = ev->jaxis.value;
            }
            break;
''', '''        case SDL_JOYAXISMOTION:
#if SDL_MAJOR_VERSION >= 2
            if (joystick.isGameController)
                break;
            fallthrough__;
        case SDL_CONTROLLERAXISMOTION:
#endif
            if (appactive && ev->jaxis.axis < joystick.numAxes)
            {
                joystick.pAxis[ev->jaxis.axis] = ev->jaxis.value;
#ifdef MISTER_HYBRID
                // MISTER_HYBRID_PADLOG=1: the trigger axes (4, 5) as pressed/released, for the pad test
                if (misterPadLog() && ev->jaxis.axis >= 4 && ev->jaxis.axis < 8)
                {
                    static int misterAxisDown[8];
                    int const down = ev->jaxis.value > 16384;
                    if (down != misterAxisDown[ev->jaxis.axis])
                    {
                        misterAxisDown[ev->jaxis.axis] = down;
                        initprintf("mister pad: joystick axis %d %s\\n", ev->jaxis.axis, down ? "pressed" : "released");
                    }
                }
#endif
            }
            break;
'''),
    ('''            if (appactive && ev->jbutton.button < joystick.numButtons)
            {
                if (ev->jbutton.state == SDL_PRESSED)
                    joystick.bits |= 1 << ev->jbutton.button;
                else
                    joystick.bits &= ~(1 << ev->jbutton.button);
''', '''            if (appactive && ev->jbutton.button < joystick.numButtons)
            {
                if (ev->jbutton.state == SDL_PRESSED)
                    joystick.bits |= 1 << ev->jbutton.button;
                else
                    joystick.bits &= ~(1 << ev->jbutton.button);
#ifdef MISTER_HYBRID
                if (misterPadLog())
                    initprintf("mister pad: joystick button %d %s\\n", ev->jbutton.button, ev->jbutton.state == SDL_PRESSED ? "down" : "up");
#endif
'''),
    ('''int32_t handleevents_sdlcommon(SDL_Event *ev)
{''', '''#ifdef MISTER_HYBRID
// MISTER_HYBRID_PADLOG=1: log every joystick button and trigger edge (the pad test)
static int misterPadLog(void)
{
    static int on = -1;
    if (on < 0)
        on = getenv("MISTER_HYBRID_PADLOG") ? atoi(getenv("MISTER_HYBRID_PADLOG")) : 0;
    return on;
}
#endif

int32_t handleevents_sdlcommon(SDL_Event *ev)
{'''),
])

edit('source/duke3d/src/player.cpp', [
    ('''    CONTROL_GetInput(&info);

    if (ud.config.MouseBias)
''', '''    CONTROL_GetInput(&info);

#ifdef MISTER_HYBRID
    // MISTER_HYBRID_PADLOG=1: every game function edge, by name (the pad test)
    {
        static int misterPadLog = -1;
        if (misterPadLog < 0)
            misterPadLog = getenv("MISTER_HYBRID_PADLOG") ? atoi(getenv("MISTER_HYBRID_PADLOG")) : 0;
        if (misterPadLog)
        {
            static uint64_t misterLastButtons;
            uint64_t const misterChanged = CONTROL_ButtonState ^ misterLastButtons;
            for (int f = 0; f < NUMGAMEFUNCTIONS; f++)
                if (misterChanged & ((uint64_t)1 << f))
                    LOG_F(INFO, "mister pad: gamefunc_%s %s", gamefunctions[f], BUTTON(f) ? "down" : "up");
            misterLastButtons = CONTROL_ButtonState;
        }
    }
#endif

    if (ud.config.MouseBias)
'''),
])
print('pad log OK')
