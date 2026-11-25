"""MiSTer (2026-11-19): the shared Game Controller Setup menu (misterpad.c) wired into the
jfbuild engine layer of a port:
  - src/misterpad.c + include/misterpad.h copied into the tree
  - sdlayer2.c: the pad's raw axes/buttons/hat go to misterpad; the game's joyb action bits and
    joyaxis[0..3] come from it (assignment, sensitivities, inverted aiming, weighted aiming,
    view centering, aim assist); the d-pad and Menu OK/Back are held back while the menu is
    open; misterjoyupdate() runs every handleevents() (the triggers have no SDL events); the
    menu is drawn into the frame in showframe()
  - engine.c: drawrooms() reports the view (view centering, aim assist)
Run after patch_padkeys.py / patch_skipad.py (their key tables keep working on the mapped
actions). usage: patch_misterpad.py <jfbuild> (idempotent)"""
import os, shutil, sys

root = sys.argv[1]
here = os.path.dirname(os.path.abspath(__file__))
shutil.copy(os.path.join(here, 'misterpad.c'), os.path.join(root, 'src/misterpad.c'))
shutil.copy(os.path.join(here, 'misterpad.h'), os.path.join(root, 'include/misterpad.h'))

def edit(rel, pairs):
    p = os.path.join(root, rel); s = open(p, encoding='utf-8', errors='replace').read()
    for old, new in pairs:
        if new in s: continue
        assert s.count(old) == 1, (rel, old[:70], s.count(old))
        s = s.replace(old, new)
    open(p, 'w', encoding='utf-8', newline='\n').write(s); print('patched', rel)

edit('src/sdlayer2.c', [
    # the header, next to the joystick statics
    ('''static SDL_Joystick *misterjoystick = NULL;
''', '''static SDL_Joystick *misterjoystick = NULL;
#include "misterpad.h"
'''),
    # init: the settings
    ('''		buildprintf("Using joystick %s\\n", SDL_JoystickName(misterjoystick));
		inputdevices |= 4;
''', '''		buildprintf("Using joystick %s\\n", SDL_JoystickName(misterjoystick));
		misterpad_init();
		inputdevices |= 4;
'''),
    # events: raw inputs to misterpad
    ('''				if (ev.jaxis.which == SDL_JoystickInstanceID(misterjoystick) && ev.jaxis.axis < 4) {
					joyaxis[ ev.jaxis.axis ] = ev.jaxis.value;
					misterjoyupdate();
				}
''', '''				if (ev.jaxis.which == SDL_JoystickInstanceID(misterjoystick) && ev.jaxis.axis < 4) {
					misterpad_rawaxis(ev.jaxis.axis, ev.jaxis.value);
					misterjoyupdate();
				}
'''),
    # the update: actions through the assignment, the axes through the settings
    ('''	if (!misterjoystickdpad) {
		if (joyaxis[0] < -MISTERJOY_STICKDPAD) hat &= ~SDL_HAT_LEFT;
		if (joyaxis[0] > MISTERJOY_STICKDPAD) hat &= ~SDL_HAT_RIGHT;
		if (joyaxis[1] < -MISTERJOY_STICKDPAD) hat &= ~SDL_HAT_UP;
		if (joyaxis[1] > MISTERJOY_STICKDPAD) hat &= ~SDL_HAT_DOWN;
	}

	for (i = 0; i < MISTERJOY_NUMACTIONS; i++) {
		if (misterjoybuttons & (1 << i)) b |= 1 << (MISTERJOY_ACTION1 + i);
	}
''', '''	misterpad_rawbuttons(misterjoybuttons);
	misterpad_rawhat(misterjoyhat);
	if (!misterjoystickdpad) {
		if (misterpad_rawaxisvalue(0) < -MISTERJOY_STICKDPAD) hat &= ~SDL_HAT_LEFT;
		if (misterpad_rawaxisvalue(0) > MISTERJOY_STICKDPAD) hat &= ~SDL_HAT_RIGHT;
		if (misterpad_rawaxisvalue(1) < -MISTERJOY_STICKDPAD) hat &= ~SDL_HAT_UP;
		if (misterpad_rawaxisvalue(1) > MISTERJOY_STICKDPAD) hat &= ~SDL_HAT_DOWN;
	}

	// the game's actions through the Game Controller Setup (misterpad.c)
	b |= misterpad_actions() << MISTERJOY_ACTION1;
	misterpad_axes(joyaxis);
	if (misterpad_blockdpad()) hat = 0;
	(void)i;
'''),
    ('''	if (hat & SDL_HAT_RIGHT) b |= 1 << MISTERJOY_DPADRIGHT;
	joyb = b;
''', '''	if (hat & SDL_HAT_RIGHT) b |= 1 << MISTERJOY_DPADRIGHT;
	if (misterpad_menuopen()) b = 0;   // the menu takes the pad
	joyb = b;
'''),
    # every handleevents(): the triggers and stick buttons have no SDL events
    ('''int handleevents(void)
{
	misterfollowresolution();
''', '''int handleevents(void)
{
	misterfollowresolution();
	if (misterjoystick) misterjoyupdate();
'''),
    # the menu over the frame
    ('''	pixels = (unsigned char *)winsurface->pixels;
	in = frame;
	rendx = min(xres, winsurface->w);
''', '''	misterpad_draw(frame, bytesperline, xres, yres);
	pixels = (unsigned char *)winsurface->pixels;
	in = frame;
	rendx = min(xres, winsurface->w);
'''),
])

# misterjoyupdate() is defined after handleevents(): a prototype near the top
edit('src/sdlayer2.c', [
    ('''static void misterjoyupdate(void);
''', '''static void misterjoyupdate(void);
void misterpad_view(int x, int y, int ang, int horiz);
'''),
])

edit('src/engine.c', [
    ('''void drawrooms(int daposx, int daposy, int daposz,
		 short daang, int dahoriz, short dacursectnum)
{
''', '''void misterpad_view(int x, int y, int ang, int horiz);
void drawrooms(int daposx, int daposy, int daposz,
		 short daang, int dahoriz, short dacursectnum)
{
	misterpad_view(daposx, daposy, daang, dahoriz);
'''),
])
print('misterpad OK')
