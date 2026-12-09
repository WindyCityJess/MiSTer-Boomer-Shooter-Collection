"""Taradino (fabiangreffrath/taradino, GPL-2.0, the CMake fork of rottexpr) for the MiSTer's jfSW hybrid core
(2026-11-25, Jess: "Create a new entry and build for Rise of the Triad (Taradino)"). The same MiSTer changes as
patch_rottmister.py / patch_rottcheats.py make to rottexpr, on Taradino's text (tabs, its own joystick code, the
malloc zone, SDL_mixer sound and a music-module interface):
  rt_in.c       the pad as keys (the PAD block of patch_rottmister.py, taken from that file: Fire/R2 Ctrl, Open
                Space, Jump Enter, Crouch Backspace, Next Weapon the number key, Use Item/L2 Right Shift, Map Tab,
                Menu Esc, Menu OK/Back Enter/Esc, d-pad arrows, left stick arrows/comma/period, right stick mouse
                look); the pad opened at the first event pump after the video is up, events matched by the pad's
                instance id. Taradino's own SDL joystick code stays (JoystickEnabled 0 in the config).
  rt_cfg.c      mouse look on.    winrott.c   320x200.    rt_main.c   autorun on, the Apogee logo skipped.
  modexlib.c    the software renderer asked for first (the hybrid SDL has no other; PRESENTVSYNC fails there).
  rt_debug.c    the jfSW core's OSD Cheats page (as patch_rottcheats.py): God Mode, Give All, Next Level.
  dukemusc.c    music module 1 = mister_music_tara.c (the core's MIDI synthesizer through jfaudiolib's driver, the
                objects linked by taradino_build.sh) in place of SDL_mixer's; the game's music volume reaches it.
  CMakeLists    the extra objects (MISTER_EXTRA_OBJS) and -lrt -ldl -lpthread; mister_crash.c (the crash reporter)
                and mister_music_tara.c copied into rott/ (CMake globs rott/*.c).
usage: patch_taradino_mister.py <taradino tree> <build-tools folder>   (idempotent)"""
import os, re, shutil, sys
root, tools = sys.argv[1], sys.argv[2]
src = os.path.join(root, 'rott')

def edit(rel, pairs, base=src):
    p = os.path.join(base, rel); s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read(); n = 0
    for old, new in pairs:
        # done already: the whole text, or its first line of its own (a later patch may have changed the rest)
        # the mark of an applied edit: the first line of the new text that is not in the old one and is not a bare
        # directive or brace ("#ifdef MISTER_HYBRID" or "{" are everywhere: such a mark skipped the edit, 2026-12-04)
        marker = next((l for l in new.splitlines() if l.strip() and l not in old and not l.strip().startswith('#')
                       and l.strip().strip('{}();') != ''), None)
        if new in s or (marker and marker in s): continue
        assert s.count(old) == 1, (rel, old[:60], s.count(old))
        s = s.replace(old, new); n += 1
    if n: open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched' if n else 'already')

# ---- the pad: the PAD block of patch_rottmister.py, with Taradino's mouse delta (INL_GetMouseDelta reads
# SDL_GetRelativeMouseState; the stick's look is added to it) and its Keystate[] kept in step
rott_patch = open(os.path.join(tools, 'patch_rottmister.py'), encoding='utf-8').read()
m = re.search(r"PAD = r'''(.*?)'''", rott_patch, re.S)
assert m, 'the PAD block of patch_rottmister.py'
PAD = m.group(1)
PAD = PAD.replace("    if (!(k & 0x80)) LastScan = k;", "    Keystate[k & 0x7f] = !(k & 0x80);\n    if (!(k & 0x80)) LastScan = k;")
assert 'Keystate[k & 0x7f]' in PAD
PAD = PAD.replace("static void mh_pad_look(void)\n{\n    int x, y;", "static int mh_look_dx, mh_look_dy;\nstatic void mh_pad_look(void)\n{\n    int x, y;")
PAD = PAD.replace("    sdl_mouse_delta_x += x / 1200;\n    sdl_mouse_delta_y += y / 2400;", "    mh_look_dx += x / 1200;\n    mh_look_dy += y / 2400;")
assert 'mh_look_dx +=' in PAD and 'sdl_mouse_delta' not in PAD

edit('rt_in.c', [
    ('static int root_sdl_event_filter(SDL_Event *event)\n{\n\tswitch (event->type)\n\t{\n',
     PAD + 'static int root_sdl_event_filter(SDL_Event *event)\n{\n\tif (mh_pad_event(event)) return 0;\n\tswitch (event->type)\n\t{\n'),
    ('\tSDL_Event event;\n\twhile (SDL_PollEvent(&event))\n\t\troot_sdl_event_filter(&event);\n',
     '\tSDL_Event event;\n\tmh_pad_init();   /* MiSTer: the pad shows up with the video, after IN_Startup */\n\twhile (SDL_PollEvent(&event))\n\t\troot_sdl_event_filter(&event);\n'),
    ('void INL_GetMouseDelta(int *x, int *y)\n{\n\tIN_PumpEvents();\n\n\tSDL_GetRelativeMouseState(x, y);\n}\n',
     'void INL_GetMouseDelta(int *x, int *y)\n{\n\tIN_PumpEvents();\n\n\tSDL_GetRelativeMouseState(x, y);\n'
     '\tmh_pad_look();   /* MiSTer: the right stick */\n\t*x += mh_look_dx; *y += mh_look_dy;\n\tmh_look_dx = mh_look_dy = 0;\n}\n'),
    ('\n\tIN_Started = true;\n}\n', '\n\tmh_pad_init();\n\tIN_Started = true;\n}\n'),
])
edit('rt_cfg.c', [('boolean usemouselook = 0;', 'boolean usemouselook = 1; /* MiSTer: the right stick */')])
edit('winrott.c', [('int iGLOBAL_SCREENWIDTH = 640;\t// bna', 'int iGLOBAL_SCREENWIDTH = 320;\t// bna; MiSTer: the game\'s own mode'),
                   ('int iGLOBAL_SCREENHEIGHT = 400; // bna', 'int iGLOBAL_SCREENHEIGHT = 200; // bna; MiSTer')])
edit('rt_main.c', [
    ('\tgamestate.autorun = 0;', '\tgamestate.autorun = 1; /* MiSTer: a pad game runs */'),
    ('\t\t\t//         ParticleIntro ();\n\t\t\tApogeeTitle();\n',
     '\t\t\t//         ParticleIntro ();\n\t\t\t/* MiSTer: the Apogee logo is skipped (Jess, 2026-11-24): straight to the title */\n'),
])
edit('modexlib.c', [
    ('\trenderer = SDL_CreateRenderer(screen, -1, SDL_RENDERER_PRESENTVSYNC);\n',
     '\trenderer = SDL_CreateRenderer(screen, -1, SDL_RENDERER_SOFTWARE); /* MiSTer: the hybrid SDL has only this one */\n'),
])

# ---- the OSD Cheats page (jfSW core: God Mode bit 33, No Clipping 34 [no equivalent], T56 Give All, T57 Next Level)
CHEATS = r'''
/* MiSTer (patch_taradino_mister.py): the jfSW core's OSD Cheats page. God Mode (bit 33) is followed when it
   changes (the game's own CHOJIN still toggles it between); the triggers do their thing once each time. No
   Clipping (bit 34): the game has no such cheat. */
#include <mister_hybrid.h>
static void MiSTerCheats(void)
{
	static int lastgod = -1;
	int god = (int)((MH_OSDStatus() >> 33) & 1);
	int clip = (int)((MH_OSDStatus() >> 34) & 1);
	int triggers = MH_OSDTriggers();

	if (demoplayback || demorecord)
		return;
	if (god != lastgod)
	{
		if ((lastgod >= 0 || god) && ((godmode != 0) != (god != 0)))
			DoGodMode();
		lastgod = god;
	}
	/* "No Clipping" (the core's label; the game has no such cheat): the fly powerup, mercury mode (FLYBOY), kept up
	   while the entry is on (Jess, 2026-11-25) */
	if (clip && !(PLAYER[0]->flags & FL_FLEET))
		DoMercuryModePowerup();
	/* the jfSW core's Rise of the Triad lines (menu-mask bit 2; WindyCityJess, 2026-12-04): the powerups kept up
	   while an entry is on (Dog, Shrooms, Elasto, God Powerup: bits 45..48), the fog as it stands (bit 50, LONDON /
	   NODNOL), Full Map revealed when its line goes on (bit 51, CARTIER) */
	{
		static int maskSet = 0, lastfog = -1, lastmap = -1;
		uint64_t st = MH_OSDStatus();
		int dog = (int)((st >> 45) & 1), shrooms = (int)((st >> 46) & 1), elasto = (int)((st >> 47) & 1);
		int godp = (int)((st >> 48) & 1), fog = (int)((st >> 50) & 1), map = (int)((st >> 51) & 1);
		if (!maskSet) { MH_SetMenuMask(1 << 2); maskSet = 1; }
		if (dog && !(PLAYER[0]->flags & FL_DOGMODE)) DoDogModePowerup();
		if (shrooms && !(PLAYER[0]->flags & FL_SHROOMS)) DoShroomsModePowerup();
		if (elasto && !(PLAYER[0]->flags & FL_ELASTO)) DoElastoModePowerup();
		if (godp && !(PLAYER[0]->flags & FL_GODMODE)) DoGodModePowerup();
		if (fog != lastfog) { if (lastfog >= 0 || fog) SetFog(fog != 0); lastfog = fog; }
		if (map != lastmap) { if (map) DoMapCheat(); lastmap = map; }
	}
	if (triggers & 1)
	{
		OutfitPlayer();
		DoItemCheat();
	}
	if (triggers & 2)
		EndLevel();
}

void CheckDebug(void)
{
	MiSTerCheats();
'''
edit('rt_debug.c', [('void CheckDebug(void)\n{\n', CHEATS)])

# ---- the music: module 1 is the core's synthesizer
edit('dukemusc.c', [
    ('#include "music.h"\n\nstatic music_module_t *music_modules[] = { NULL, &sdl_music_module,\n',
     '#include "music.h"\n\nextern music_module_t mister_music_module;   /* MiSTer: mister_music_tara.c, the core\'s MIDI synthesizer */\n'
     'extern void mister_music_setvolume(int volume);\n'
     'static music_module_t *music_modules[] = { NULL, &mister_music_module,   /* MiSTer: in place of sdl_music_module (no MIDI in this SDL_mixer) */\n'),
    ('\tfloat_music_volume = 8.0 * pow(volume / 255.0, 1.4);\n\tMix_VolumeMusic(volume >> 1); // convert 0-255 to 0-128.\n',
     '\tfloat_music_volume = 8.0 * pow(volume / 255.0, 1.4);\n\tMix_VolumeMusic(volume >> 1); // convert 0-255 to 0-128.\n\tmister_music_setvolume(volume);   /* MiSTer */\n'),
])
for f in ('mister_music_tara.c', 'mister_crash.c'):
    dst = os.path.join(src, f)
    srcf = os.path.join(tools, f) if os.path.exists(os.path.join(tools, f)) else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', 'shared', 'jf-mister-tools', f)
    if not os.path.exists(dst) or open(dst, 'rb').read() != open(srcf, 'rb').read():
        shutil.copyfile(srcf, dst); print(f, 'copied')
    else:
        print(f, 'already')

# ---- CMake: the extra objects and libraries
edit('CMakeLists.txt', [
    ('if(HAVE_LIBM)\n\ttarget_link_libraries(taradino PRIVATE m)\nendif()\n',
     'if(HAVE_LIBM)\n\ttarget_link_libraries(taradino PRIVATE m)\nendif()\n'
     '# MiSTer (patch_taradino_mister.py): jfaudiolib\'s music objects (MUSIC_* renamed JFA_*) and the libraries the\n'
     '# hybrid SDL needs; a static link, as the other ports\n'
     'if(MISTER_EXTRA_OBJS)\n\ttarget_sources(taradino PRIVATE ${MISTER_EXTRA_OBJS})\n\ttarget_link_libraries(taradino PRIVATE rt dl pthread)\nendif()\n'),
], base=root)
# the game's data check and logo on the purple screen (2026-12-08): patch_rottlogo.py, id ROTTTARA (set jfSW_ROTTTARA)
import subprocess
subprocess.check_call([sys.executable, os.path.join(tools, 'patch_rottlogo.py'), root, 'rott', 'ROTTTARA'])
