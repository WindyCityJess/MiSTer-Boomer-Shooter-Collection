"""patch_nblood_pnd_startmenu.py NBLOOD_TREE: the Pinedra build's Start button opens Blood's menu every time.

Two things made it miss (WindyCityJess's report, 2026-12-29):
- the pad code showed the game its Menu button for two input polls after Start was released. The game looks for
  it once a drawn frame, and polls the input more often than that at times, so the two polls could pass unseen.
  Now the button stays shown for a quarter of a second or until the game has taken it (the game clears the
  buttons it used, and a cleared one stays off until it is released: takenBits), so one press is one menu.
- Blood opens the menu only when Start is the one controller button down. With this pad code a held fire button,
  a d-pad direction or a stick click is a controller button too, so Start did nothing while moving or shooting.
  With MISTER_PINEDRA, Start counts whatever else is held.
Idempotent."""
import sys

tree = sys.argv[1]


def patch(rel, old, new, marker, count=1):
    path = tree + "/" + rel
    text = open(path, encoding="utf-8", errors="surrogateescape").read()
    if marker in text:
        print(rel + ": already patched")
        return
    if old not in text:
        sys.exit(rel + ": the place to change was not found")
    open(path, "w", encoding="utf-8", errors="surrogateescape", newline="\n").write(text.replace(old, new, count))
    print(rel + ": patched")


# the first of the two pad functions is the Pinedra one (misterPndJoyUpdate)
patch("source/build/src/sdlayer.cpp",
      "            if (menuWas && !combo) pulse = 2;\n"
      "            combo = 0;\n"
      "            if (r3) bits |= 1 << MISTER_CB_R3;\n"
      "            if (l3 && !l3Was && !getenv(\"MISTER_NO_ADS\")) misterAds ^= 1;\n"
      "        }\n"
      "        if (pulse) { bits |= 1 << MISTER_CB_MENU; pulse--; }\n",
      "            // pnd start menu: shown for 250 ms or until the game took it, not for two polls\n"
      "            if (menuWas && !combo) pulse = 1, pulseUntil = timerGetTicks() + 250;\n"
      "            combo = 0;\n"
      "            if (r3) bits |= 1 << MISTER_CB_R3;\n"
      "            if (l3 && !l3Was && !getenv(\"MISTER_NO_ADS\")) misterAds ^= 1;\n"
      "        }\n"
      "        if (pulse && (int32_t)(pulseUntil - timerGetTicks()) <= 0) pulse = 0;\n"
      "        if (pulse) bits |= 1 << MISTER_CB_MENU;\n",
      "pnd start menu")

patch("source/build/src/sdlayer.cpp",
      "        static int menuWas, combo, pulse, l3Was, r3Was;\n"
      "        int const menu = button(PND_START);\n",
      "        static int menuWas, combo, pulse, l3Was, r3Was;\n"
      "        static uint32_t pulseUntil;   // pnd start menu's end\n"
      "        int const menu = button(PND_START);\n",
      "pnd start menu's end")

patch("source/blood/src/blood.cpp",
      "        int32_t joy = JOYSTICK_GetControllerButtons() == (1 << CONTROLLER_BUTTON_START);\n"
      "        if (joy && !joyold)\n"
      "        {\n"
      "            JOYSTICK_ClearAllButtons();\n"
      "            if (gGameStarted &&",
      "#ifdef MISTER_PINEDRA\n"
      "        // Start opens the menu whatever else is held (pnd start any)\n"
      "        int32_t joy = (JOYSTICK_GetControllerButtons() & (1 << CONTROLLER_BUTTON_START)) != 0;\n"
      "#else\n"
      "        int32_t joy = JOYSTICK_GetControllerButtons() == (1 << CONTROLLER_BUTTON_START);\n"
      "#endif\n"
      "        if (joy && !joyold)\n"
      "        {\n"
      "            JOYSTICK_ClearAllButtons();\n"
      "            if (gGameStarted &&",
      "(pnd start any)")
