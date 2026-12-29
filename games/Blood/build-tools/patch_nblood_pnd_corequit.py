"""patch_nblood_pnd_corequit.py NBLOOD_TREE: on the Pinedra GPU, every NBlood game leaves through its own exit when
its core is taken away.

Pinedra's driver sends SIGTERM when another core is loaded (Quit to Pinedra Collection). With the log library's
handler off for MISTER_PINEDRA (patch_nblood_pnd_quit.py), SDL turns the signal into SDL_QUIT, and the games have
a hook for that, misterCoreGone (Redneck Rampage: G_GameExit, PowerSlave: ShutDown, Blood: QuitGame), which writes
the settings. The hook was only called when the hybrid library said the core was gone, which on Pinedra can come
a moment after the signal. A Pinedra program has no window to close, so there SDL_QUIT always means leave.
Idempotent. WindyCityJess, 2026-12-29."""
import sys

path = sys.argv[1] + "/source/build/src/sdlayer.cpp"
text = open(path, encoding="utf-8", errors="surrogateescape").read()
old = ("            // another core was loaded: the game goes at once\n"
       "            if (misterCoreGone && !MH_IsOpen())\n"
       "                misterCoreGone();\n")
new = ("            // another core was loaded: the game goes at once\n"
       "#ifdef MISTER_PINEDRA\n"
       "            // pnd core quit: no window to close here, so SDL_QUIT is the driver's SIGTERM\n"
       "            if (misterCoreGone)\n"
       "#else\n"
       "            if (misterCoreGone && !MH_IsOpen())\n"
       "#endif\n"
       "                misterCoreGone();\n")
if "pnd core quit" in text:
    print("sdlayer.cpp: already patched")
elif old not in text:
    sys.exit("sdlayer.cpp: the SDL_QUIT hook was not found")
else:
    text = text.replace(old, new, 1)
    print("sdlayer.cpp: patched")

# Tried on the SS1 (Redneck Rampage, 2026-12-29): no SDL_QUIT came, the program ended with status 143 (SDL had not
# taken the signal). So the layer takes SIGTERM itself: a flag, and the hook called from the next input poll.
old2 = ("    rv = handleevents_pollsdl();\n"
        "#ifdef MISTER_HYBRID\n"
        "    misterJoyUpdate();\n"
        "#endif\n")
new2 = ("    rv = handleevents_pollsdl();\n"
        "#ifdef MISTER_HYBRID\n"
        "    misterJoyUpdate();\n"
        "#endif\n"
        "#ifdef MISTER_PINEDRA\n"
        "    {\n"
        "        // pnd sigterm: the driver's SIGTERM (the core taken away) noted, the game's own exit run from here\n"
        "        static volatile sig_atomic_t term;\n"
        "        static int installed, done;\n"
        "        if (!installed)\n"
        "        {\n"
        "            installed = 1;\n"
        "            signal(SIGTERM, [](int) { term = 1; });\n"
        "        }\n"
        "        if (term && !done && misterCoreGone)\n"
        "        {\n"
        "            done = 1;\n"
        "            quitevent = 1;\n"
        "            misterCoreGone();\n"
        "        }\n"
        "    }\n"
        "#endif\n")
if "pnd sigterm" in text:
    print("sdlayer.cpp: SIGTERM already taken")
elif old2 not in text:
    sys.exit("sdlayer.cpp: the input poll was not found")
else:
    text = text.replace(old2, new2, 1)
    if "#include <signal.h>" not in text:
        text = text.replace('#include "mister.h"\n', '#include "mister.h"\n#include <signal.h>\n', 1)
    print("sdlayer.cpp: SIGTERM taken")
open(path, "w", encoding="utf-8", errors="surrogateescape", newline="\n").write(text)
