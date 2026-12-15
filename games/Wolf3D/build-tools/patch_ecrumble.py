"""ECWolf (Wolfenstein 3D, Spear of Destiny) on the MiSTer: rumble (QOL.txt; WindyCityJess, written with AI
assistance, 2026-12-14). The ECWolf core has the OSD's rumble strength line, and the hybrid library scales every
MH_Rumble() by it, but the game never rumbled. These are Corridor 7's hooks (ec7wolf src/wl_agent.cpp, id_in.cpp):
  - the player hit: a strong pulse (220/0, 220 ms)
  - a shot fired: a light one (0/150, 110 ms)
  - a projectile thrown (the rocket launcher, the flame thrower): 120/200, 160 ms
held with MH_Rumble() and stopped by MisterRumbleTick(), called from IN_ProcessEvents() every frame.
Under MISTER_HYBRID. Idempotent. usage: patch_ecrumble.py <ecwolf tree, e.g. ~/ionfury/ECWolf_MiSTer/ecwolf>"""
import os, sys
root = os.path.join(sys.argv[1], 'src')

def edit(rel, pairs):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read(); n = 0
    nl = '\r\n' if '\r\n' in s else '\n'
    for old, new in pairs:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        if new in s:
            continue
        assert s.count(old) == 1, (rel, old[:70], s.count(old))
        s = s.replace(old, new); n += 1
    if n:
        open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched' if n else 'already')

HELPER = '''#include "scanner.h"

#ifdef MISTER_HYBRID
// MiSTer hybrid core: the pad's rumble (patch_ecrumble.py, Corridor 7's scheme). MH_Rumble() is the hybrid
// library's, linked in with the core's SDL2; the OSD's strength line scales it there.
#include <SDL.h>
extern "C" int MH_Rumble(int strong, int weak);
static Uint32 misterrumbleuntil = 0;
static int misterrumblestrong = 0, misterrumbleweak = 0;
void MisterRumble(int strong, int weak, int ms)
{
	if (strong < misterrumblestrong) strong = misterrumblestrong;
	if (weak < misterrumbleweak) weak = misterrumbleweak;
	misterrumblestrong = strong; misterrumbleweak = weak;
	misterrumbleuntil = SDL_GetTicks() + ms;
	MH_Rumble(strong, weak);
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
'''
edit('wl_agent.cpp', [
    ('#include "scanner.h"\n', HELPER),
    ('\tpoints = (points*gamestate.difficulty->DamageFactor)>>FRACBITS;\n',
     '\tpoints = (points*gamestate.difficulty->DamageFactor)>>FRACBITS;\n'
     '\tif(points > 0 && this == &players[ConsolePlayer])\n\t\tMisterRumble(220, 0, 220);   // MiSTer: hit\n'),
    ('\t\tPlaySoundLocActor(sound, self, self == players[ConsolePlayer].camera ? SD_WEAPONS : SD_GENERIC);\n',
     '\t\tPlaySoundLocActor(sound, self, self == players[ConsolePlayer].camera ? SD_WEAPONS : SD_GENERIC);\n'
     '\tif(player == &players[ConsolePlayer])\n\t\tMisterRumble(0, 150, 110);   // MiSTer: a shot\n'),
    ('\tAActor *newobj = AActor::Spawn(cls, newx, newy, 0, SPAWN_AllowReplacement);\n',
     '\tAActor *newobj = AActor::Spawn(cls, newx, newy, 0, SPAWN_AllowReplacement);\n'
     '\tif(self->player == &players[ConsolePlayer])\n\t\tMisterRumble(120, 200, 160);   // MiSTer: a projectile\n'),
])
edit('id_in.cpp', [
    ('void IN_ProcessEvents()\n{\n\tSDL_Event event;\n',
     '#ifdef MISTER_HYBRID\nvoid MisterRumbleTick(void);   // wl_agent.cpp (patch_ecrumble.py)\n#endif\n'
     'void IN_ProcessEvents()\n{\n\tSDL_Event event;\n#ifdef MISTER_HYBRID\n\tMisterRumbleTick();\n#endif\n'),
])
