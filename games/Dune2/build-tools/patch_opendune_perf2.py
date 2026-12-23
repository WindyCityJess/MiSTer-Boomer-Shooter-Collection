"""OpenDUNE on the MiSTer, third patch (2026-12-22, Jess: "Improve bottlenecks found in Dune II perf").
Runs after patch_opendune_perf.py; idempotent.

timer.c   Even timers. The timer signal comes every 8333 us (120 Hz) and Timer_InterruptRun() measured the time
          between two of them with a millisecond clock: 8000 or 9000 us. Video_Tick (every 16666 us, "call once")
          and Timer_Tick (the game's 60 Hz tick) are due at every second signal, and with those rounded times they
          came after two signals or after three (measured on the SS1: two video ticks up to 25 ms apart in every
          5 s of play, the pointer and the map scroll moving in uneven steps, frames handed to the core in the same
          field as the one before or a field late). Now the time between signals is taken in microseconds and a
          timer runs at the signal nearest to its due time (due within half a signal period), the remainder
          carried, so the mean rates are exactly what they were: 60 game ticks and 60 video ticks a second.
          MISTER_DUNE2_TIMER=0 gives the old arithmetic back, for comparing.
timer.c   No replay of a stalled callback. At start-up the first present waits 5.1 s in the hybrid library (the
          core's screen handover), inside Video_Tick, a timer callback. OpenDUNE then ran the 306 game ticks of that
          time at once. Measured: the intro's first step (2 s of black before the title, 120 ticks) had just begun
          and was over with 307 ticks when the wait ended, so the title animation started the moment the screen was
          handed over; and the text step after the title ran 4.25 s instead of 5.0 s. No picture was skipped: what
          was lost is the black lead-in and 0.75 s of that text step. A callback that
          takes over 100 ms (the longest in play is 3.4 ms) has its time taken out of the next signal's time; shorter
          delays are caught up as before. OFF unless MISTER_DUNE2_STALL=1 (Jess, 2026-12-22: with the rule the
          title comes 2 s later, 7 s after the start instead of 5, and nothing of the intro's pictures was lost
          without it). (With MISTER_DUNE2_TIMER=0 the old arithmetic is whole, replay included.)
cutscene.c  With the stats on, the start and the end of every animation step in real time and game ticks.
Measuring (off unless asked for):
MISTER_DUNE2_STATS=1   every 5 s one line on stderr: loop iterations and the longest one, game ticks (Timer_Tick,
                       60 a second nominal), video ticks (60 a second nominal), how many came over 20 ms after the
                       one before and the longest time between two, ticks with nothing to draw, presents (how many
                       were a palette change only, how many the whole screen, the mean dirty area, the times
                       between presents in four classes), the time to draw and to present, the time in the event
                       loop, s_timer_count warnings, the left stick's largest values and the pointer's place.
video/video_sdl2.c     the line itself, around Video_Tick() and Video_DrawScreen().
usage: patch_opendune_perf2.py <OpenDUNE tree>"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, 'src', rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read(); n = 0
    for old, new in pairs:
        if new in s: continue
        assert s.count(old) == 1, (rel, old[:70], s.count(old))
        s = s.replace(old, new); n += 1
    if n: open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched (perf2)' if n else 'already (perf2)')

# a tree that has the first version of this patch (2026-12-22, before the stall rule): its text cannot be upgraded in place
_t = open(os.path.join(root, 'src', 'timer.c'), encoding='utf-8', errors='surrogateescape').read()
if 's_mh_even' in _t and 'mh_call' not in _t:
    sys.exit('patch_opendune_perf2.py: the tree has the first version of this patch; in the tree run '
             '"git checkout -- src/timer.c src/video/video_sdl2.c" and build again')

# ---- cutscene.c: the animation steps for the stats
edit('cutscene.c', [
    ('static void GameLoop_PlayAnimation(const HouseAnimation_Animation *animation)\n{\n',
     'extern void MH_AnimStep(int step, const char *name, uint32 ticks, int end);   /* MiSTer (patch_opendune_perf2.py), timer.c */\n'
     'static void GameLoop_PlayAnimation(const HouseAnimation_Animation *animation)\n{\n'),
    ('\t\tDebug("GameLoop_PlayAnimation() %2d %-8.8s mode=%d flags=%03x\\n", animationStep, animation->string, mode, animation->flags & ~3);\n',
     '\t\tDebug("GameLoop_PlayAnimation() %2d %-8.8s mode=%d flags=%03x\\n", animationStep, animation->string, mode, animation->flags & ~3);\n'
     '\t\tMH_AnimStep(animationStep, animation->string, (uint32)animation->duration * 6, 0);\n'),
    ('\t\tanimationStep++;\n\t\tanimation++;\n\n\t\twhile (timeout2 > g_timerGUI) sleepIdle();\n',
     '\t\tMH_AnimStep(animationStep, NULL, 0, 1);\n'
     '\t\tanimationStep++;\n\t\tanimation++;\n\n\t\twhile (timeout2 > g_timerGUI) sleepIdle();\n'),
])

# ---- timer.c: counters, a microsecond clock, even timers
edit('timer.c', [
    ('static const uint32 s_timerSpeed = 1000000 / 120; /* Our timer runs at 120Hz */\n',
     'static const uint32 s_timerSpeed = 1000000 / 120; /* Our timer runs at 120Hz */\n'
     '\n/* MiSTer (patch_opendune_perf2.py): counters for the MISTER_DUNE2_STATS line (video_sdl2.c prints and clears them) */\n'
     'uint32 g_mh_st_loops = 0, g_mh_st_loopmax = 0, g_mh_st_gticks = 0, g_mh_st_warn = 0;\n'
     'static uint32 s_mh_leave_us = 0;\n'
     'static int s_mh_even = -1;        /* even timers (MISTER_DUNE2_TIMER=0: the old arithmetic) */\n'
     'static uint32 s_mh_last_us = 0;   /* the signal before, in microseconds */\n'
     'uint32 MH_Usec(void)\n{\n\tstruct timeval tv;\n\tgettimeofday(&tv, NULL);\n\treturn (uint32)tv.tv_sec * 1000000u + (uint32)tv.tv_usec;\n}\n'
     '\n/* MiSTer: a timer callback that itself stood still (the first present waits about 5 s in the hybrid library\n'
     ' * until the core hands the screen over) is time in which the game could not run. Replayed as game ticks, as\n'
     ' * the original does with every late signal, it made the story intro lose its first seconds. A callback that\n'
     ' * takes longer than MH_STALL_US has its whole time taken out of the next signal\'s time; anything shorter (the\n'
     ' * longest callback measured in play is 3.4 ms) is caught up exactly as before. Only with MISTER_DUNE2_STALL=1; replayed otherwise. */\n'
     '#define MH_STALL_US 100000u\n'
     'static int s_mh_stall = -1;\n'
     'static uint32 s_mh_skip_us = 0;\n'
     'static void mh_call(void (*cb)(void))\n{\n'
     '\tuint32 t0, d;\n'
     '\tif (s_mh_stall < 0) s_mh_stall = getenv("MISTER_DUNE2_STALL") != NULL && atoi(getenv("MISTER_DUNE2_STALL")) != 0;\n'
     '\tt0 = MH_Usec();\n\tcb();\n\td = MH_Usec() - t0;\n'
     '\tif (d > MH_STALL_US && d < 2000000000u) {\n'
     '\t\tif (s_mh_stall) s_mh_skip_us += d;\n'
     '\t\tfprintf(stderr, "mister: a timer callback took %u ms: %s\\n", (unsigned)(d / 1000),\n'
     '\t\t        s_mh_stall ? "that time is not replayed as game ticks" : "replayed as game ticks (MISTER_DUNE2_STALL=1 leaves it out)");\n'
     '\t}\n}\n'
     '\n/* MiSTer: MISTER_DUNE2_STATS=1, the start and the end of every step of an animation (the intro), in real time\n'
     ' * and in game ticks */\n'
     'void MH_AnimStep(int step, const char *name, uint32 ticks, int end)\n{\n'
     '\tstatic int on = -1;\n\tstatic uint32 t0 = 0, g0 = 0, planned = 0;\n'
     '\tif (on < 0) on = getenv("MISTER_DUNE2_STATS") != NULL;\n'
     '\tif (!on) return;\n'
     '\tif (!end) {\n'
     '\t\tt0 = MH_Usec(); g0 = g_timerGUI; planned = ticks;\n'
     '\t\tfprintf(stderr, "mister: dune2 animation step %d %.8s starts: planned %u ticks (%.1fs)\\n", step, name ? name : "", (unsigned)ticks, ticks / 60.0);\n'
     '\t} else {\n'
     '\t\tfprintf(stderr, "mister: dune2 animation step %d ended after %.2fs and %u ticks (planned %.1fs)\\n", step,\n'
     '\t\t        (MH_Usec() - t0) * 1e-6, (unsigned)(g_timerGUI - g0), planned / 60.0);\n'
     '\t}\n}\n'),
    ('#include <stdlib.h>\n', '#include <stdlib.h>\n#include <stdio.h>\n'),
    ('\tusec_delta = (new_time - s_timerLastTime) * 1000;\n\ts_timerLastTime = new_time;\n',
     '\tusec_delta = (new_time - s_timerLastTime) * 1000;\n\ts_timerLastTime = new_time;\n'
     '\t/* MiSTer: the time since the signal before in microseconds, not in whole milliseconds */\n'
     '\tif (s_mh_even < 0) s_mh_even = !(getenv("MISTER_DUNE2_TIMER") != NULL && atoi(getenv("MISTER_DUNE2_TIMER")) == 0);\n'
     '\tif (s_mh_even) {\n'
     '\t\tuint32 u = MH_Usec();\n'
     '\t\tif (u == 0) u = 1;\n'
     '\t\tif (s_mh_last_us != 0 && u - s_mh_last_us < 2000000000u) usec_delta = u - s_mh_last_us;\n'
     '\t\ts_mh_last_us = u;\n'
     '\t\tif (s_mh_skip_us != 0) {   /* a callback stood still: that time is not the game\'s */\n'
     '\t\t\tusec_delta = usec_delta > s_mh_skip_us ? usec_delta - s_mh_skip_us : 0;\n'
     '\t\t\ts_mh_skip_us = 0;\n'
     '\t\t}\n'
     '\t}\n'),
    ('\t\tif (node->usec_delay == 0) {\n\t\t\tnode->callback();\n\t\t\tcontinue;\n\t\t}\n',
     '\t\tif (node->usec_delay == 0) {\n\t\t\tnode->callback();\n\t\t\tcontinue;\n\t\t}\n'
     '\n\t\tif (s_mh_even) {\n'
     '\t\t\t/* MiSTer: a timer runs at the signal nearest to its due time; what is left over (it may be\n'
     '\t\t\t * negative: run a little early) is carried, so the mean rate stays exact */\n'
     '\t\t\tconst int32 half = (int32)(s_timerSpeed / 2);\n'
     '\t\t\tint32 left = (int32)node->usec_left - (int32)delta;\n'
     '\t\t\tint32 delay = (int32)node->usec_delay;\n'
     '\t\t\tvoid (*cb)(void) = node->callback;\n'
     '\t\t\tif (node->callonce) {\n'
     '\t\t\t\tif (left <= half) {\n'
     '\t\t\t\t\tdo left += delay; while (left <= half);\n'
     '\t\t\t\t\tnode->usec_left = (uint32)left;\n'
     '\t\t\t\t\tif (arg == 0) mh_call(cb);\n'
     '\t\t\t\t} else {\n'
     '\t\t\t\t\tnode->usec_left = (uint32)left;\n'
     '\t\t\t\t}\n'
     '\t\t\t} else {\n'
     '\t\t\t\tint n = 0;\n'
     '\t\t\t\twhile (left <= half) { left += delay; n++; }\n'
     '\t\t\t\tnode->usec_left = (uint32)left;\n'
     '\t\t\t\twhile (n-- > 0) mh_call(cb);\n'
     '\t\t\t}\n'
     '\t\t\tnode = &s_timerNodes[i];\n'
     '\t\t\tcontinue;\n'
     '\t\t}\n'),
    ('\tif ((s_timersActive & TIMER_GAME) != 0) g_timerGame++;\n\tg_timerInput++;\n',
     '\tif ((s_timersActive & TIMER_GAME) != 0) g_timerGame++;\n\tg_mh_st_gticks++;\n\tg_timerInput++;\n'),
    ('void SleepAndProcessBackgroundTasks(void)\n{\n\ts_mh_enter = Timer_GetTime();\n',
     'void SleepAndProcessBackgroundTasks(void)\n{\n\tuint32 mh_u = MH_Usec();\n\ts_mh_enter = Timer_GetTime();\n'
     '\tg_mh_st_loops++;\n\tif (s_mh_leave_us != 0 && mh_u - s_mh_leave_us > g_mh_st_loopmax) g_mh_st_loopmax = mh_u - s_mh_leave_us;\n'),
    ('\t\tWarning("s_timer_count = %d (the game loop %u ms, the timers %u ms)\\n", (int)s_timer_count,\n',
     '\t\tg_mh_st_warn++;\n\t\tWarning("s_timer_count = %d (the game loop %u ms, the timers %u ms)\\n", (int)s_timer_count,\n'),
    ('\t\tTimer_InterruptRun(1);\t/* don\'t run "callonce" timers */\n\t}\n\ts_mh_leave = Timer_GetTime();\n',
     '\t\tTimer_InterruptRun(1);\t/* don\'t run "callonce" timers */\n\t}\n\ts_mh_leave = Timer_GetTime();\n\ts_mh_leave_us = MH_Usec();\n'),
])

# ---- video/video_sdl2.c: the stats line
STATS = r'''
/* MiSTer (patch_opendune_perf2.py): MISTER_DUNE2_STATS=1, every 5 s one line on stderr saying where the time of
 * the video tick goes and how the frames come. Off: one test a tick. */
extern uint32 g_mh_st_loops, g_mh_st_loopmax, g_mh_st_gticks, g_mh_st_warn;
extern uint32 MH_Usec(void);
static struct {
	int on;
	uint32 start, tick_t0, last_tick, last_present;
	uint32 ticks, tick_late, clean, presents, pal_only, whole, area;
	uint32 draw_sum, draw_max, pres_sum, pres_max, ev_max, tick_apart_max, tick_max, pres_apart_max;
	uint32 apart[4];   /* presents under 12 ms after the one before, 12 to 21, 21 to 29, over 29 */
	int ax, ay;
} mh_st = { -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, { 0, 0, 0, 0 }, 0, 0 };

static void mh_stat_tick_enter(void)
{
	if (mh_st.on < 0) { mh_st.on = getenv("MISTER_DUNE2_STATS") != NULL; mh_st.start = MH_Usec(); }
	if (mh_st.on <= 0) return;
	mh_st.tick_t0 = MH_Usec();
	if (mh_st.last_tick != 0) {
		uint32 d = mh_st.tick_t0 - mh_st.last_tick;
		if (d > mh_st.tick_apart_max) mh_st.tick_apart_max = d;
		if (d > 20000) mh_st.tick_late++;
	}
	mh_st.last_tick = mh_st.tick_t0;
	mh_st.ticks++;
}

static void mh_stat_events_done(void)
{
	uint32 d;
	if (mh_st.on <= 0) return;
	d = MH_Usec() - mh_st.tick_t0;
	if (d > mh_st.ev_max) mh_st.ev_max = d;
}

/* before a draw: what kind of frame it is */
static void mh_stat_frame(void)
{
	struct dirty_area *a = GFX_Screen_GetDirtyArea(SCREEN_0);
	bool dirty = GFX_Screen_IsDirty(SCREEN_0);
	if (!dirty) mh_st.pal_only++;
	if (s_screen_needrepaint || a == NULL || (a->left == 0 && a->top == 0 && a->right >= SCREEN_WIDTH && a->bottom >= SCREEN_HEIGHT)) {
		mh_st.whole++; mh_st.area += SCREEN_WIDTH * SCREEN_HEIGHT;
	} else {
		mh_st.area += (uint32)(a->right - a->left) * (uint32)(a->bottom - a->top);
	}
}

static void mh_stat_presented(uint32 t0, uint32 t1)
{
	uint32 t2 = MH_Usec(), d;
	mh_st.presents++;
	d = t1 - t0; mh_st.draw_sum += d; if (d > mh_st.draw_max) mh_st.draw_max = d;
	d = t2 - t1; mh_st.pres_sum += d; if (d > mh_st.pres_max) mh_st.pres_max = d;
	if (mh_st.last_present != 0) {
		d = t2 - mh_st.last_present;
		if (d > mh_st.pres_apart_max) mh_st.pres_apart_max = d;
		mh_st.apart[d < 12000 ? 0 : d < 21000 ? 1 : d < 29000 ? 2 : 3]++;
	}
	mh_st.last_present = t2;
}

static void mh_stat_tick_leave(void)
{
	uint32 now, d;
	if (mh_st.on <= 0) return;
	now = MH_Usec();
	d = now - mh_st.tick_t0; if (d > mh_st.tick_max) mh_st.tick_max = d;
	if (now - mh_st.start < 5000000) return;
	fprintf(stderr, "mister: dune2 stats %.2fs: loop %u (longest %.1fms), game ticks %u, video ticks %u (over 20ms apart %u, longest apart %.1fms, longest %.1fms), "
	        "nothing to draw %u, presents %u (palette only %u, whole screen %u, mean area %u px; apart under 12ms %u, 12-21ms %u, 21-29ms %u, over 29ms %u, longest %.1fms), "
	        "draw mean %.2f max %.2fms, present mean %.2f max %.2fms, events max %.2fms, warnings %u, stick %d %d, pointer %d %d\n",
	        (now - mh_st.start) * 1e-6, (unsigned)g_mh_st_loops, g_mh_st_loopmax * 1e-3, (unsigned)g_mh_st_gticks,
	        (unsigned)mh_st.ticks, (unsigned)mh_st.tick_late, mh_st.tick_apart_max * 1e-3, mh_st.tick_max * 1e-3, (unsigned)mh_st.clean,
	        (unsigned)mh_st.presents, (unsigned)mh_st.pal_only, (unsigned)mh_st.whole,
	        (unsigned)(mh_st.presents ? mh_st.area / mh_st.presents : 0),
	        (unsigned)mh_st.apart[0], (unsigned)mh_st.apart[1], (unsigned)mh_st.apart[2], (unsigned)mh_st.apart[3], mh_st.pres_apart_max * 1e-3,
	        mh_st.presents ? mh_st.draw_sum * 1e-3 / mh_st.presents : 0.0, mh_st.draw_max * 1e-3,
	        mh_st.presents ? mh_st.pres_sum * 1e-3 / mh_st.presents : 0.0, mh_st.pres_max * 1e-3, mh_st.ev_max * 1e-3, (unsigned)g_mh_st_warn,
	        mh_st.ax, mh_st.ay, (int)s_mousePosX, (int)s_mousePosY);
	g_mh_st_loops = g_mh_st_loopmax = g_mh_st_gticks = g_mh_st_warn = 0;
	mh_st.ticks = mh_st.tick_late = mh_st.clean = mh_st.presents = mh_st.pal_only = mh_st.whole = mh_st.area = 0;
	mh_st.draw_sum = mh_st.draw_max = mh_st.pres_sum = mh_st.pres_max = mh_st.ev_max = 0;
	mh_st.tick_apart_max = mh_st.tick_max = mh_st.pres_apart_max = 0;
	mh_st.apart[0] = mh_st.apart[1] = mh_st.apart[2] = mh_st.apart[3] = 0;
	mh_st.ax = mh_st.ay = 0;
	mh_st.start = now;
}

/**
 * Callback wrapper for mouse actions.
 */
'''
edit('video/video_sdl2.c', [
    ('\n/**\n * Callback wrapper for mouse actions.\n */\n', STATS),
    ('\tif (x > -6000 && x < 6000) x = 0;\n',
     '\tif (mh_st.on > 0) { if (abs(x) > abs(mh_st.ax)) mh_st.ax = x; if (abs(y) > abs(mh_st.ay)) mh_st.ay = y; }\n'
     '\tif (x > -6000 && x < 6000) x = 0;\n'),
    ('static void Video_DrawScreen(void)\n{\n\tif (!GFX_Screen_IsDirty(SCREEN_0) && !s_screen_needrepaint) return;\n\n',
     'static void Video_DrawScreen(void)\n{\n\tuint32 mh_t0 = 0, mh_t1 = 0;\n'
     '\tif (!GFX_Screen_IsDirty(SCREEN_0) && !s_screen_needrepaint) { mh_st.clean++; return; }\n'
     '\tif (mh_st.on > 0) { mh_stat_frame(); mh_t0 = MH_Usec(); }\n\n'),
    ('\tSDL_RenderPresent(s_renderer);\n\tGFX_Screen_SetClean(SCREEN_0);\n',
     '\tif (mh_st.on > 0) mh_t1 = MH_Usec();\n\tSDL_RenderPresent(s_renderer);\n\tif (mh_st.on > 0) mh_stat_presented(mh_t0, mh_t1);\n\tGFX_Screen_SetClean(SCREEN_0);\n'),
    ('\ts_video_lock = true;\n\tmh_pad_tick();\n', '\ts_video_lock = true;\n\tmh_stat_tick_enter();\n\tmh_pad_tick();\n'),
    ('\tif (draw) {\n\t\tVideo_DrawScreen();\n\t}\n', '\tmh_stat_events_done();\n\tif (draw) {\n\t\tVideo_DrawScreen();\n\t}\n\tmh_stat_tick_leave();\n'),
])
edit('video/video_sdl2.c', [('#include <SDL.h>\n', '#include <stdio.h>\n#include <stdlib.h>\n#include <SDL.h>\n')])
