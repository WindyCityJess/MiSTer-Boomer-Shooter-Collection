"""Turok on the MiSTer (Pinedra build): Center View. The port's look is a HELD pitch (tengine.c's held_pitch, fed by
g_look_pitch deltas), so nothing brought the view level again but the stick. g_look_center (input.c), set by the
pad code (mister/gfx_pinedra_wm.cpp: R3), clears it. WindyCityJess, 2026-12-13; written with the assistance of AI.

usage: patch_turok_centerview.py <turok-port tree>"""
import pathlib, sys

tree = pathlib.Path(sys.argv[1])


def patch(rel, old, new, mark):
    p = tree / rel
    b = p.read_bytes()
    nl = b"\r\n" if b"\r\n" in b else b"\n"
    s = b.decode("latin-1")
    n = nl.decode()
    if mark in s:
        print(rel, "already")
        return
    old, new = old.replace("\n", n), new.replace("\n", n)
    assert s.count(old) == 1, (rel, s.count(old))
    p.write_bytes(s.replace(old, new).encode("latin-1"))
    print(rel, "patched")


patch("port/src/input.c",
      "float g_look_yaw = 0.0f, g_look_pitch = 0.0f;\n",
      "float g_look_yaw = 0.0f, g_look_pitch = 0.0f;\n"
      "int g_look_center = 0;   /* MiSTer: Center View asked for (patch_turok_centerview.py) */\n",
      "g_look_center")
patch("src/PR/tengine/tengine.c",
      "\t    held_pitch += g_look_pitch;\n",
      "\t    { extern int g_look_center;   /* MiSTer: Center View (patch_turok_centerview.py) */\n"
      "\t      if (g_look_center) { held_pitch = 0.0f; g_look_pitch = 0.0f; g_look_center = 0; } }\n"
      "\t    held_pitch += g_look_pitch;\n",
      "g_look_center")
