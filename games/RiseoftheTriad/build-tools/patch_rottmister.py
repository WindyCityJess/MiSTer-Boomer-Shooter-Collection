"""rottexpr (LTCHIPS, GPL-2.0) for the MiSTer's jfSW hybrid core: the gamepad, the picture, the music clock.

Input (rt_in.c): the hybrid's SDL joystick is the core's "J1" list as buttons 0.. (jfSW: Fire, Open, Jump,
Crouch, Next Weapon, Use Item, Map, Menu; 28/29 Menu OK/Back; 30/31 the stick clicks; the d-pad is hat 0,
the sticks axes 0-3, the triggers axes 4/5). The game's keys are fully bindable, so each pad control becomes
a DOS scancode in the keyboard queue, the same path as a key:
  Fire (R) and R2 -> Ctrl (fire)     Open (B) -> Space (open/use)    Jump (A) -> Enter (swap bullet/missile)
  Crouch (L) -> Backspace (turn around)   Next Weapon (Y) -> the number key of the next weapon
  Use Item (X) and L2 -> Right Shift (run / walk when autorun)   Map (Select) -> Tab   Menu (Start) -> Esc
  Menu OK -> Enter, Menu Back -> Esc; d-pad: the arrow keys (walk, turn; the menus); left stick: Up/Down
  arrows and comma/period (walk, strafe). A pressed key is also LastScan (the title and the menus wait on
  it). The pad is opened at the first event pump that finds it: the hybrid SDL attaches its virtual
  joystick with the video (rt_main.c 326), after IN_Startup (233), so an open there found none and the pad
  was dead (2026-11-25). The events are matched by the pad's instance id (SDL_JoystickInstanceID), not 0: a
  video restart (SetupScreen) detaches the hybrid SDL's virtual joysticks and attaches new instances, so the
  right stick (polled) worked while buttons, d-pad and left stick (events from a later instance) did not; the
  pad is reopened on SDL_JOYDEVICEADDED. MISTER_PAD_LOG=1 logs every pad key and joystick event.
  right stick: mouse look (turn and look up/down; UseMouseLook on by default).
Start: the Apogee logo screen is skipped (rt_main.c).
Video: the SDL renderer is the software one (modexlib.c).
Memory: the zone is 96 MB (z_zone.c), not the 900 MB MAXMEMORYSIZE.
Defaults: 320x200 (winrott.c), autorun on (rt_main.c), mouse look on (rt_cfg.c); the mix rate 44100.
Music: dukemusc.c (SDL_mixer, no synthesizer on the MiSTer) is replaced by mister_music.c over jfaudiolib's
MiSTer MIDI driver (the core's synthesizer / FM chip / MT32-pi); audiolib/dsl.c clocks it from the audio
callback. usage: patch_rottmister.py <rottexpr tree> <build-tools folder>   (idempotent)"""
import os, shutil, sys
root, tools = sys.argv[1], sys.argv[2]
src = os.path.join(root, 'src')

def edit(rel, pairs):
    p = os.path.join(src, rel); s = open(p, encoding='latin1', newline='').read(); n = 0
    for old, new in pairs:
        # done already: the whole text, or its first line of its own (a later patch may have changed the rest)
        # the mark of an applied edit: the first line of the new text that is not in the old one and is not a bare
        # directive or brace ("#ifdef MISTER_HYBRID" or "{" are everywhere: such a mark skipped the edit, 2026-12-04)
        marker = next((l for l in new.splitlines() if l.strip() and l not in old and not l.strip().startswith('#')
                       and l.strip().strip('{}();') != ''), None)
        if new in s or (marker and marker in s): continue
        assert s.count(old) == 1, (rel, old[:60], s.count(old))
        s = s.replace(old, new); n += 1
    if n: open(p, 'w', encoding='latin1', newline='').write(s)
    print(rel, 'patched' if n else 'already')

PAD = r'''
/* MiSTer (patch_rottmister.py): the hybrid core's gamepad as keys. */
static SDL_Joystick *mh_joy = NULL;
static SDL_JoystickID mh_joy_id = -1;   /* its instance id: the events carry this, not the index */
static int mh_btn_key[32];          /* the scancode a held button pressed, released with it */
static int mh_hat_down[4];          /* up, down, left, right of the d-pad: the arrow keys (walk, turn; the menus) */
static int mh_stick_down[4];        /* the left stick: Up/Down arrows and comma/period (walk, strafe) */
static int mh_log;                  /* MISTER_PAD_LOG=1: every pad key to the log */
static int mh_trig_down[2];         /* L2, R2 */
static const int mh_hat_key[4]   = { 0x48, 0x50, 0x4b, 0x4d };   /* Up, Down, Left, Right */
static const int mh_stick_key[4] = { 0x48, 0x50, 0x33, 0x34 };   /* Up, Down, comma, period */
#define MH_STICK_ON  12000
#define MH_STICK_OFF 8000
#define MH_TRIG_ON   16000

static void mh_push(int k)
{
    KeyboardQueue[ Keytail ] = k;
    Keytail = ( Keytail + 1 )&( KEYQMAX - 1 );
    if (!(k & 0x80)) LastScan = k;      /* the title, "press any key" and the menus wait on LastScan */
    if (mh_log) fprintf(stderr, "mister: pad key %02x%s\n", k & 0x7f, (k & 0x80) ? " up" : "");
}

static int mh_button_key(int b)
{
    switch (b)
    {
    case 0: return 0x1d;            /* Fire: Ctrl */
    case 1: return 0x39;            /* Open: Space */
    case 2: return 0x1c;            /* Jump: Enter = swap weapon */
    case 3: return 0x0e;            /* Crouch: Backspace = turn around */
    case 4: {                       /* Next Weapon: the number key of the next one */
        int w = locplayerstate ? locplayerstate->weapon : 0;
        if (w < 0 || w > 2) return 0x02;      /* a missile weapon or none: pistol */
        return 0x03 + w;                      /* pistol -> dual, dual -> MP40, MP40 -> missile */
    }
    case 5: return 0x36;            /* Use Item: Right Shift = run */
    case 6: return 0x0f;            /* Map: Tab */
    case 7: return 0x01;            /* Menu: Esc */
    case 28: return 0x1c;           /* Menu OK: Enter */
    case 29: return 0x01;           /* Menu Back: Esc */
    }
    return 0;
}

static void mh_pad_init(void)
{
    if (mh_joy) return;
    if (!SDL_WasInit(SDL_INIT_JOYSTICK)) { SDL_InitSubSystem(SDL_INIT_JOYSTICK); mh_log = getenv("MISTER_PAD_LOG") != NULL; }
    if (SDL_NumJoysticks() > 0) mh_joy = SDL_JoystickOpen(0);   /* the hybrid SDL's virtual pad: there once the video is up */
    if (!mh_joy) return;
    mh_joy_id = SDL_JoystickInstanceID(mh_joy);
    SDL_JoystickEventState(SDL_ENABLE);
    fprintf(stderr, "mister: pad open: %d buttons, %d axes, %d hats, instance %d\n", SDL_JoystickNumButtons(mh_joy), SDL_JoystickNumAxes(mh_joy), SDL_JoystickNumHats(mh_joy), (int)mh_joy_id);
}

static void mh_dir(int *state, const int *key, int i, int down)
{
    if (down == state[i]) return;
    state[i] = down;
    mh_push(down ? key[i] : (key[i] | 0x80));
}

static void mh_pad_release(void)
{
    int i;
    for (i = 0; i < 32; i++) if (mh_btn_key[i]) { mh_push(mh_btn_key[i] | 0x80); mh_btn_key[i] = 0; }
    for (i = 0; i < 4; i++) { mh_dir(mh_hat_down, mh_hat_key, i, 0); mh_dir(mh_stick_down, mh_stick_key, i, 0); }
    for (i = 0; i < 2; i++) if (mh_trig_down[i]) { mh_push((i ? 0x1d : 0x36) | 0x80); mh_trig_down[i] = 0; }
}

static int mh_pad_event(const SDL_Event *e)
{
    if (mh_log && e->type >= SDL_JOYAXISMOTION && e->type <= SDL_JOYDEVICEREMOVED)
        fprintf(stderr, "mister: pad event %x which %d (pad %d)\n", e->type, (int)e->jbutton.which, (int)mh_joy_id);
    switch (e->type)
    {
    case SDL_JOYDEVICEADDED:
        mh_pad_init();
        return 1;
    case SDL_JOYDEVICEREMOVED:
        if (mh_joy && e->jdevice.which == mh_joy_id)
        {
            mh_pad_release();
            SDL_JoystickClose(mh_joy); mh_joy = NULL; mh_joy_id = -1;
            fprintf(stderr, "mister: pad detached (a video restart), reopened when it is back\n");
        }
        return 1;
    case SDL_JOYBUTTONDOWN:
    case SDL_JOYBUTTONUP: {
        int b = e->jbutton.button;
        if (!mh_joy || e->jbutton.which != mh_joy_id || b < 0 || b >= 32) return 0;
        if (e->type == SDL_JOYBUTTONDOWN)
        {
            int k = mh_button_key(b);
            if (!k || mh_btn_key[b]) return 0;
            mh_btn_key[b] = k; mh_push(k);
        }
        else if (mh_btn_key[b])
        {
            mh_push(mh_btn_key[b] | 0x80); mh_btn_key[b] = 0;
        }
        return 1;
    }
    case SDL_JOYHATMOTION: {
        int v = e->jhat.value;
        if (!mh_joy || e->jhat.which != mh_joy_id || e->jhat.hat != 0) return 0;
        mh_dir(mh_hat_down, mh_hat_key, 0, (v & SDL_HAT_UP) != 0); mh_dir(mh_hat_down, mh_hat_key, 1, (v & SDL_HAT_DOWN) != 0);
        mh_dir(mh_hat_down, mh_hat_key, 2, (v & SDL_HAT_LEFT) != 0); mh_dir(mh_hat_down, mh_hat_key, 3, (v & SDL_HAT_RIGHT) != 0);
        return 1;
    }
    case SDL_JOYAXISMOTION: {
        int a = e->jaxis.axis, v = e->jaxis.value;
        if (!mh_joy || e->jaxis.which != mh_joy_id) return 0;
        if (a == 0 || a == 1)
        {
            int neg, pos;                        /* axis 0: left(2)/right(3); axis 1: up(0)/down(1) */
            if (a == 0) { neg = 2; pos = 3; } else { neg = 0; pos = 1; }
            if (v <= -MH_STICK_ON) mh_dir(mh_stick_down, mh_stick_key, neg, 1); else if (v > -MH_STICK_OFF) mh_dir(mh_stick_down, mh_stick_key, neg, 0);
            if (v >= MH_STICK_ON) mh_dir(mh_stick_down, mh_stick_key, pos, 1); else if (v < MH_STICK_OFF) mh_dir(mh_stick_down, mh_stick_key, pos, 0);
            return 1;
        }
        if (a == 4 || a == 5)
        {
            int t = a - 4, down = v >= MH_TRIG_ON, k = t ? 0x1d : 0x36;   /* R2 fire, L2 run */
            if (down != mh_trig_down[t]) { mh_trig_down[t] = down; mh_push(down ? k : (k | 0x80)); }
            return 1;
        }
        return 0;
    }
    }
    return 0;
}

/* the right stick as mouse motion, once per poll of the mouse */
static void mh_pad_look(void)
{
    int x, y;
    if (!mh_joy) return;
    x = SDL_JoystickGetAxis(mh_joy, 2); y = SDL_JoystickGetAxis(mh_joy, 3);
    if (x > -MH_STICK_OFF && x < MH_STICK_OFF) x = 0;
    if (y > -MH_STICK_OFF && y < MH_STICK_OFF) y = 0;
    sdl_mouse_delta_x += x / 1200;
    sdl_mouse_delta_y += y / 2400;
}

'''

edit('rt_in.c', [
    ('static int root_sdl_event_filter(const SDL_Event *event)\n{\n    switch (event->type)\n    {\n',
     PAD + 'static int root_sdl_event_filter(const SDL_Event *event)\n{\n    if (mh_pad_event(event)) return 0;\n    switch (event->type)\n    {\n'),
    ('    while (SDL_PollEvent(&event))\n        root_sdl_event_filter(&event);\n',
     '    mh_pad_init();   /* MiSTer: the pad shows up with the video, after IN_Startup */\n    while (SDL_PollEvent(&event))\n        root_sdl_event_filter(&event);\n'),
    ('void INL_GetMouseDelta(int *x,int *y)\n{\n    IN_PumpEvents();\n',
     'void INL_GetMouseDelta(int *x,int *y)\n{\n    IN_PumpEvents();\n    mh_pad_look();\n'),
    ('    IN_Started = true;\n}\n', '    mh_pad_init();\n    IN_Started = true;\n}\n'),
])
edit('rt_cfg.c', [('boolean usemouselook     = 0;', 'boolean usemouselook     = 1;   /* MiSTer: the right stick */')])
edit('winrott.c', [('int iGLOBAL_SCREENWIDTH  = 640;', 'int iGLOBAL_SCREENWIDTH  = 320;   /* MiSTer: the game\'s own mode */'),
                   ('int iGLOBAL_SCREENHEIGHT = 480;', 'int iGLOBAL_SCREENHEIGHT = 200;')])
edit('rt_main.c', [('    gamestate.autorun = 0;', '    gamestate.autorun = 1;   /* MiSTer: a pad game runs */')])
edit('rt_sound.c', [('status=FX_Init( card, voices, channels, bits, 11025 );', 'status=FX_Init( card, voices, channels, bits, 44100 );   /* MiSTer: the core\'s rate */')])
edit('audiolib/dsl.c', [
    ('static void mixer_callback(int chan, void *stream, int len, void *udata)\n{\n',
     'void MisterFMDrv_Advance(int frames, int rate);   /* MiSTer: jfaudiolib\'s MIDI driver runs on the audio clock */\n'
     'static void mixer_callback(int chan, void *stream, int len, void *udata)\n{\n'
     '\t{\n\t\tstatic int fs = 0, rate = 0;\n\t\tif (!fs) { int f, c; Uint16 fmt; if (Mix_QuerySpec(&f, &fmt, &c)) { fs = c * ((fmt & 0xff) / 8); rate = f; } }\n'
     '\t\tif (fs) MisterFMDrv_Advance(len / fs, rate);\n\t}\n'),
])
edit('z_zone.c', [('int Z_AvailHeap ( void )\n{\n    return MAXMEMORYSIZE;\n}',
    'int Z_AvailHeap ( void )\n{\n    return 96 * 1024 * 1024;   /* MiSTer: MAXMEMORYSIZE is 900 MB, the MiSTer has 1 GB with the core */\n}')])
edit('modexlib.c', [('renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);',
    'renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);   /* MiSTer: the hybrid SDL has no accelerated renderer */\n    if (renderer == NULL) renderer = SDL_CreateRenderer(window, -1, 0);')])
edit('rt_main.c', [('        else if ( NoWait == false )\n        {\n            ApogeeTitle();\n        }\n#else',
    '        else if ( NoWait == false )\n        {\n            /* MiSTer: the Apogee logo is skipped (Jess, 2026-11-24): straight to the title */\n        }\n#else')])
edit('Makefile', [('OBJS += dukemusc.o', 'OBJS += mister_music.o')])
shutil.copyfile(os.path.join(tools, 'mister_music.c'), os.path.join(src, 'mister_music.c')); print('mister_music.c copied')
# the game's data check and logo on the purple screen (2026-12-08): patch_rottlogo.py, id ROTT (set jfSW_ROTT)
import subprocess
subprocess.check_call([sys.executable, os.path.join(tools, 'patch_rottlogo.py'), root, 'src', 'ROTT'])
