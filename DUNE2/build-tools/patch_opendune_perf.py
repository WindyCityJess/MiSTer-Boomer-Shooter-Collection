"""OpenDUNE on the MiSTer, second patch (2026-11-25, Jess: "performance improvements, the animations seem slow,
audio has a click at the start of each audio event"). Runs after patch_opendune_mister.py; idempotent.

audio/dsp_sdl.c  The hybrid SDL's device is 16-bit stereo at 44100 and SDL_OpenAudio(&spec, &spec) hands that
                 back, so s_spec is not the 8-bit spec the code asked for: the callback's 0x80 "silence" fill was
                 -32640 as 16-bit, a DC step at the end of every sound and through the pause after it (the click).
                 The fill is s_spec.silence now. The conversion of a VOC (8-bit mono, 7-22 kHz) to the device was
                 SDL_ConvertAudio's windowed-sinc resampler, tens of ms a voice on this ARM, in the game loop, at
                 the moment the sound starts (the s_timer_count warnings): a linear interpolation now, with a 2 ms
                 ramp in and out, and a log line when it still takes over 4 ms.
timer.c          The "s_timer_count = N" warning (the loop missed N timer ticks of 8.3 ms) says where the time
                 went: the game loop iteration before, or the timer callbacks (Video_Tick is the heavy one).
video_sdl2.c     At scale 1 the frame goes from the game's 8-bit screen straight into the RGB565 window surface
                 (a 256-entry table kept with the palette), the dirty rectangle only; the renderer's present then
                 hands the surface over. Before: palette lookup into a 32-bit texture, the software renderer's
                 32->16 blit of it into the window surface, then the present. An expose event marks the screen
                 for repaint instead of blitting the (now unused) texture.
usage: patch_opendune_perf.py <OpenDUNE tree>"""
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
    print(rel, 'patched' if n else 'already')

# ---- audio/dsp_sdl.c
RESAMPLE = r'''
/* MiSTer (patch_opendune_perf.py): the device is 16-bit stereo (the hybrid SDL, 44100): the VOC's 8-bit mono
 * samples linearly interpolated to it, a 2 ms ramp in and out (the first and last sample of a VOC are not always
 * at 0x80: a step there is a click). SDL_ConvertAudio's windowed-sinc resampler took tens of ms a voice on this
 * ARM, inside the game loop. The result swaps into s_data; the other buffer keeps the next VOC's input. */
static uint8 *s_data2 = NULL;
static uint32 s_dataLen2 = 0;

static bool DSP_ConvertAudio_Mister(uint32 freq)
{
	uint32 inLen = s_bufferLen, outFrames, i, step, pos, ramp;
	const uint8 *in;
	int16 *out;
	uint8 *tmp; uint32 tmpLen;

	if (s_spec.format != AUDIO_S16LSB || s_spec.channels != 2 || s_spec.freq == 0 || freq == 0 || inLen < 2) return false;
	step = (uint32)(((unsigned long long)freq << 16) / s_spec.freq);          /* input samples an output frame, 16.16 */
	if (step == 0) return false;
	outFrames = (uint32)(((unsigned long long)(inLen - 1) << 16) / step);
	if (outFrames == 0) return false;
	if (s_dataLen2 < outFrames * 4) {
		s_data2 = realloc(s_data2, outFrames * 4);
		s_dataLen2 = outFrames * 4;
	}
	in = s_data; out = (int16 *)s_data2;
	ramp = s_spec.freq / 500;
	if (ramp * 2 > outFrames) ramp = outFrames / 2;
	for (i = 0, pos = 0; i < outFrames; i++, pos += step) {
		uint32 idx = pos >> 16, frac = pos & 0xffff;
		int32 a = (int32)in[idx] - 128, b = (int32)in[idx + 1] - 128;
		int32 v = (a * (int32)(0x10000 - frac) + b * (int32)frac) >> 8;    /* -32768 .. 32512 */
		if (i < ramp) v = v * (int32)i / (int32)ramp;
		else if (outFrames - i <= ramp) v = v * (int32)(outFrames - i) / (int32)ramp;
		*out++ = (int16)v; *out++ = (int16)v;
	}
	tmp = s_data; s_data = s_data2; s_data2 = tmp;
	tmpLen = s_dataLen; s_dataLen = s_dataLen2; s_dataLen2 = tmpLen;
	s_bufferLen = outFrames * 4;
	return true;
}

static void DSP_ConvertAudio(uint32 freq)
{
	SDL_AudioCVT cvt;
	int r;

	if (DSP_ConvertAudio_Mister(freq)) return;
'''
edit('audio/dsp_sdl.c', [
    ('\t\tmemset(stream, 0x80, len);\t/* fill buffer with silence */\n',
     '\t\tmemset(stream, s_spec.silence, len);\t/* fill buffer with silence (MiSTer: the device format\'s, not 8-bit\'s) */\n'),
    ('\t\tmemset(stream + s_bufferLen, 0x80, len - s_bufferLen);\t/* fill buffer end with silence */\n',
     '\t\tmemset(stream + s_bufferLen, s_spec.silence, len - s_bufferLen);\t/* fill buffer end with silence */\n'),
    ('static void DSP_ConvertAudio(uint32 freq)\n{\n\tSDL_AudioCVT cvt;\n\tint r;\n\n\tr = SDL_BuildAudioCVT(',
     RESAMPLE + '\n\tr = SDL_BuildAudioCVT('),
    ('\tmemcpy(s_data, data + 6, s_bufferLen);\n\tDSP_ConvertAudio(1000000 / (256 - data[4]));\n',
     '\tmemcpy(s_data, data + 6, s_bufferLen);\n\t{\n\t\tUint32 t0 = SDL_GetTicks(), dt;\n\t\tDSP_ConvertAudio(1000000 / (256 - data[4]));\n'
     '\t\tdt = SDL_GetTicks() - t0;\n\t\tif (dt > 4) fprintf(stderr, "mister: DSP_Play: %u ms converting %u bytes\\n", (unsigned)dt, (unsigned)s_bufferLen);\n\t}\n'),
])
# stdio for the log line
edit('audio/dsp_sdl.c', [('#include <assert.h>\n#include <SDL.h>\n', '#include <assert.h>\n#include <stdio.h>\n#include <SDL.h>\n')])

# ---- timer.c: where a slow iteration spent its time
edit('timer.c', [
    ('static volatile sig_atomic_t s_timer_count = 0;\n#endif\n',
     'static volatile sig_atomic_t s_timer_count = 0;\n#endif\nstatic uint32 s_mh_leave = 0, s_mh_enter = 0, s_mh_timers = 0;   /* MiSTer: where a slow iteration spent its time */\n'),
    ('void SleepAndProcessBackgroundTasks(void)\n{\n\twhile (s_timer_count == 0) {\n',
     'void SleepAndProcessBackgroundTasks(void)\n{\n\ts_mh_enter = Timer_GetTime();\n\twhile (s_timer_count == 0) {\n'),
    ('\t\tWarning("s_timer_count = %d\\n", (int)s_timer_count);\n',
     '\t\tWarning("s_timer_count = %d (the game loop %u ms, the timers %u ms)\\n", (int)s_timer_count,\n'
     '\t\t        (unsigned)(s_mh_leave ? s_mh_enter - s_mh_leave : 0), (unsigned)s_mh_timers);\n'),
    ('\ts_timer_count = 0;\n\tTimer_InterruptRun(0);\n\tif(s_timer_count > 0) {\n',
     '\ts_timer_count = 0;\n\ts_mh_timers = Timer_GetTime();\n\tTimer_InterruptRun(0);\n\ts_mh_timers = Timer_GetTime() - s_mh_timers;\n\tif(s_timer_count > 0) {\n'),
    ('\t\tTimer_InterruptRun(1);\t/* don\'t run "callonce" timers */\n\t}\n}\n#endif /* _WIN32 */\n',
     '\t\tTimer_InterruptRun(1);\t/* don\'t run "callonce" timers */\n\t}\n\ts_mh_leave = Timer_GetTime();\n}\n#endif /* _WIN32 */\n'),
])

# ---- video/video_sdl2.c: the frame straight into the RGB565 window surface at scale 1
DIRECT = r'''
/* MiSTer (patch_opendune_perf.py): at scale 1 the 8-bit screen goes straight into the window surface (RGB565 on
 * the hybrid SDL), the dirty rectangle only; the software renderer's present hands that same surface to the
 * core. Saves the 32-bit texture fill and the renderer's 32->16 blit of the whole frame. */
static bool mh_direct_draw(void)
{
	SDL_Surface *win = SDL_GetWindowSurface(s_window);
	const uint8 *src = GFX_Screen_Get_ByIndex(SCREEN_0);
	struct dirty_area *area = GFX_Screen_GetDirtyArea(SCREEN_0);
	int x0 = 0, y0 = 0, x1 = SCREEN_WIDTH, y1 = SCREEN_HEIGHT, x, y;

	if (win == NULL || win->pixels == NULL || win->format->BytesPerPixel != 2 || win->w < SCREEN_WIDTH || win->h < SCREEN_HEIGHT) return false;
	src += (s_screenOffset << 2);
	if (!s_screen_needrepaint && area && (area->left > 0 || area->top > 0 || area->right < SCREEN_WIDTH || area->bottom < SCREEN_HEIGHT)) {
		x0 = area->left; y0 = area->top; x1 = area->right; y1 = area->bottom;
	}
	for (y = y0; y < y1; y++) {
		uint16 *d = (uint16 *)((uint8 *)win->pixels + y * win->pitch) + x0;
		const uint8 *s = src + y * SCREEN_WIDTH + x0;
		for (x = x0; x < x1; x++) *d++ = s_palette16[*s++];
	}
	return true;
}

static void Video_DrawScreen(void)
{
	if (!GFX_Screen_IsDirty(SCREEN_0) && !s_screen_needrepaint) return;

	if (s_screen_magnification == 1 && mh_direct_draw()) {
		/* drawn above; the present below hands the window surface over */
	} else if (s_screen_magnification == 1) {
'''
edit('video/video_sdl2.c', [
    ('static uint32 s_palette[256];\n', 'static uint32 s_palette[256];\nstatic uint16 s_palette16[256];   /* MiSTer: the same in RGB565 */\n'),
    ('\t\t             |  (((p[2] & 0x3F) * 0x41) >> 4); /* b */\n\t\tp += 3;\n',
     '\t\t             |  (((p[2] & 0x3F) * 0x41) >> 4); /* b */\n'
     '\t\ts_palette16[i] = (uint16)(((s_palette[i] >> 8) & 0xf800) | ((s_palette[i] >> 5) & 0x07e0) | ((s_palette[i] >> 3) & 0x001f));\n'
     '\t\tp += 3;\n'),
    ('static void Video_DrawScreen(void)\n{\n\tif (!GFX_Screen_IsDirty(SCREEN_0) && !s_screen_needrepaint) return;\n\n\tif (s_screen_magnification == 1) {\n',
     DIRECT),
    ('\t\t\t\tif (event.window.event == SDL_WINDOWEVENT_EXPOSED) {\n'
     '\t\t\t\t\t/* Clear area outside the 4:3 logical screen, if any */\n'
     '\t\t\t\t\tSDL_RenderClear(s_renderer);\n\n'
     '\t\t\t\t\tif (SDL_RenderCopy(s_renderer, s_texture, NULL, NULL)) {\n'
     '\t\t\t\t\t\tError("SDL_RenderCopy failed : %s\\n", SDL_GetError());\n'
     '\t\t\t\t\t}\n\n'
     '\t\t\t\t\tSDL_RenderPresent(s_renderer);\n'
     '\t\t\t\t\tdraw = false;\n'
     '\t\t\t\t}\n',
     '\t\t\t\tif (event.window.event == SDL_WINDOWEVENT_EXPOSED) {\n'
     '\t\t\t\t\ts_screen_needrepaint = true;   /* MiSTer: repainted below (the texture is not drawn at scale 1) */\n'
     '\t\t\t\t}\n'),
])
