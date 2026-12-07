"""OpenDUNE (https://github.com/OpenDUNE/OpenDUNE, GPL-2.0, master) on the MiSTer's ECWolf hybrid core:
the gamepad as a mouse.

OpenDUNE has no joystick code at all (mouse and keyboard only). The hybrid core hands the pad over as an
SDL joystick (the core's "J1" list as buttons 0..; ECWolf: Fire, Open, Run, Next Weapon, Prev Weapon,
Strafe, Map, Menu; 28/29 Menu OK/Back; the d-pad as hat 0, the sticks as axes 0-3). This adds to
src/video/video_sdl2.c:
  left stick       moves the mouse pointer (up to 5 pixels a frame)
  Fire (R), Run (A)  left mouse button      Open (B)   right mouse button
  d-pad, right stick  the arrow keys (the map scrolls)
  Menu (Start), Menu Back  Esc      Menu OK  Enter
A real USB mouse and keyboard work as before. usage: patch_opendune_mister.py <OpenDUNE tree>  (idempotent)"""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'src/video/video_sdl2.c')
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
if 'mh_pad_tick' in s:
    print('video_sdl2.c already'); sys.exit(0)

PAD = r'''
/* MiSTer (patch_opendune_mister.py): the hybrid core's gamepad as the mouse and the arrow keys. */
static SDL_Joystick *mh_joy = NULL;
static float mh_cx = 160.0f, mh_cy = 100.0f;
static uint8 mh_arrow_down[4];              /* up, down, left, right */
static const uint8 mh_arrow_code[4] = { 0x48, 0x50, 0x4B, 0x4D };
static int mh_btn_down[32];

static void mh_pad_init(void)
{
	if (mh_joy != NULL) return;
	if (!SDL_WasInit(SDL_INIT_JOYSTICK)) SDL_InitSubSystem(SDL_INIT_JOYSTICK);
	if (SDL_NumJoysticks() > 0) mh_joy = SDL_JoystickOpen(0);
	SDL_JoystickEventState(SDL_ENABLE);
}

static void mh_arrow(int i, int down)
{
	if (down == mh_arrow_down[i]) return;
	mh_arrow_down[i] = down;
	Video_Key_Callback(mh_arrow_code[i] | (down ? 0 : 0x80));
}

static void mh_pad_event(const SDL_Event *e)
{
	if (e->type == SDL_JOYBUTTONDOWN || e->type == SDL_JOYBUTTONUP) {
		int b = e->jbutton.button, down = (e->type == SDL_JOYBUTTONDOWN);
		if (e->jbutton.which != 0 || b < 0 || b >= 32 || mh_btn_down[b] == down) return;
		mh_btn_down[b] = down;
		switch (b) {
			case 0: case 2: Video_Mouse_Button(true, down); break;    /* Fire, Run: the left button */
			case 1: Video_Mouse_Button(false, down); break;           /* Open: the right button */
			case 7: case 29: Video_Key_Callback(0x01 | (down ? 0 : 0x80)); break;   /* Menu, Menu Back: Esc */
			case 28: Video_Key_Callback(0x1C | (down ? 0 : 0x80)); break;           /* Menu OK: Enter */
		}
	} else if (e->type == SDL_JOYHATMOTION) {
		int v = e->jhat.value;
		if (e->jhat.which != 0 || e->jhat.hat != 0) return;
		mh_arrow(0, (v & SDL_HAT_UP) != 0); mh_arrow(1, (v & SDL_HAT_DOWN) != 0);
		mh_arrow(2, (v & SDL_HAT_LEFT) != 0); mh_arrow(3, (v & SDL_HAT_RIGHT) != 0);
	}
}

/* once a frame: the left stick moves the pointer, the right stick scrolls */
static void mh_pad_tick(void)
{
	int x, y, rx, ry, nx, ny;
	if (mh_joy == NULL) return;
	x = SDL_JoystickGetAxis(mh_joy, 0); y = SDL_JoystickGetAxis(mh_joy, 1);
	rx = SDL_JoystickGetAxis(mh_joy, 2); ry = SDL_JoystickGetAxis(mh_joy, 3);
	if (x > -6000 && x < 6000) x = 0;
	if (y > -6000 && y < 6000) y = 0;
	if (x != 0 || y != 0) {
		mh_cx += x * (5.0f / 32768.0f); mh_cy += y * (5.0f / 32768.0f);
		if (mh_cx < 0) mh_cx = 0; if (mh_cx > SCREEN_WIDTH * s_screen_magnification - 1) mh_cx = SCREEN_WIDTH * s_screen_magnification - 1;
		if (mh_cy < 0) mh_cy = 0; if (mh_cy > SCREEN_HEIGHT * s_screen_magnification - 1) mh_cy = SCREEN_HEIGHT * s_screen_magnification - 1;
		nx = (int)mh_cx; ny = (int)mh_cy;
		if (nx != s_mousePosX || ny != s_mousePosY) Video_Mouse_Move(nx, ny);
	} else {
		mh_cx = s_mousePosX; mh_cy = s_mousePosY;   /* a real mouse moved it */
	}
	mh_arrow(0, ry < -12000); mh_arrow(1, ry > 12000); mh_arrow(2, rx < -12000); mh_arrow(3, rx > 12000);
}

'''
i = s.index('bool Video_Init('); i = s.rfind('/**', 0, i)
s = s[:i] + PAD + s[i:]
old = '\tSDL_SetWindowTitle(s_window, window_caption);\n'
assert s.count(old) == 1; s = s.replace(old, old + '\tmh_pad_init();\n')
old = '\ts_video_lock = true;\n\n\tif (s_showFPS) {'
assert s.count(old) == 1; s = s.replace(old, '\ts_video_lock = true;\n\tmh_pad_tick();\n\n\tif (s_showFPS) {')
old = '\t\t\tcase SDL_WINDOWEVENT:\n'
assert s.count(old) == 1
s = s.replace(old, '\t\t\tcase SDL_JOYBUTTONDOWN:\n\t\t\tcase SDL_JOYBUTTONUP:\n\t\t\tcase SDL_JOYHATMOTION:\n\t\t\t\tmh_pad_event(&event);\n\t\t\t\tbreak;\n\n' + old)
open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
print('video_sdl2.c patched: the pad as a mouse')
