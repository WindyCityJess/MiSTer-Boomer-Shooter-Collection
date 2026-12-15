"""Half-Life (Xash3D) on the MiSTer, the collection's house layout (QOL.txt; WindyCityJess, written with AI
assistance, 2026-12-14):
  - L4 quick save, R4 quick load: the paddles press F6 and F7, the engine's own "savequick" and "loadquick" keys,
    read every frame from MiSTer_WaitFrame(). Danik's hybrid library in this tree has no MH_ReadPaddles, so the
    8BitDo's event device is read here, as the collection's library does (D-input: BTN_Z is L4, BTN_C R4).
  - R3 centers the view ("centerview"; the flashlight stays on Y, where Danik's layout also has it).
The pad layout number goes to 3, so a config written with layout 2 gets the pad's new defaults once (the player's
own pad bindings after that are kept, as Key_MiSTerPadLayout does).
Idempotent. usage: patch_xash_qol.py <Xash3D_MiSTer tree, e.g. ~/xash3d-mister>"""
import os, sys
root = os.path.join(sys.argv[1], 'xash3d', 'engine')

def edit(rel, pairs):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read(); n = 0
    for old, new in pairs:
        if new in s:
            continue
        assert s.count(old) == 1, (rel, old[:70], s.count(old))
        s = s.replace(old, new); n += 1
    if n:
        open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched' if n else 'already')

PADDLES = r'''// L4 quick save, R4 quick load (the house layout, 2026-12-14): the paddles press the engine's F6 / F7 keys
// ("savequick" / "loadquick"), read once a frame. Danik's hybrid library here has no MH_ReadPaddles: the 8BitDo's
// event device is read directly (D-input: BTN_Z is L4, BTN_C R4), as the collection's library does.
void Key_Event(int key, int down);
static void MiSTer_ReadPaddles(int *l4, int *r4)
{
    static int fd = -1;
    static unsigned tries;
    unsigned long keys[KEY_MAX / (8 * sizeof(long)) + 1];
    *l4 = *r4 = 0;
    if (fd < 0 && (tries++ % 300) == 0) {   // look for the pad now and then (it may be plugged in later)
        for (int i = 0; i < 16 && fd < 0; i++) {
            char name[32];
            struct input_id id;
            snprintf(name, sizeof name, "/dev/input/event%d", i);
            int f = open(name, O_RDONLY | O_NONBLOCK);
            if (f < 0)
                continue;
            if (ioctl(f, EVIOCGID, &id) == 0 && id.vendor == 0x2dc8)
                fd = f;
            else
                close(f);
        }
    }
    if (fd < 0)
        return;
    memset(keys, 0, sizeof keys);
    if (ioctl(fd, EVIOCGKEY(sizeof keys), keys) < 0) {
        close(fd);
        fd = -1;
        return;
    }
    *l4 = (keys[BTN_Z / (8 * sizeof(long))] >> (BTN_Z % (8 * sizeof(long)))) & 1;
    *r4 = (keys[BTN_C / (8 * sizeof(long))] >> (BTN_C % (8 * sizeof(long)))) & 1;
}

static void MiSTer_Paddles(void)
{
    static int l4Was, r4Was;
    int l4 = 0, r4 = 0;
    MiSTer_ReadPaddles(&l4, &r4);
    if (l4 != l4Was)
        Key_Event(K_F6, l4);
    if (r4 != r4Was)
        Key_Event(K_F7, r4);
    l4Was = l4;
    r4Was = r4;
}

unsigned MiSTer_WaitFrame(void)
{
    if (MH_IsOpen())
        MiSTer_Paddles();
'''

edit('client/input/in_keys.c', [
    ('{ "STICK2",         K_RSTICK,              "impulse 100"     }, // flashlight',
     '{ "STICK2",         K_RSTICK,              "centerview"      }, // MiSTer: R3 centers the view (the flashlight is on Y)'),
    ('#define MISTER_PAD_LAYOUT 2 // 2: d-pad weapons and spray, stick clicks walk and flashlight (2026-10-14)',
     '#define MISTER_PAD_LAYOUT 3 // 2: d-pad weapons and spray, stick clicks walk and flashlight (2026-10-14); 3: R3 centers the view (2026-12-14)'),
])
# the paddle block once only: later edits (MiSTer_StickScale) change the text right after it, so its own text
# no longer shows it is in; its function name does
_mp = open(os.path.join(root, 'platform/mister/mister_port.c'), encoding='utf-8', errors='surrogateescape').read()
edit('platform/mister/mister_port.c', ([] if 'MiSTer_ReadPaddles' in _mp else [
    ('unsigned MiSTer_WaitFrame(void)\n{\n', PADDLES)]) + [
    ('#include "mister_port.h"\n',
     '#include "mister_port.h"\n#include "keydefs.h"   // K_F6, K_F7 (the paddles)\n#include <fcntl.h>\n#include <linux/input.h>\n#include <sys/ioctl.h>\n'),
])

# The menus with the pad: Danik's layer lets only the core's Menu OK / Back buttons (PADDLE1..4) through outside
# the game, and Main_MiSTer's default map for the 8BitDo on this core gives them no button, so no menu entry could be
# chosen (SS1 test 2026-12-14). A is Enter and B Escape outside the game too, as on Pinedra (patch_pinedra.py);
# a key that went down in a menu comes up as that key.
AB = '''	case SDL_CONTROLLER_BUTTON_A:   // MiSTer: A Enter, B Escape outside the game (patch_xash_qol.py, 2026-12-14)
	case SDL_CONTROLLER_BUTTON_B:
	{
		static qboolean menuDown[2];
		const int n = button == SDL_CONTROLLER_BUTTON_B;

		if( down ? !game : menuDown[n] )
		{
			*key = n ? K_ESCAPE : K_ENTER;
			menuDown[n] = down != 0;
			return true;
		}
		return game || !down;
	}
'''
edit('platform/sdl2/joy_sdl2.c', [
    ("\tdefault:\n\t\t// the buttons of the game's actions: released wherever they were pressed\n\t\treturn game || !down;\n",
     AB + "\tdefault:\n\t\t// the buttons of the game's actions: released wherever they were pressed\n\t\treturn game || !down;\n"),
])

# The OSD lines of the collection's standard (Jess, 2026-12-14; core/Xash3D.sv, xash_core_lines.patch): Rumble
# 100/125/150/200%, Off, 25/50/75% at status bits 109:107 (was On / Strong / Off at 32:31), L. / R. Stick
# Sensitivity 100/125/150/200/300/25/50/75% at 35:33 and 38:36. Danik's library here has no MH_RumbleStrength:
# the game scales its own rumble by the percentage; the sticks scale in in_joy.c (the left stick walks and strafes,
# the right one turns and looks).
edit('platform/mister/mister_port.c', [
    ('    int level = MH_OSD_GAME_BITS(MH_OSDStatus(), 31, 2); // 0 On, 1 Strong, 2 Off\n',
     '    static const int rumblePercent[8] = { 100, 125, 150, 200, 0, 25, 50, 75 };   // the OSD line, bits 109:107\n'
     '    int percent = rumblePercent[(MH_OSDStatusHigh() >> (107 - 64)) & 7];\n'),
    ('    if (RumbleState == MISTER_RUMBLE_RUNNING && level < 2) {\n',
     '    if (RumbleState == MISTER_RUMBLE_RUNNING && percent > 0) {\n'),
    ('        strong = Clamp255(strong * (level + 1));\n        weak = Clamp255(weak * (level + 1));\n',
     '        strong = Clamp255(strong * percent / 100);\n        weak = Clamp255(weak * percent / 100);\n'),
    ('unsigned MiSTer_WaitFrame(void)\n{\n    if (MH_IsOpen())\n        MiSTer_Paddles();\n',
     '// L. / R. Stick Sensitivity (bits 35:33, 38:36): the factor of the left (right = 0) or right stick (2026-12-14)\n'
     'float MiSTer_StickScale(int right)\n{\n'
     '    static const int percent[8] = { 100, 125, 150, 200, 300, 25, 50, 75 };\n'
     '    if (!MH_IsOpen())\n        return 1.0f;\n'
     '    return percent[MH_OSD_GAME_BITS(MH_OSDStatus(), right ? 36 : 33, 3)] / 100.0f;\n}\n\n'
     'unsigned MiSTer_WaitFrame(void)\n{\n    if (MH_IsOpen())\n        MiSTer_Paddles();\n'),
])
edit('client/input/in_joy.c', [
    ('\t*fw     -= joy_forward.value * (float)joyaxis[JOY_AXIS_FWD ].val/(float)SHRT_MAX;  // must be form -1.0 to 1.0\n'
     '\t*side   += joy_side.value    * (float)joyaxis[JOY_AXIS_SIDE].val/(float)SHRT_MAX;\n'
     '\t*dpitch += joy_pitch.value * (float)joyaxis[JOY_AXIS_PITCH].val/(float)SHRT_MAX * host.realframetime;\n'
     '\t*dyaw   -= joy_yaw.value   * (float)joyaxis[JOY_AXIS_YAW  ].val/(float)SHRT_MAX * host.realframetime;\n',
     '#ifdef MISTER_HYBRID\n'
     '\t{   // the OSD\'s L. / R. Stick Sensitivity (mister_port.c, patch_xash_qol.py, 2026-12-14)\n'
     '\t\tfloat MiSTer_StickScale( int right );\n'
     '\t\tconst float ls = MiSTer_StickScale( 0 ), rs = MiSTer_StickScale( 1 );\n'
     '\t\t*fw     -= ls * joy_forward.value * (float)joyaxis[JOY_AXIS_FWD ].val/(float)SHRT_MAX;\n'
     '\t\t*side   += ls * joy_side.value    * (float)joyaxis[JOY_AXIS_SIDE].val/(float)SHRT_MAX;\n'
     '\t\t*dpitch += rs * joy_pitch.value * (float)joyaxis[JOY_AXIS_PITCH].val/(float)SHRT_MAX * host.realframetime;\n'
     '\t\t*dyaw   -= rs * joy_yaw.value   * (float)joyaxis[JOY_AXIS_YAW  ].val/(float)SHRT_MAX * host.realframetime;\n'
     '\t}\n'
     '#else\n'
     '\t*fw     -= joy_forward.value * (float)joyaxis[JOY_AXIS_FWD ].val/(float)SHRT_MAX;  // must be form -1.0 to 1.0\n'
     '\t*side   += joy_side.value    * (float)joyaxis[JOY_AXIS_SIDE].val/(float)SHRT_MAX;\n'
     '\t*dpitch += joy_pitch.value * (float)joyaxis[JOY_AXIS_PITCH].val/(float)SHRT_MAX * host.realframetime;\n'
     '\t*dyaw   -= joy_yaw.value   * (float)joyaxis[JOY_AXIS_YAW  ].val/(float)SHRT_MAX * host.realframetime;\n'
     '#endif\n'),
])

# MISTER_PADLOG=1 (tests): each controller button event to stderr (the launcher's /tmp/xash3d.log) with the key it
# becomes and whether the MiSTer filter lets it through, and the controller's mapping at open (2026-12-15)
edit('platform/sdl2/joy_sdl2.c', [
    ("\t\t\tint key = g_button_mapping[x];\n#ifdef MISTER_HYBRID\n\t\t\tif( !MiSTer_ButtonEvent( ev->cbutton.which, x, ev->cbutton.state, &key ))\n\t\t\t\tbreak;\n#endif\n",
     "\t\t\tint key = g_button_mapping[x];\n#ifdef MISTER_HYBRID\n"
     "\t\t\t{\n\t\t\t\tstatic int padlog = -1;\n\t\t\t\tint k0 = key, pass;\n"
     "\t\t\t\tif( padlog < 0 ) padlog = getenv( \"MISTER_PADLOG\" ) != NULL;\n"
     "\t\t\t\tpass = MiSTer_ButtonEvent( ev->cbutton.which, x, ev->cbutton.state, &key );\n"
     "\t\t\t\tif( padlog ) fprintf( stderr, \"xash pad: button %d %s key %d -> %d %s, key_dest %d\\n\", x, ev->cbutton.state ? \"down\" : \"up\", k0, key, pass ? \"passed\" : \"dropped\", (int)cls.key_dest );\n"
     "\t\t\t\tif( !pass )\n\t\t\t\t\tbreak;\n"
     # one press of A arrives as up to three buttons (A, the J1 Menu OK, the core's own OK: the SS1 log of
     # 2026-12-15), each made Enter: the menu took three Enters and chose on through the next page. Enter and
     # Escape go down with the first button that gives them and up with the last (2026-12-15)
     "\t\t\t\tif( key == K_ENTER || key == K_ESCAPE )\n\t\t\t\t{\n"
     "\t\t\t\t\tstatic int held[2];\n\t\t\t\t\tint *h = &held[key == K_ESCAPE];\n"
     "\t\t\t\t\tif( ev->cbutton.state ? (*h)++ > 0 : (*h > 0 && --(*h) > 0))\n\t\t\t\t\t\tbreak;\n"
     "\t\t\t\t}\n"
     "\t\t\t}\n#endif\n"),
    ("\tSDL_GameController *gc = SDL_GameControllerOpen( device_index );\n",
     "\tSDL_GameController *gc = SDL_GameControllerOpen( device_index );\n"
     "#ifdef MISTER_HYBRID\n"
     "\tif( getenv( \"MISTER_PADLOG\" ))\n"
     "\t\tfprintf( stderr, \"xash pad: open %d '%s' controller %p mapping %s\\n\", device_index, SDL_JoystickNameForIndex( device_index ), (void *)gc, gc ? SDL_GameControllerMapping( gc ) : \"-\" );\n"
     "#endif\n"),
])

# The d-pad in the menus: Danik's layer passes K_DPAD_UP..RIGHT (K_AUX16..19) to the menu, which did not move on them
# (SS1 pad log 2026-12-15: d-pad down then A left the main menu unchanged); outside the game they are now the
# arrow keys the menu walks with (2026-12-15)
edit('platform/sdl2/joy_sdl2.c', [
    ("\t\treturn !game || !down || !MiSTer_StickHoldsDpad( which, button );\n",
     "\t\tif( !game )\n\t\t{\n"
     "\t\t\t// MiSTer (patch_xash_qol.py, 2026-12-15): the arrow keys in the menus\n"
     "\t\t\t*key = button == SDL_CONTROLLER_BUTTON_DPAD_UP ? K_UPARROW : button == SDL_CONTROLLER_BUTTON_DPAD_DOWN ? K_DOWNARROW :\n"
     "\t\t\t\tbutton == SDL_CONTROLLER_BUTTON_DPAD_LEFT ? K_LEFTARROW : K_RIGHTARROW;\n"
     "\t\t\treturn true;\n\t\t}\n"
     "\t\treturn !game || !down || !MiSTer_StickHoldsDpad( which, button );\n"),
])

# MISTER_PADLOG=1: each key the menu gets, and the menu library's state then (2026-12-15)
edit('client/input/in_keys.c', [
    ("\t\tUI_KeyEvent( key, down );\n\t\treturn;\n",
     "#ifdef MISTER_HYBRID\n"
     "\t\tif( getenv( \"MISTER_PADLOG\" ))\n"
     "\t\t\tfprintf( stderr, \"xash pad: menu key %d %s, ui active %d, extended api %d, textmode %d\\n\", key, down ? \"down\" : \"up\", UI_IsVisible( ), gameui.use_extended_api, host.textmode );\n"
     "#endif\n"
     "\t\tUI_KeyEvent( key, down );\n\t\treturn;\n"),
])

# MISTER_PADLOG=1: what the menu library does with a key (2026-12-15): the client and menu windows active
edit('../3rdparty/mainui/BaseMenu.cpp', [
    ("\tclientActive = uiStatic.client.IsActive();\n\tmenuActive = uiStatic.menu.IsActive();\n\n\tif( clientActive && !menuActive )\n\t\tdown ? uiStatic.client.KeyDownEvent( key ) :\n",
     "\tclientActive = uiStatic.client.IsActive();\n\tmenuActive = uiStatic.menu.IsActive();\n\n"
     "\tif( getenv( \"MISTER_PADLOG\" )) // MiSTer (patch_xash_qol.py, 2026-12-15)\n"
     "\t\tfprintf( stderr, \"xash pad: mainui key %d %s, client active %d, menu active %d, menu windows %d\\n\", key, down ? \"down\" : \"up\", (int)clientActive, (int)menuActive, uiStatic.menu.Count( ));\n"
     "\tif( clientActive && !menuActive )\n\t\tdown ? uiStatic.client.KeyDownEvent( key ) :\n"),
])
# MISTER_PADLOG=1: the menu window's items and keyboard cursor before and after a key (2026-12-15)
edit('../3rdparty/mainui/controls/ItemsHolder.cpp', [
    ("\t// only mouse keys can call key events for items that's not in focus\n",
     "\tif( getenv( \"MISTER_PADLOG\" )) // MiSTer (patch_xash_qol.py, 2026-12-15)\n"
     "\t\tfprintf( stderr, \"xash pad: items key %d %s, cursor %d of %d, item at cursor %p flags 0x%x\\n\", key, down ? \"down\" : \"up\", m_iCursor, m_pItems.Count( ), (void *)ItemAtCursor( ), ItemAtCursor( ) ? ItemAtCursor( )->iFlags : 0 );\n"
     "\t// only mouse keys can call key events for items that's not in focus\n"),
    ("\t\telse\n\t\t{\n\t\t\thandled = false;\n\t\t}\n\t}\n\n\treturn handled;\n}\n",
     "\t\telse\n\t\t{\n\t\t\thandled = false;\n\t\t}\n\t\tif( getenv( \"MISTER_PADLOG\" )) // MiSTer (patch_xash_qol.py, 2026-12-15)\n"
     "\t\t\tfprintf( stderr, \"xash pad: items navigation %d -> cursor %d, handled %d\\n\", key, m_iCursor, (int)handled );\n"
     "\t}\n\n\treturn handled;\n}\n"),
])

