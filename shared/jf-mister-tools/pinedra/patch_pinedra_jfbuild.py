"""The tier-2 games on JonoF's Build (jfwhaven2, jfcorr8, jfshaolin, jfskilander, jffate...) for the Pinedra GPU core:
their engine's SDL layer (jfbuild/src/sdlayer2.c, the MiSTer hybrid branch) keeps all its MiSTer code (the library's
clock, rumble, the games' pad layouts) and, with MISTER_PINEDRA defined,
  - shows the 8-bit frame through SDL's renderer (a streaming texture, which Pinedra's SDL2 scales on the GPU, over
    the whole 4:3 screen) instead of the hybrid core's paletted window surface,
  - takes the pad from the library's input words (its Pinedra bridge fills them from the core's input ring) instead
    of the hybrid SDL's joystick, the right stick and the triggers from Linux where Main_MiSTer passes none.
Applied by build_tier2.sh to its copy of a tree. WindyCityJess, 2026-12-14; written with the assistance of AI.

usage: patch_pinedra_jfbuild.py <game tree>   (idempotent)"""
import pathlib, sys

p = pathlib.Path(sys.argv[1]) / "jfbuild" / "src" / "sdlayer2.c"
t = p.read_bytes().decode("latin-1")
nl = "\r\n" if "\r\n" in t else "\n"
done = 0


def rep(old, new, count=1):
    global t, done
    old, new = old.replace("\n", nl), new.replace("\n", nl)
    if new in t:
        return
    assert t.count(old) == count, (t.count(old), old[:70])
    t = t.replace(old, new)
    done += 1


# the pad: the library's input words
rep("static void misterjoyupdate(void);\n",
    "static void misterjoyupdate(void);\n"
    "#ifdef MISTER_PINEDRA\n"
    "// The Pinedra GPU core (patch_pinedra_jfbuild.py): the pad from the library's input words, its buttons in the\n"
    "// order of MISTER_HYBRID_JN as on the hybrid core, at every handleevents(); either player's pad (Main_MiSTer\n"
    "// makes a pad player 2 when another came first). The right stick from Linux when the core passes none.\n"
    "static void misterpndpoll(void)\n"
    "{\n"
    "\tstatic uint32_t lastjoy = 0xffffffffu, lastextra = 0xffffffffu;\n"
    "\tstatic int lastaxis[6] = { 1 << 30, 1 << 30, 1 << 30, 1 << 30, 1 << 30, 1 << 30 };\n"
    "\tmh_input in;\n"
    "\tuint32_t joy;\n"
    "\tint a[4], i, changed = 0, rx = 0, ry = 0, ok = 0, back = 0, l3 = 0, r3 = 0, tl = 0, tr = 0;\n"
    "\tuint32_t extra;\n"
    "\n"
    "\tif (!MH_IsOpen()) return;\n"
    "\t// at most every 2 ms: a game's waiting loops call handleevents() without end, and the triggers, the right\n"
    "\t// stick and the stick clicks are read from Linux with ioctl() (half of Corridor 8's CPU time in its menus)\n"
    "\t{\n"
    "\t\tstatic Uint32 lastpoll;\n"
    "\t\tUint32 now = SDL_GetTicks();\n"
    "\t\tif (lastpoll != 0 && (Uint32)(now - lastpoll) < 2) return;\n"
    "\t\tlastpoll = now ? now : 1;\n"
    "\t}\n"
    "\tMH_ReadInput(&in);\n"
    "\tjoy = in.joystick[0] | in.joystick[1];\n"
    "\ta[0] = in.analog_lx[0]; a[1] = in.analog_ly[0]; a[2] = in.analog_rx[0]; a[3] = in.analog_ry[0];\n"
    "\tif (abs(in.analog_lx[1]) > abs(a[0])) a[0] = in.analog_lx[1];\n"
    "\tif (abs(in.analog_ly[1]) > abs(a[1])) a[1] = in.analog_ly[1];\n"
    "\tif (abs(in.analog_rx[1]) > abs(a[2])) a[2] = in.analog_rx[1];\n"
    "\tif (abs(in.analog_ry[1]) > abs(a[3])) a[3] = in.analog_ry[1];\n"
    "\tif (MH_ReadRightStick(&rx, &ry)) {\n"
    "\t\tif (abs(rx) > abs(a[2])) a[2] = rx;\n"
    "\t\tif (abs(ry) > abs(a[3])) a[3] = ry;\n"
    "\t}\n"
    "\tfor (i = 0; i < 4; i++) {\n"
    "\t\tint v = a[i] * 256;\n"
    "\t\tif (misterads && i >= 2) v /= 2;\n"
    "\t\tif (v != lastaxis[i]) { joyaxis[i] = lastaxis[i] = v; changed = 1; }\n"
    "\t}\n"
    "\t// the triggers (axes 4 and 5), Menu OK / Back and the stick clicks, as the hybrid SDL's joystick has them\n"
    "\tif (MH_ReadTriggers(&tl, &tr)) {\n"
    "\t\ttl = tl * 32767 / 255; tr = tr * 32767 / 255;\n"
    "\t\tif (tl != lastaxis[4]) { joyaxis[4] = lastaxis[4] = tl; changed = 1; }\n"
    "\t\tif (tr != lastaxis[5]) { joyaxis[5] = lastaxis[5] = tr; changed = 1; }\n"
    "\t}\n"
    "\tMH_MenuButtonsPressed(in.osd_status, joy, &ok, &back);\n"
    "\tMH_ReadStickButtons(&l3, &r3);\n"
    "\textra = (ok ? 1u << 28 : 0) | (back ? 1u << 29 : 0) | (l3 ? 1u << 30 : 0) | (r3 ? 1u << 31 : 0);\n"
    "\tif (joy != lastjoy || extra != lastextra) {\n"
    "\t\tmisterjoybuttons = (int)(((joy >> 4) & 0x0fffffffu) | extra);\n"
    "\t\tmisterjoyhat = ((joy & MH_JOY_UP) ? SDL_HAT_UP : 0) | ((joy & MH_JOY_DOWN) ? SDL_HAT_DOWN : 0)\n"
    "\t\t\t| ((joy & MH_JOY_LEFT) ? SDL_HAT_LEFT : 0) | ((joy & MH_JOY_RIGHT) ? SDL_HAT_RIGHT : 0);\n"
    "\t\tlastjoy = joy; lastextra = extra;\n"
    "\t\tchanged = 1;\n"
    "\t}\n"
    "\tif (changed) misterjoyupdate();\n"
    "}\n"
    "#endif\n")
rep("\tif (SDL_NumJoysticks() > 0) {\n\t\tmisterjoystick = SDL_JoystickOpen(0);\n\t}\n\tif (misterjoystick) {\n",
    "#ifdef MISTER_PINEDRA\n"
    "\tif (1) {   // the pad is the library's (misterpndpoll)\n"
    "#else\n"
    "\tif (SDL_NumJoysticks() > 0) {\n\t\tmisterjoystick = SDL_JoystickOpen(0);\n\t}\n\tif (misterjoystick) {\n"
    "#endif\n")
rep("\twhile (SDL_PollEvent(&ev)) {\n\t\tswitch (ev.type) {\n\t\t\tcase SDL_TEXTINPUT:\n",
    "#ifdef MISTER_PINEDRA\n\tmisterpndpoll();\n#endif\n"
    "\twhile (SDL_PollEvent(&ev)) {\n\t\tswitch (ev.type) {\n\t\t\tcase SDL_TEXTINPUT:\n")

# the picture: the screen-sized window and SDL's renderer
rep("\t\twinx = winy = 0;\n\t\tflags = SDL_WINDOW_HIDDEN;\n",
    "\t\twinx = winy = 0;\n"
    "#ifdef MISTER_PINEDRA\n"
    "\t\t// the window is the screen; the 8-bit frame is a texture scaled to it\n"
    "\t\tflags = SDL_WINDOW_FULLSCREEN_DESKTOP;\n"
    "\t\tusesdlrenderer = 1;\n"
    "#else\n"
    "\t\tflags = SDL_WINDOW_HIDDEN;\n"
    "#endif\n")
rep("#ifdef MISTER_HYBRID\n\t\t// copied to the window surface, which is 8-bit as well\n\t\tif (1) {\n\t\t} else\n#endif\n",
    "#if defined(MISTER_HYBRID) && !defined(MISTER_PINEDRA)\n\t\t// copied to the window surface, which is 8-bit as well\n\t\tif (1) {\n\t\t} else\n#endif\n")
rep("#ifdef MISTER_HYBRID\n\twinsurface = SDL_GetWindowSurface(sdl_window);\n\tif (!winsurface || !winsurface->format->palette) {\n",
    "#ifdef MISTER_PINEDRA\n\tmisterrumbletick();\n#endif\n"
    "#if defined(MISTER_HYBRID) && !defined(MISTER_PINEDRA)\n\twinsurface = SDL_GetWindowSurface(sdl_window);\n\tif (!winsurface || !winsurface->format->palette) {\n")
rep("\tif (usesdlrenderer) {\n\t\tSDL_RenderClear(sdl_renderer);\n",
    "#ifdef MISTER_PINEDRA\n"
    "\t// the whole 4:3 screen, as the picture had on the hybrid core's (a 320x200 frame is 4:3 on a monitor)\n"
    "\tdestrect.x = destrect.y = 0; destrect.w = rendx; destrect.h = rendy;\n"
    "#endif\n"
    "\tif (usesdlrenderer) {\n\t\tSDL_RenderClear(sdl_renderer);\n")

p.write_bytes(t.encode("latin-1"))
print("jfbuild/src/sdlayer2.c", "patched (%d edits)" % done if done else "already")

# the sound: the SDL driver's callback is the one writer of /dev/MrAudio on Pinedra, so it takes the library's sound
# (the FM chip's music, driver_misterfm.c) and adds it
p = pathlib.Path(sys.argv[1]) / "jfaudiolib" / "src" / "driver_sdl.c"
if p.exists():
    t = p.read_bytes().decode("latin-1")
    nl = "\r\n" if "\r\n" in t else "\n"
    done = 0
    rep("static void fillData(void * userdata, Uint8 * ptr, int remaining)\n{\n",
        "#ifdef MISTER_PINEDRA\n"
        "#include <mister_pinedra.h>\n"
        "// The Pinedra GPU core (patch_pinedra_jfbuild.py): this callback is the one writer of /dev/MrAudio (the\n"
        "// runtime's SDL), so the library's sound (the FM chip's music) is taken here (MH_PndAudioPull(): 48 kHz\n"
        "// stereo) and added to the mixer's block at its rate (16-bit samples; MISTER_HYBRID_PND_AUDIO=pull)\n"
        "static int PndChannels = 2, PndBits = 16;\n"
        "static void misterpndmix(Uint8 *ptr, int bytes)\n"
        "{\n"
        "    static int16_t lib[2 * 4096];\n"
        "    static unsigned rem;\n"
        "    int16_t *out = (int16_t *)ptr;\n"
        "    int frames, want, got, i, c;\n"
        "\n"
        "    if (PndBits != 16 || PndChannels < 1 || PndChannels > 2 || FrameRate <= 0) return;\n"
        "    frames = bytes / (2 * PndChannels);\n"
        "    // as many 48 kHz frames as this block lasts, the fraction carried to the next\n"
        "    want = (int)(((unsigned)frames * 48000u + rem) / (unsigned)FrameRate);\n"
        "    rem = ((unsigned)frames * 48000u + rem) % (unsigned)FrameRate;\n"
        "    if (want > 4096) want = 4096;\n"
        "    if (frames <= 0 || want <= 0) return;\n"
        "    got = MH_PndAudioPull(lib, want);\n"
        "    if (got <= 0) return;\n"
        "    for (i = 0; i < frames; i++) {\n"
        "        int j = (int)((long long)i * got / frames);\n"
        "        int l = lib[2 * j], r = lib[2 * j + 1];\n"
        "        if (PndChannels == 1) {\n"
        "            c = out[i] + (l + r) / 2;\n"
        "            out[i] = c > 32767 ? 32767 : c < -32768 ? -32768 : c;\n"
        "        } else {\n"
        "            c = out[2 * i] + l;\n"
        "            out[2 * i] = c > 32767 ? 32767 : c < -32768 ? -32768 : c;\n"
        "            c = out[2 * i + 1] + r;\n"
        "            out[2 * i + 1] = c > 32767 ? 32767 : c < -32768 ? -32768 : c;\n"
        "        }\n"
        "    }\n"
        "}\n"
        "#endif\n"
        "\n"
        "static void fillData(void * userdata, Uint8 * ptr, int remaining)\n{\n"
        "#ifdef MISTER_PINEDRA\n"
        "    Uint8 *pndstart = ptr;\n"
        "    int pndtotal = remaining;\n"
        "#endif\n")
    rep("            ptr += len;\n            MixBufferUsed += len;\n            remaining -= len;\n        }\n    }\n}\n",
        "            ptr += len;\n            MixBufferUsed += len;\n            remaining -= len;\n        }\n    }\n"
        "#ifdef MISTER_PINEDRA\n    misterpndmix(pndstart, pndtotal);\n#endif\n}\n")
    rep("    FrameSize = actual.channels * (SDL_AUDIO_BITSIZE(actual.format) / 8);\n",
        "    FrameSize = actual.channels * (SDL_AUDIO_BITSIZE(actual.format) / 8);\n"
        "#ifdef MISTER_PINEDRA\n    PndChannels = actual.channels;\n    PndBits = SDL_AUDIO_BITSIZE(actual.format);\n#endif\n")
    p.write_bytes(t.encode("latin-1"))
    print("jfaudiolib/src/driver_sdl.c", "patched (%d edits)" % done if done else "already")
