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
