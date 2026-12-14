"""Dark Forces (The Force Engine, the MiSTer hybrid tree) for the Pinedra GPU core: the hybrid build's 8-bit picture
shown through SDL's renderer (a streaming texture on Pinedra's GPU, scaled to the screen) instead of the hybrid core's
paletted window surface; SDL2 from the Pinedra runtime (shared), the hybrid library on its Pinedra bridge.
Applied by build.sh to its copy of the tree. WindyCityJess, 2026-12-14; written with the assistance of AI.

usage: patch_pinedra.py <theforceengine tree>"""
import pathlib, sys
root = pathlib.Path(sys.argv[1])


def rep(rel, old, new):
    p = root / rel
    t = p.read_bytes().decode("latin-1")
    nl = "\r\n" if "\r\n" in t else "\n"
    old, new = old.replace("\n", nl), new.replace("\n", nl)
    if new in t:
        print("already", rel); return
    assert t.count(old) == 1, (rel, t.count(old), old[:60])
    p.write_bytes(t.replace(old, new).encode("latin-1"))
    print("ok", rel)


B = "TheForceEngine/TFE_RenderBackend/MiSTer/renderBackend.cpp"
rep(B, "\tstatic SDL_Surface* s_surface = nullptr;\n",
    "\tstatic SDL_Surface* s_surface = nullptr;\n"
    "#ifdef MISTER_PINEDRA\n"
    "\t// Pinedra: the 8-bit picture is kept in a surface of our own and goes to the screen as a 32-bit streaming\n"
    "\t// texture, which Pinedra's SDL2 scales on the GPU\n"
    "\tstatic SDL_Renderer* s_renderer = nullptr;\n"
    "\tstatic SDL_Texture* s_texture = nullptr;\n"
    "#endif\n")
rep(B, "\tstatic void getSurface()\n\t{\n\t\ts_surface = SDL_GetWindowSurface(s_window);\n",
    "\tstatic void getSurface()\n\t{\n"
    "#ifdef MISTER_PINEDRA\n"
    "\t\tif (s_surface) { SDL_FreeSurface(s_surface); }\n"
    "\t\tif (s_texture) { SDL_DestroyTexture(s_texture); }\n"
    "\t\ts_surface = SDL_CreateRGBSurfaceWithFormat(0, (int)s_virtualWidth, (int)s_virtualHeight, 8, SDL_PIXELFORMAT_INDEX8);\n"
    "\t\ts_texture = SDL_CreateTexture(s_renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, (int)s_virtualWidth, (int)s_virtualHeight);\n"
    "\t\tif (!s_texture) { TFE_System::logWrite(LOG_ERROR, \"RenderBackend\", \"No texture: %s\", SDL_GetError()); }\n"
    "#else\n"
    "\t\ts_surface = SDL_GetWindowSurface(s_window);\n"
    "#endif\n")
rep(B, "\t\ts_window = SDL_CreateWindow(state.name, SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,\n"
       "\t\t\ts_virtualWidth, s_virtualHeight, SDL_WINDOW_SHOWN);\n",
    "#ifdef MISTER_PINEDRA\n"
    "\t\ts_window = SDL_CreateWindow(state.name, SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, 640, 480, SDL_WINDOW_FULLSCREEN);\n"
    "\t\tif (s_window) { s_renderer = SDL_CreateRenderer(s_window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC); }\n"
    "\t\tif (s_window && !s_renderer)\n"
    "\t\t{\n"
    "\t\t\tTFE_System::logWrite(LOG_ERROR, \"RenderBackend\", \"No renderer: %s\", SDL_GetError());\n"
    "\t\t\treturn false;\n"
    "\t\t}\n"
    "#else\n"
    "\t\ts_window = SDL_CreateWindow(state.name, SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,\n"
    "\t\t\ts_virtualWidth, s_virtualHeight, SDL_WINDOW_SHOWN);\n"
    "#endif\n")
rep(B, "\t\t\tSDL_UpdateWindowSurface(s_window);\n",
    "#ifdef MISTER_PINEDRA\n"
    "\t\t\tvoid* pixels = nullptr;\n"
    "\t\t\tint pitch = 0;\n"
    "\t\t\tif (s_texture && SDL_LockTexture(s_texture, nullptr, &pixels, &pitch) == 0)\n"
    "\t\t\t{\n"
    "\t\t\t\tu32 lut[256];\n"
    "\t\t\t\tfor (s32 i = 0; i < 256; i++)\n"
    "\t\t\t\t{\n"
    "\t\t\t\t\tconst u32 c = s_paletteCpu[i]; // red in the low byte\n"
    "\t\t\t\t\tlut[i] = 0xff000000u | ((c & 0xff) << 16) | (c & 0xff00) | ((c >> 16) & 0xff);\n"
    "\t\t\t\t}\n"
    "\t\t\t\tfor (s32 y = 0; y < s_surface->h; y++)\n"
    "\t\t\t\t{\n"
    "\t\t\t\t\tconst u8* src = (const u8*)s_surface->pixels + y * s_surface->pitch;\n"
    "\t\t\t\t\tu32* dst = (u32*)((u8*)pixels + y * pitch);\n"
    "\t\t\t\t\tfor (s32 x = 0; x < s_surface->w; x++) { dst[x] = lut[src[x]]; }\n"
    "\t\t\t\t}\n"
    "\t\t\t\tSDL_UnlockTexture(s_texture);\n"
    "\t\t\t\tSDL_RenderCopy(s_renderer, s_texture, nullptr, nullptr);\n"
    "\t\t\t\tSDL_RenderPresent(s_renderer);\n"
    "\t\t\t}\n"
    "#else\n"
    "\t\t\tSDL_UpdateWindowSurface(s_window);\n"
    "#endif\n")
rep(B, "\t\ts32 w, h;\n\t\tSDL_GetWindowSize(s_window, &w, &h);\n\t\tif (w != (s32)s_virtualWidth || h != (s32)s_virtualHeight)\n\t\t{\n\t\t\tSDL_SetWindowSize(s_window, s_virtualWidth, s_virtualHeight);\n\t\t\tgetSurface();\n\t\t}\n",
    "#ifdef MISTER_PINEDRA\n"
    "\t\tif (!s_surface || s_surface->w != (s32)s_virtualWidth || s_surface->h != (s32)s_virtualHeight) { getSurface(); }\n"
    "#else\n"
    "\t\ts32 w, h;\n\t\tSDL_GetWindowSize(s_window, &w, &h);\n\t\tif (w != (s32)s_virtualWidth || h != (s32)s_virtualHeight)\n\t\t{\n\t\t\tSDL_SetWindowSize(s_window, s_virtualWidth, s_virtualHeight);\n\t\t\tgetSurface();\n\t\t}\n"
    "#endif\n")
# the shared SDL2 of the Pinedra runtime and the bridge library
rep("CMakeLists.txt",
    "\t\ttarget_link_libraries(tfe PRIVATE SDL2::SDL2-static ${CMAKE_DL_LIBS} Threads::Threads rt m)\n",
    "\t\tif(PINEDRA_MH_LIBRARY)\n"
    "\t\t\ttarget_compile_definitions(tfe PRIVATE MISTER_PINEDRA)\n"
    "\t\t\ttarget_link_libraries(tfe PRIVATE SDL2::SDL2 ${PINEDRA_MH_LIBRARY} ${CMAKE_DL_LIBS} Threads::Threads rt m)\n"
    "\t\telse()\n"
    "\t\t\ttarget_link_libraries(tfe PRIVATE SDL2::SDL2-static ${CMAKE_DL_LIBS} Threads::Threads rt m)\n"
    "\t\tendif()\n")
