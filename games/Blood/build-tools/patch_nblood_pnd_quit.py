"""patch_nblood_pnd_quit.py NBLOOD_TREE: the Pinedra build of Blood ends cleanly when its core is taken away.

Pinedra's driver sends SIGTERM when another core is loaded (Quit to Pinedra Collection in the OSD) and gives the
program three seconds. The log library's handler caught the signal and ended the program at once, so nblood.cfg
(the player's options and controls) was never written unless the game was left through its own Quit. Now, with
MISTER_PINEDRA: the log library leaves SIGTERM and SIGINT alone, a handler of the game's own notes the signal, and
the main loop leaves as it does for Quit, through ShutDown(), which writes the settings. Idempotent.
WindyCityJess, 2026-12-29."""
import sys

tree = sys.argv[1]


def patch(rel, old, new, marker):
    path = tree + "/" + rel
    text = open(path, encoding="utf-8", errors="surrogateescape").read()
    if marker in text:
        print(rel + ": already patched")
        return
    if old not in text:
        sys.exit(rel + ": the place to change was not found")
    open(path, "w", encoding="utf-8", errors="surrogateescape", newline="\n").write(text.replace(old, new, 1))
    print(rel + ": patched")


patch("source/build/src/baselayer.cpp",
      "    initopts.signal_options.unsafe_signal_handler = false;\n",
      "    initopts.signal_options.unsafe_signal_handler = false;\n"
      "#ifdef MISTER_PINEDRA\n"
      "    // the game ends itself on SIGTERM (the core taken away), so that its settings are written (pnd quit)\n"
      "    initopts.signal_options.sigterm = false;\n"
      "    initopts.signal_options.sigint = false;\n"
      "#endif\n",
      "(pnd quit)")

patch("source/blood/src/blood.cpp",
      "    ready2send = 1;\n    static bool frameJustDrawn;\n    while (!gQuitGame)\n    {\n",
      "    ready2send = 1;\n    static bool frameJustDrawn;\n"
      "#ifdef MISTER_PINEDRA\n"
      "    // pnd quit: the core was taken away (Quit to Pinedra Collection): leave as for Quit, the settings written\n"
      "    signal(SIGTERM, [](int) { gPndTerm = 1; });\n"
      "    signal(SIGINT, [](int) { gPndTerm = 1; });\n"
      "#endif\n"
      "    while (!gQuitGame)\n    {\n"
      "#ifdef MISTER_PINEDRA\n"
      "        if (gPndTerm)\n"
      "        {\n"
      "            gQuitGame = true;\n"
      "            break;\n"
      "        }\n"
      "#endif\n",
      "pnd quit: the core")

patch("source/blood/src/blood.cpp",
      "bool gQuitGame;\n",
      "bool gQuitGame;\n"
      "#ifdef MISTER_PINEDRA\n"
      "#include <signal.h>\n"
      "static volatile sig_atomic_t gPndTerm;   // SIGTERM came (pnd quit flag)\n"
      "#endif\n",
      "(pnd quit flag)")
