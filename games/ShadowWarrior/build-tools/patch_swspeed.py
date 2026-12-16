"""Shadow Warrior (jfsw) on the MiSTer: the jfSW core's Cheats page lines Game Speed (bits 55:53: 100%, 150%, 200%, 50%,
75%) and Difficulty (bits 60:58: As chosen, 1-4; the same lines serve every game of the jfSW core that reads them,
claude-2f's xnengine and alienres too). QOL.txt "Fast-forward / turbo" and "Mid-game difficulty switching";
WindyCityJess, written with AI assistance, 2026-12-16.
  jfbuild sdlayer2.c: mistertimer (the game's clock from the core's fields) adds each step of the fields scaled by
    mister_game_speed(), a weak function (100) the game may define, so a change never makes the clock jump.
  Shadow Warrior: mister_game_speed() is the line's percentage while a level is played alone (no demo, no menu);
    the log says each change. Difficulty: a number picked in a game becomes Skill (0-3) with a message; a number
    past 4 is 4. Skill decides which enemies a level has and some of their strength, so the whole change shows from
    the next level.
Idempotent. usage: patch_swspeed.py <jfsw tree>"""
import os, sys
root = sys.argv[1]
TAG = 'patch_swspeed.py'

def edit(rel, old, new, done=None):   # done: this edit's own text (a file may get two edits)
    p = os.path.join(root, rel)
    s = open(p, encoding='latin1', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    if (done or TAG) in s:
        print(rel, 'already'); return
    old, new = old.replace('\n', nl), new.replace('\n', nl)
    assert s.count(old) == 1, (rel, s.count(old))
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
''')

edit('src/mister_port.c',
'''int MiSTer_CheatTriggers(void)
{''',
'''// the jfSW core's Game Speed (55:53) and Difficulty (60:58) lines (''' + TAG + ''', 2026-12-16)
int MiSTer_GameSpeedLine(void)
{
    return MH_IsOpen() ? MH_OSD_GAME_BITS(MH_OSDStatus(), 53, 3) : 0;
}

int MiSTer_DifficultyLine(void)
{
    return MH_IsOpen() ? MH_OSD_GAME_BITS(MH_OSDStatus(), 58, 3) : 0;
}

int MiSTer_CheatTriggers(void)
{''')

edit('src/cheats.c',
'''void MiSTer_Cheats(void)
    {''',
'''// Game Speed and Difficulty (''' + TAG + ''', 2026-12-16)
int MiSTer_GameSpeedLine(void);
int MiSTer_DifficultyLine(void);
extern BOOL UsingMenus, InGame;
extern short Skill;

int mister_game_speed(void)        // jfbuild's mistertimer: the game's clock in percent
    {
    static const int percent[8] = { 100, 150, 200, 50, 75, 100, 100, 100 };
    static int last = 100;
    int pct = (CommEnabled || DemoMode || DemoPlaying || UsingMenus || !InGame)
              ? 100 : percent[MiSTer_GameSpeedLine() & 7];

    if (pct != last)
        {
        printf("mister: game speed %d%%\\n", pct);
        fflush(stdout);
        last = pct;
        }
    return pct;
    }

static void MiSTer_Difficulty(void)
    {
    static int last = -1;
    int want = MiSTer_DifficultyLine();

    if (last < 0)
        last = want;                // the setting the game started with is no change
    if (want == last)
        return;
    last = want;
    if (want == 0 || want > 5)
        return;                     // As chosen
    Skill = want > 4 ? 3 : want - 1;
    sprintf(ds, "DIFFICULTY: %s", SkillNames[Skill]);
    PutStringInfo(Player + myconnectindex, ds);
    }

void MiSTer_Cheats(void)
    {''', 'int mister_game_speed(void)')

edit('src/cheats.c',
'''    if (CommEnabled || DemoMode || DemoPlaying)
        return;

    if (god != lastgod || god)''',
'''    if (CommEnabled || DemoMode || DemoPlaying)
        return;
    MiSTer_Difficulty();            // ''' + TAG + '''

    if (god != lastgod || god)''', 'MiSTer_Difficulty();            //')
