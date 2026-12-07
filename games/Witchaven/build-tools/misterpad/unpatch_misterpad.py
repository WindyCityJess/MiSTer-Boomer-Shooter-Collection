"""MiSTer (2026-11-19): takes the shared Game Controller Setup menu (misterpad.c) back out of a
port's jfbuild engine layer: every hunk of patch_misterpad.py reversed, the copied misterpad.c
and misterpad.h removed. Jess: "Remove all popup menus ... save code for later but remove it
from the builds" (button mapping is the MiSTer OSD's job). The code stays in this folder.
usage: unpatch_misterpad.py <jfbuild>  (idempotent: a tree without the menu is left alone)"""
import os, sys

root = sys.argv[1]
for rel in ('src/misterpad.c', 'include/misterpad.h'):
    p = os.path.join(root, rel)
    if os.path.exists(p): os.remove(p); print('removed', rel)

def revert(rel, pairs):
    p = os.path.join(root, rel); s = open(p, encoding='utf-8', errors='replace').read(); n = 0
    for old, new in pairs:
        if new not in s: continue
        assert s.count(new) == 1, (rel, new[:70], s.count(new))
        s = s.replace(new, old); n += 1
    if n:
        open(p, 'w', encoding='utf-8', newline='\n').write(s)
    print('reverted' if n else 'clean', rel, n)

revert('src/sdlayer2.c', [
    ('''static SDL_Joystick *misterjoystick = NULL;
''', '''static SDL_Joystick *misterjoystick = NULL;
#include "misterpad.h"
'''),
    ('''		buildprintf("Using joystick %s\\n", SDL_JoystickName(misterjoystick));
		inputdevices |= 4;
''', '''		buildprintf("Using joystick %s\\n", SDL_JoystickName(misterjoystick));
		misterpad_init();
		inputdevices |= 4;
'''),
    ('''				if (ev.jaxis.which == SDL_JoystickInstanceID(misterjoystick) && ev.jaxis.axis < 4) {
					joyaxis[ ev.jaxis.axis ] = ev.jaxis.value;
					misterjoyupdate();
				}
''', '''				if (ev.jaxis.which == SDL_JoystickInstanceID(misterjoystick) && ev.jaxis.axis < 4) {
					misterpad_rawaxis(ev.jaxis.axis, ev.jaxis.value);
					misterjoyupdate();
				}
'''),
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
    ('''int handleevents(void)
{
	misterfollowresolution();
''', '''int handleevents(void)
{
	misterfollowresolution();
	if (misterjoystick) misterjoyupdate();
'''),
    ('''	pixels = (unsigned char *)winsurface->pixels;
	in = frame;
	rendx = min(xres, winsurface->w);
''', '''	misterpad_draw(frame, bytesperline, xres, yres);
	pixels = (unsigned char *)winsurface->pixels;
	in = frame;
	rendx = min(xres, winsurface->w);
'''),
    ('''static void misterjoyupdate(void);
''', '''static void misterjoyupdate(void);
void misterpad_view(int x, int y, int ang, int horiz);
'''),
])
revert('src/engine.c', [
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
print('misterpad removed OK')
