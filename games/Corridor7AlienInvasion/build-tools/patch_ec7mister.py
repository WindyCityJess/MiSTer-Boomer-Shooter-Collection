"""EC7Wolf (Corridor 7 on ECWolf) for the MiSTer hybrid ECWolf core: the video
and startup changes of ItsDanik's ecwolf "mister" branch (sdlvideo.cpp,
v_video.cpp, posix/i_main.cpp), as #ifdef MISTER_HYBRID hunks. The game's own
MiSTer features (frame pacing, 240-line layout, OSD cheats, game picker) are
not carried over: the plain SDL2 game runs on the core through the hybrid SDL2
drivers. usage: patch_ec7mister.py <EC7Wolf tree>"""
import os, sys
root = sys.argv[1]
def edit(rel, pairs):
    p = os.path.join(root, rel); s = open(p, encoding='utf-8', errors='replace', newline='').read(); crlf = '\r\n' in s
    for old, new in pairs:
        if crlf: old, new = old.replace('\n', '\r\n'), new.replace('\n', '\r\n')
        if new in s: continue
        assert s.count(old) == 1, f'{rel}: {old[:60]!r} x{s.count(old)}'
        s = s.replace(old, new)
    open(p, 'w', encoding='utf-8', newline='').write(s); print('patched', rel)
edit('src/posix/i_main.cpp', [
    ('''#include <cstdlib>
''', '''#include <cstdio>
#include <cstdlib>
'''),
    ('''	setenv("LC_NUMERIC", "C", 1);
''', '''	setenv("LC_NUMERIC", "C", 1);

#ifdef MISTER_HYBRID
	// The output is the log file the launcher keeps: have it complete if the
	// game is killed
	setvbuf(stdout, NULL, _IOLBF, 0);
#endif
'''),
])
edit('src/sdlvideo.cpp', [
    ('''	if (SDL_InitSubSystem (SDL_INIT_VIDEO) < 0)
''', '''#ifdef MISTER_HYBRID
	// the window surface the hybrid driver gives is the paletted picture the core scans out
	SDL_SetHint ("SDL_MISTER_VIDEO_FORMAT", "INDEX8");
#endif

	if (SDL_InitSubSystem (SDL_INIT_VIDEO) < 0)
'''),
    ('''#define vid_forcesurface 0
#endif
''', '''#ifdef MISTER_HYBRID
// The window surface is the paletted picture the FPGA core scans out
#define vid_forcesurface 1
#else
#define vid_forcesurface 0
#endif
#endif
'''),
    ('''	{ 320, 200 },
	{ 320, 240 },
	{ 400, 225 },	// 16:9
''', '''	{ 320, 200 },
#ifdef MISTER_HYBRID
	// the video modes of the core
	{ 640, 200 },
	{ 320, 240 },
	{ 640, 240 }
#else
	{ 320, 240 },
	{ 400, 225 },	// 16:9
'''),
    ('''	{ 5120, 2880 }
};
''', '''	{ 5120, 2880 }
#endif
};
'''),
    ('''	NotPaletted = false;
	FlashAmount = 0;
''', '''	NotPaletted = false;
	FlashAmount = 0;

#ifdef MISTER_HYBRID
	// The size of the window picks the core's video mode: never the size of
	// the desktop
	fullscreen = false;
#endif
'''),
    ('''	if (IsFullscreen ())
	{
		int w, h;
		SDL_GetWindowSize (Screen, &w, &h);
''', '''	if (IsFullscreen () && Renderer)
	{
		int w, h;
		SDL_GetWindowSize (Screen, &w, &h);
'''),
])
edit('src/sdlvideo.cpp', [
    ('''void SDLFB::SetFullscreen (bool fullscreen)
{
''', '''void SDLFB::SetFullscreen (bool fullscreen)
{
#ifdef MISTER_HYBRID
	fullscreen = false;
#endif
'''),
])
edit('src/v_video.cpp', [
    ('''	int cx1, cy1, cx2, cy2;

	ratio = CheckRatio(realwidth, realheight);
''', '''	int cx1, cy1, cx2, cy2;

#ifdef MISTER_HYBRID
	// The screen is 4:3 at every resolution of the core, 640x200 included:
	// the pixels are not square and the two factors have nothing to do with
	// each other
	*cleanx = MAX(realwidth / designwidth, 1);
	*cleany = MAX(realheight / designheight, 1);
	if (_cx1 != NULL)	*_cx1 = *cleanx;
	if (_cx2 != NULL)	*_cx2 = *cleanx;
	return;
#endif

	ratio = CheckRatio(realwidth, realheight);
'''),
])
print('EC7Wolf MiSTer hunks OK')

# Rumble (2026-11-17): the pad's motors through the hybrid library that lives
# inside the core's SDL2 (MH_Rumble is exported by libSDL2.a), the way the
# jfSW ports do it: a short pulse on every shot, a longer one on damage, kept
# alive once a frame from the input poll and stopped when its time is up.
edit('src/wl_agent.cpp', [
    ('''#include "scanner.h"
''', '''#include "scanner.h"

#ifdef MISTER_HYBRID
// MiSTer hybrid core: the pad's rumble (jfSW ports' scheme). MH_Rumble() is
// the hybrid library's, linked in with the core's SDL2.
#include <SDL.h>
extern "C" int MH_Rumble(int strong, int weak);
static Uint32 misterrumbleuntil = 0;
static int misterrumblestrong = 0, misterrumbleweak = 0;
void MisterRumble(int strong, int weak, int ms)
{
	static int said = 0;
	int any;
	if (strong < misterrumblestrong) strong = misterrumblestrong;
	if (weak < misterrumbleweak) weak = misterrumbleweak;
	misterrumblestrong = strong; misterrumbleweak = weak;
	misterrumbleuntil = SDL_GetTicks() + ms;
	any = MH_Rumble(strong, weak);
	if (!said) {
		said = 1;
		printf("mister: rumble %d/%d for %d ms: %s\\n", strong, weak, ms, any ? "a pad with rumble" : "no pad with rumble");
	}
}
void MisterRumbleTick(void)
{
	if (!misterrumbleuntil) return;
	if ((Sint32)(SDL_GetTicks() - misterrumbleuntil) >= 0) {
		misterrumblestrong = misterrumbleweak = 0;
		misterrumbleuntil = 0;
		MH_Rumble(0, 0);
	} else {
		MH_Rumble(misterrumblestrong, misterrumbleweak);
	}
}
#else
#define MisterRumble(strong, weak, ms) ((void)0)
#endif
'''),
    ('''	else
		PlaySoundLocActor(sound, self, self == players[ConsolePlayer].camera ? SD_WEAPONS : SD_GENERIC);

	if(self->MeleeState)
''', '''	else
		PlaySoundLocActor(sound, self, self == players[ConsolePlayer].camera ? SD_WEAPONS : SD_GENERIC);
	if(player == &players[ConsolePlayer])
		MisterRumble(0, 150, 110);

	if(self->MeleeState)
'''),
    ('''	AActor *newobj = AActor::Spawn(cls, newx, newy, 0, SPAWN_AllowReplacement);
''', '''	AActor *newobj = AActor::Spawn(cls, newx, newy, 0, SPAWN_AllowReplacement);
	if(self->player == &players[ConsolePlayer])
		MisterRumble(120, 200, 160);
'''),
    ('''	points = (points*gamestate.difficulty->DamageFactor)>>FRACBITS;
''', '''	points = (points*gamestate.difficulty->DamageFactor)>>FRACBITS;
	if(points > 0 && this == &players[ConsolePlayer])
		MisterRumble(220, 0, 220);
'''),
])
edit('src/id_in.cpp', [
    ('''void IN_ProcessEvents()
{
	SDL_Event event;
''', '''#ifdef MISTER_HYBRID
void MisterRumbleTick(void);
#endif
void IN_ProcessEvents()
{
	SDL_Event event;
#ifdef MISTER_HYBRID
	MisterRumbleTick();
#endif
'''),
])
# Corridor 7's own weapons fire through A_C7GunAttack, not A_GunAttack
edit('src/wl_agent.cpp', [
    ('''		player->c7MuzzleFlashTics = 5;
		++player->levelShotsFired;
''', '''		player->c7MuzzleFlashTics = 5;
		++player->levelShotsFired;
		if(player == &players[ConsolePlayer])
			MisterRumble(0, 150, 110);
'''),
])
