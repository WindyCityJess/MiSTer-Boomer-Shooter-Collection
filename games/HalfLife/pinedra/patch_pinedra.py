"""Half-Life on Pinedra: the hybrid build's MiSTer code (the pad's house layout, rumble, the OSD cheats; --mister-hybrid)
kept, its screen part left out: on the Pinedra GPU core the picture is ref_gl's through OpenGL, and the hybrid
library runs on its Pinedra bridge (-DMISTER_PINEDRA). Applied by build.sh to its copy of the engine tree.
WindyCityJess, 2026-12-14; written with the assistance of AI.

usage: patch_pinedra.py <xash3d tree>"""
import pathlib, sys
root = pathlib.Path(sys.argv[1])


def rep(rel, old, new):
    p = root / rel
    t = p.read_bytes().decode("latin-1")
    nl = "\r\n" if "\r\n" in t else "\n"
    old, new = old.replace("\n", nl), new.replace("\n", nl)
    if new in t:
        print("already", rel); return
    assert t.count(old) == 1, (rel, t.count(old), old[:50])
    p.write_bytes(t.replace(old, new).encode("latin-1"))
    print("ok", rel)


# no frame pacing by the core's fields: the triggers and the rumble still need their turn every frame
rep("engine/platform/mister/mister_port.c",
    "    if (!MH_IsOpen())\n        return 0;\n    if (!FieldValid) {\n",
    "    if (!MH_IsOpen())\n        return 0;\n"
    "#ifdef MISTER_PINEDRA\n"
    "    PollTriggers();\n"
    "    RumbleUpdate();\n"
    "    return 0; // the frame goes to Pinedra's GPU when it is drawn: no field to wait for\n"
    "#endif\n"
    "    if (!FieldValid) {\n")
rep("engine/platform/mister/mister_port.c",
    "    MenuScreen = on != 0;\n    if (MH_IsOpen())\n",
    "    MenuScreen = on != 0;\n#ifndef MISTER_PINEDRA\n    if (MH_IsOpen())\n")
rep("engine/platform/mister/mister_port.c",
    "        MH_SetFieldRate(MenuScreen);\n}\n",
    "        MH_SetFieldRate(MenuScreen);\n#endif\n}\n")
# the menu and the game keep the size the run script gave: no 640x480 / 320x200 switching
rep("engine/client/vid_common.c",
    "#ifdef MISTER_HYBRID\n\tVID_MiSTerMode();\n#endif\n",
    "#if defined( MISTER_HYBRID ) && !defined( MISTER_PINEDRA )\n\tVID_MiSTerMode();\n#endif\n")
# the game comes from the menu entry (run.sh: -game, XASH3D_GAME), but the library still has to be opened
rep("engine/platform/mister/mister_port.c",
    "    // a game given on the command line, or no core: as on a PC\n",
    "#ifdef MISTER_PINEDRA\n"
    "    MH_Open();\n"
    "    return 1;\n"
    "#endif\n"
    "    // a game given on the command line, or no core: as on a PC\n")
# ... and the launcher of a build with shared libraries (game_launch) never comes to MiSTer_SelectGame(): opened
# where the engine starts
rep("engine/common/host.c",
    "\thost.starttime = Platform_DoubleTime();\n\n\tHost_InitCommon(",
    "\thost.starttime = Platform_DoubleTime();\n"
    "#ifdef MISTER_PINEDRA\n"
    "\t{\n"
    "\t\textern int MH_Open( void ); // mister_hybrid.h\n"
    "\t\tif( !MH_Open( ))\n"
    "\t\t\tfputs( \"mister: the hybrid library did not open (no Pinedra core?): no rumble, cheats or pad layout\", stderr );\n"
    "\t}\n"
    "#endif\n\n\tHost_InitCommon(")
# the house layout (QOL.txt): R3 levels the view, L4 quick save, R4 quick load; the flashlight moves to d-pad down
# (the spray logo's place). Layout 3, so that a config written with layout 2 gets it once.
# Since 2026-12-14 the hybrid tree has R3 = centerview itself (the flashlight on Y): a change of the table whose old
# line is no longer there is left out (rep_if).
def rep_if(rel, old, new):
    t = (root / rel).read_bytes().decode("latin-1")
    nl = "\r\n" if "\r\n" in t else "\n"
    if old.replace("\n", nl) in t or new.replace("\n", nl) in t:
        rep(rel, old, new)
    else:
        print("left as the tree has it", rel, old[:44])


rep_if("engine/client/input/in_keys.c",
    '{ "STICK2",         K_RSTICK,              "impulse 100"     }, // flashlight\n',
    '#ifdef MISTER_PINEDRA\n'
    '{ "STICK2",         K_RSTICK,              "centerview"      }, // R3: the view level (the house layout)\n'
    '#else\n'
    '{ "STICK2",         K_RSTICK,              "impulse 100"     }, // flashlight\n'
    '#endif\n')
rep_if("engine/client/input/in_keys.c",
    '{ "DPAD_DOWN",      K_DPAD_DOWN,           "impulse 201"     }, // spray logo\n',
    '#ifdef MISTER_PINEDRA\n'
    '{ "DPAD_DOWN",      K_DPAD_DOWN,           "impulse 100"     }, // flashlight\n'
    '#else\n'
    '{ "DPAD_DOWN",      K_DPAD_DOWN,           "impulse 201"     }, // spray logo\n'
    '#endif\n')
rep("engine/client/input/in_keys.c",
    '{ "PADDLE1",        K_PADDLE1_BUTTON,      ""                },\n{ "PADDLE2",        K_PADDLE2_BUTTON,      ""                },\n',
    '#ifdef MISTER_PINEDRA\n'
    '{ "PADDLE1",        K_PADDLE1_BUTTON,      "savequick"       }, // L4 (mister_port.c: MH_ReadPaddles)\n'
    '{ "PADDLE2",        K_PADDLE2_BUTTON,      "loadquick"       }, // R4\n'
    '#else\n'
    '{ "PADDLE1",        K_PADDLE1_BUTTON,      ""                },\n{ "PADDLE2",        K_PADDLE2_BUTTON,      ""                },\n'
    '#endif\n')
# the Pinedra layout's number is one above the hybrid tree's (2 until 2026-12-14, 3 since: its own R3 centerview)
_keys = (root / "engine/client/input/in_keys.c").read_bytes().decode("latin-1")
_hybrid = 3 if "#define MISTER_PAD_LAYOUT 3 //" in _keys else 2
rep("engine/client/input/in_keys.c",
    '#define MISTER_PAD_LAYOUT %d //' % _hybrid,
    '#ifdef MISTER_PINEDRA\n#define MISTER_PAD_LAYOUT %d // Pinedra: L4 / R4 quick save and load, flashlight d-pad down (2026-12-14)\n#else\n#define MISTER_PAD_LAYOUT %d //' % (_hybrid + 1, _hybrid))
rep("engine/client/input/in_keys.c",
    'static CVAR_DEFINE_AUTO( mister_padlayout, "0", FCVAR_ARCHIVE,',
    '#endif\nstatic CVAR_DEFINE_AUTO( mister_padlayout, "0", FCVAR_ARCHIVE,')
# L4 / R4: an 8BitDo pad's back buttons, read from Linux by the library, as key events
rep("engine/platform/mister/mister_port.c",
    "#ifdef MISTER_PINEDRA\n    PollTriggers();\n    RumbleUpdate();\n",
    "#ifdef MISTER_PINEDRA\n    PollTriggers();\n    RumbleUpdate();\n"
    "    {\n"
    "        extern void Key_MiSTerPaddle(int which, int down); // client/input/in_keys.c\n"
    "        static int l4Was, r4Was;\n"
    "        int l4 = 0, r4 = 0;\n\n"
    "        MH_ReadPaddles(&l4, &r4);\n"
    "        if (l4 != l4Was)\n"
    "            Key_MiSTerPaddle(0, l4);\n"
    "        if (r4 != r4Was)\n"
    "            Key_MiSTerPaddle(1, r4);\n"
    "        l4Was = l4;\n"
    "        r4Was = r4;\n"
    "    }\n")
rep("engine/client/input/in_keys.c",
    "void Key_MiSTerPadLayout( void )\n{\n",
    "void Key_MiSTerPaddle( int which, int down )\n{\n"
    "\tKey_Event( which ? K_PADDLE2_BUTTON : K_PADDLE1_BUTTON, down != 0 );\n"
    "}\n\n"
    "void Key_MiSTerPadLayout( void )\n{\n")
# the menu's hint column (the menu's console font: 18 * 480 / 768 = 11 pixels at 640x480) no smaller than 14 pixels:
# it was the one small text in the menu on the SS1 (2026-12-14); the longest hint still ends inside the screen
# 2026-12-15: the menu's own face (Trebuchet MS) instead of the console's: wider strokes, the hints stay inside the
# screen; seen on the SS1 with crt_240p=1 (the frame drawn at 240 lines): every hint readable
rep("3rdparty/mainui/font/FontManager.cpp",
    "CFontBuilder( DEFAULT_CONFONT, UI_CONSOLE_CHAR_HEIGHT * scale, 500 )",
    "CFontBuilder( DEFAULT_MENUFONT, ( UI_CONSOLE_CHAR_HEIGHT * scale < 14.0f ? 14.0f : UI_CONSOLE_CHAR_HEIGHT * scale ), 1000 )")
# the menus with the pad: on Pinedra the pad is the runtime's "MiSTer gamepad", without the hybrid joystick's Menu
# OK / Back buttons, and the engine dropped A and B outside the game: no menu entry could be chosen (Jess,
# 2026-12-14). A is Enter and B Escape there; a key that went down in a menu comes up as that key. The hybrid tree
# took the same change over the same day (patch_xash_qol.py): then nothing is added here.
if "case SDL_CONTROLLER_BUTTON_A:" in (root / "engine/platform/sdl2/joy_sdl2.c").read_bytes().decode("latin-1").split("MiSTer_ButtonEvent", 2)[-1].split("#endif // MISTER_HYBRID")[0]:
    print("left as the tree has it engine/platform/sdl2/joy_sdl2.c (A / B in the menus)")
else:
  rep("engine/platform/sdl2/joy_sdl2.c",
    "\tdefault:\n\t\t// the buttons of the game's actions: released wherever they were pressed\n",
    "#ifdef MISTER_PINEDRA\n"
    "\tcase SDL_CONTROLLER_BUTTON_A:\n"
    "\tcase SDL_CONTROLLER_BUTTON_B:\n"
    "\t{\n"
    "\t\tstatic qboolean menuDown[2];\n"
    "\t\tconst int n = button == SDL_CONTROLLER_BUTTON_B;\n"
    "\n"
    "\t\tif( down ? !game : menuDown[n] )\n"
    "\t\t{\n"
    "\t\t\t*key = n ? K_ESCAPE : K_ENTER;\n"
    "\t\t\tmenuDown[n] = down != 0;\n"
    "\t\t}\n"
    "\t\treturn true;\n"
    "\t}\n"
    "#endif\n"
    "\tdefault:\n\t\t// the buttons of the game's actions: released wherever they were pressed\n")

# a menu window opens with the focus on its first item that can be chosen: its cursor stood on item 0 (the main
# menu's banner) unless the pointer was over an entry, so the pad's A (Enter) did nothing until the d-pad had moved
# (pass over every entry on the SS1, 2026-12-15: A left the main menu as it was, Start opened the Quit dialog)
rep("3rdparty/mainui/controls/BaseWindow.cpp",
    "\tm_iCursorPrev = -1;\n\tMouseMove( uiStatic.cursorX, uiStatic.cursorY );\n#else\n",
    "\tm_iCursorPrev = -1;\n\tMouseMove( uiStatic.cursorX, uiStatic.cursorY );\n"
    "\t// MiSTer (Pinedra): the first item that can be chosen has the focus when the pointer is over none\n"
    "\tif( m_iCursor >= 0 && m_iCursor < m_pItems.Count() )\n"
    "\t{\n"
    "\t\tCMenuBaseItem *first = m_pItems[m_iCursor];\n"
    "\n"
    "\t\t// (a banner or a picture has no flags at all: an item that does something has a callback)\n"
    "\t\tif( !first->IsVisible() || ( first->iFlags & (QMF_GRAYED|QMF_INACTIVE|QMF_MOUSEONLY) )\n"
    "\t\t\t|| ( !( first->iFlags & QMF_HASMOUSEFOCUS ) && !first->onReleased && !first->onPressed ))\n"
    "\t\t{\n"
    "\t\t\tint pick = -1;\n"
    "\n"
    "\t\t\tFOR_EACH_VEC( m_pItems, i )\n"
    "\t\t\t{\n"
    "\t\t\t\tCMenuBaseItem *it = m_pItems[i];\n"
    "\n"
    "\t\t\t\tif( !it->IsVisible() || ( it->iFlags & (QMF_GRAYED|QMF_INACTIVE|QMF_MOUSEONLY) ))\n"
    "\t\t\t\t\tcontinue;\n"
    "\t\t\t\tif( it->onReleased || it->onPressed )\n"
    "\t\t\t\t{\n"
    "\t\t\t\t\tpick = i;\n"
    "\t\t\t\t\tbreak;\n"
    "\t\t\t\t}\n"
    "\t\t\t}\n"
    "\t\t\tif( pick >= 0 && pick != m_iCursor )\n"
    "\t\t\t{\n"
    "\t\t\t\tm_iCursorPrev = m_iCursor;\n"
    "\t\t\t\tm_iCursor = pick;\n"
    "\t\t\t\tCursorMoved();\n"
    "\t\t\t\tSetBits( m_pItems[m_iCursor]->iFlags, QMF_HASKEYBOARDFOCUS );\n"
    "\t\t\t}\n"
    "\t\t}\n"
    "\t}\n"
    "#else\n")

# a game marked single-player only (gameinfo.txt gamemode, e.g. Gunman Chronicles) leaves Multiplayer, Custom game
# (changing games) and Previews (a web page) out of its main menu instead of showing them greyed (2026-12-19); the
# Half-Life games are not single-player only and keep their menus
rep("3rdparty/mainui/menus/Main.cpp",
    "\tAddItem( multiPlayer );\n\n\tif ( bCustomGame )\n",
    "\tif ( gMenu.m_gameinfo.gamemode != GAME_SINGLEPLAYER_ONLY ) // MiSTer Pinedra\n\t\tAddItem( multiPlayer );\n\n"
    "\tif ( bCustomGame && gMenu.m_gameinfo.gamemode != GAME_SINGLEPLAYER_ONLY )\n")
rep("3rdparty/mainui/menus/Main.cpp",
    "\tAddItem( previews );\n",
    "\tif ( gMenu.m_gameinfo.gamemode != GAME_SINGLEPLAYER_ONLY ) // MiSTer Pinedra\n\t\tAddItem( previews );\n")

# no mouse on the MiSTer (2026-12-19): the menu's minimize / close buttons at the top right answer the mouse
# alone.
rep("3rdparty/mainui/menus/Main.cpp",
    "\tAddItem( minimizeBtn );\n\tAddItem( quitButton );\n",
    "#ifndef MISTER_PINEDRA // MiSTer Pinedra: mouse-only buttons; Quit is in the list\n"
    "\tAddItem( minimizeBtn );\n\tAddItem( quitButton );\n#endif\n")

# the pointer at the top left of the menus and the console (2026-12-19): the hybrid build's own arrow
# (cl_view.c V_MiSTerCursor, drawn with FillRGBA because the hybrid core has no pointer of the system), drawn
# wherever the mouse is - at 0,0 when there is none, which on the SS1 (played with a pad) is always. Hiding SDL's
# cursor changed nothing for that reason. Now it is drawn once the mouse has moved: a mouse on the SS1 still has
# its pointer, a pad never shows one.
rep("engine/client/cl_view.c",
    "\tPlatform_GetMousePos( &x, &y );\n\n\tfor( int row = 0; row < ARRAYSIZE( arrow ); row++ )\n",
    "\tPlatform_GetMousePos( &x, &y );\n\n"
    "#ifdef MISTER_PINEDRA\n"
    "\t{\n"
    "\t\t// MiSTer Pinedra: no pointer until the mouse has moved (a pad alone never moves it)\n"
    "\t\tstatic int first_x = -1, first_y = -1, moved;\n"
    "\t\tif( first_x < 0 )\n"
    "\t\t\tfirst_x = x, first_y = y;\n"
    "\t\tif( x != first_x || y != first_y )\n"
    "\t\t\tmoved = 1;\n"
    "\t\tif( !moved )\n"
    "\t\t\treturn;\n"
    "\t}\n"
    "#endif\n"
    "\tfor( int row = 0; row < ARRAYSIZE( arrow ); row++ )\n")
