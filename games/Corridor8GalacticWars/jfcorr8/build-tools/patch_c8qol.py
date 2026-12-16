"""Corridor 8 on the MiSTer: the jfSW core's Game Speed (bits 55:53: 100%, 150%, 200%, 50%, 75%) and Difficulty
(bits 60:58: As chosen, 1-5) lines (QOL.txt "Fast-forward / turbo", "Mid-game difficulty switching"; WindyCityJess,
written with AI assistance, 2026-12-16; claude-ac asked for this side of its game).
  jfbuild sdlayer2.c: mistertimer adds each step of the fields scaled by mister_game_speed(), a weak function (100)
    the game defines; a change never makes the clock jump (as Shadow Warrior's, patch_swspeed.py).
  corr7gam.c: mister_game_speed() is the line's percentage while a mission is played (playingGameFlag, no menu, not
    the demo behind the title menu); Difficulty: a number picked on the OSD becomes curSkill (CORPORAL..PRESIDENT)
    with a message, at once; GAM_scanMap removes sprites by skill when a map is loaded, so the enemies follow from
    the next map. The game has no view bob (its camera is the sprite's height less a constant): the core's View Bob
    line does nothing here.
Runs before patch_c8rename.py (corr7 names). Idempotent. usage: patch_c8qol.py <jfcorr8 tree>"""
import os, sys
root = sys.argv[1]
TAG = 'patch_c8qol.py'

def edit(rel, old, new, done):
    p = os.path.join(root, rel)
    s = open(p, encoding='latin1', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    if done in s:
        print(rel, 'already'); return
    old, new = old.replace('\n', nl), new.replace('\n', nl)
    assert s.count(old) == 1, (rel, old[:50], s.count(old))
    open(p, 'w', encoding='latin1', newline='').write(s.replace(old, new))
    print(rel, 'patched')

edit('jfbuild/src/sdlayer2.c',
'''static Uint64 mistertimer(void)
{
	Uint32 fields = misterfield() - timerfieldbase;
	return (((Uint64)fields * timerticspersec * MISTER_FIELD_NUM) << 16) / MISTER_FIELD_DEN;
}
''',
'''// the game's speed in percent (''' + TAG + ''', 2026-12-16): a game defines it to run its clock faster or slower
int mister_game_speed(void) __attribute__((weak));
int mister_game_speed(void) { return 100; }

static Uint64 mistertimer(void)
{
	// each step of the fields scaled by the game's speed, so a change of it never makes the clock jump
	static Uint32 lastfields, lastbase = 0xFFFFFFFFu;
	static Uint64 num;   // ticks * 65536 * MISTER_FIELD_DEN * 100
	Uint32 fields = misterfield() - timerfieldbase;

	if (timerfieldbase != lastbase) {
		lastbase = timerfieldbase;
		lastfields = 0;
		num = 0;
	}
	num += (((Uint64)(fields - lastfields) * timerticspersec * MISTER_FIELD_NUM) << 16) * (Uint64)mister_game_speed();
	lastfields = fields;
	return num / ((Uint64)MISTER_FIELD_DEN * 100);
}
''', 'int mister_game_speed(void) __attribute__((weak));')

edit('src/corr7gam.c',
'''#ifdef MISTER_HYBRID
void mistercheats(void); // below: the core's OSD Cheats page
#endif
''',
'''#ifdef MISTER_HYBRID
void mistercheats(void); // below: the core's OSD Cheats page
#include "mister_hybrid.h"
extern int inMenuFlag;
extern int c8DemoPlaying __attribute__((weak));

// the jfSW core's Game Speed line, 55:53 (''' + TAG + ''', 2026-12-16): jfbuild's mistertimer asks every step
int mister_game_speed(void)
{
     static const int percent[8] = { 100, 150, 200, 50, 75, 100, 100, 100 };
     static int last = 100;
     int pct = 100;

     if (MH_IsOpen() && playingGameFlag && !inMenuFlag && gameType == GAMETYPE_SINGLE
         && !(&c8DemoPlaying && c8DemoPlaying)) {
          pct = percent[MH_OSD_GAME_BITS(MH_OSDStatus(), 53, 3) & 7];
     }
     if (pct != last) {
          printf("mister: game speed %d%%\\n", pct);
          fflush(stdout);
          last = pct;
     }
     return pct;
}

// the jfSW core's Difficulty line, 60:58: a number picked during a mission becomes curSkill, once
static void misterdifficulty(void)
{
     static const char *const names[5] = { "CORPORAL", "LIEUTENANT", "CAPTAIN", "MAJOR", "PRESIDENT" };
     static int last = -1;
     int want = MH_IsOpen() ? MH_OSD_GAME_BITS(MH_OSDStatus(), 58, 3) : 0;

     if (last < 0) {
          last = want;             // the setting the game started with is no change
     }
     if (want == last || !playingGameFlag || gameType != GAMETYPE_SINGLE || (&c8DemoPlaying && c8DemoPlaying)) {
          return;
     }
     last = want;
     if (want < 1 || want > 5) {
          return;                  // As chosen
     }
     curSkill = want - 1;
     EFF_displayMessage("DIFFICULTY: %s", (char *)names[curSkill]);
}
#endif
''', 'int mister_game_speed(void)')

edit('src/corr7gam.c',
'''#ifdef MISTER_HYBRID
     mistercheats();
#endif
''',
'''#ifdef MISTER_HYBRID
     mistercheats();
     misterdifficulty();   // ''' + TAG + '''
#endif
''', 'misterdifficulty();   //')
