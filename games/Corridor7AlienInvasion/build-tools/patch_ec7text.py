"""EC7Wolf on the MiSTer (2026-11-19 00:30, Jess: "Menu Text in Corridor 7 is very hard
to read"; and Start did not open the menu in play): three hunks under MISTER_HYBRID.
1. The Corridor 7 menu (c7_menu.cpp) draws TrueType text sized by the screen height
   against an 800-line design: 26-px items came out 7 pixels tall on 200 lines, and the
   core's 640x200 / 640x240 pixels are 2 to 2.4 times taller than wide, so the letters
   were narrow as well. On a screen of 240 lines or less the text sizes scale against
   600 lines (items 9 px, values 8, headers at least 6) and the TrueType rasteriser
   draws every glyph column twice (g_ttXStretch, v_ttf.cpp) when a pixel is at least
   twice as tall as wide; widths follow. The layout (rows, rules, columns) is unchanged.
2. Start (the core's Menu button, SDL joystick button 7 on the hybrid driver) opens the
   menu: id_in.cpp routed only SDL_CONTROLLER_BUTTON_START to bt_esc, and the hybrid pad
   is a plain SDL joystick; a joystick-bound bt_esc from ec7wolf.cfg is dropped by the
   input finalization (wl_play.cpp, escAsked reads the local UI sample). Button 7 is kept as a
   press (IN_MiSTerMenuPressed) that the menu check in CheckKeys consumes: the command sample
   is rebuilt every tic and the check runs once a frame, so a pulse in the sample was lost.
   The button is no longer a bindable one.
usage: patch_ec7text.py <EC7Wolf tree>  (idempotent; run after patch_ec7module.py)"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, rel); s = open(p, encoding='utf-8', errors='replace', newline='').read(); crlf = '\r\n' in s
    for old, new in pairs:
        if crlf: old, new = old.replace('\n', '\r\n'), new.replace('\n', '\r\n')
        # done already: the whole text, or its first line of its own (a later patch may have changed the rest)
        # the mark of an applied edit: the first line of the new text that is not in the old one and is not a bare
        # directive or brace ("#ifdef MISTER_HYBRID" or "{" are everywhere: such a mark skipped the edit, 2026-12-04)
        marker = next((l for l in new.splitlines() if l.strip() and l not in old and not l.strip().startswith('#')
                       and l.strip().strip('{}();') != ''), None)
        if new in s or (marker and marker in s): continue
        assert s.count(old) == 1, f'{rel}: {old[:70]!r} x{s.count(old)}'
        s = s.replace(old, new)
    open(p, 'w', encoding='utf-8', newline='').write(s); print('patched', rel)

edit('src/v_ttf.h', [
    ('''int V_TTTextWidth(FTTFont *font, int pixelHeight, const char *text);''',
     '''int V_TTTextWidth(FTTFont *font, int pixelHeight, const char *text);
// MiSTer: every glyph column drawn this many times (2 on the 640x200 and 640x240
// screens, whose pixels are at least twice as tall as wide); widths follow
extern int g_ttXStretch;'''),
])

edit('src/v_ttf.cpp', [
    ('''int V_TTTextWidth(FTTFont *font, int pixelHeight, const char *text)
{
	if(font == NULL || !font->IsOk() || text == NULL)
		return 0;

	SizedFace *sf = font->GetSize(pixelHeight);
	int width = 0;
	for(const char *p = text;*p;++p)
	{
		Glyph *g = font->GetGlyph(sf, (unsigned char)*p);
		if(g == NULL)
			continue;
		width += g->advance;
		if(p[1])
			width += font->Kern((unsigned char)p[0], (unsigned char)p[1], sf->scale);
''', '''int g_ttXStretch = 1;

int V_TTTextWidth(FTTFont *font, int pixelHeight, const char *text)
{
	if(font == NULL || !font->IsOk() || text == NULL)
		return 0;

	SizedFace *sf = font->GetSize(pixelHeight);
	int width = 0;
	for(const char *p = text;*p;++p)
	{
		Glyph *g = font->GetGlyph(sf, (unsigned char)*p);
		if(g == NULL)
			continue;
		width += g->advance * g_ttXStretch;
		if(p[1])
			width += font->Kern((unsigned char)p[0], (unsigned char)p[1], sf->scale) * g_ttXStretch;
'''),
    ('''		if(gl->w > 0 && gl->h > 0)
		{
			const int gx = pen + gl->xoff;
			const int gy = baseline + gl->yoff;
			for(int row = 0;row < gl->h;++row)
			{
				const int dy = gy + row;
				if(dy < 0 || dy >= ch)
					continue;
				const BYTE *src = &gl->cover[row * gl->w];
				BYTE *dst = buffer + dy * pitch;
				for(int col = 0;col < gl->w;++col)
				{
					const int a = src[col];
					if(a == 0)
						continue;
					const int dx = gx + col;
					if(dx < 0 || dx >= cw)
						continue;
					const int bucket = (a * (kBuckets - 1) + 127) / 255;
					dst[dx] = blend->map[bucket][dst[dx]];
				}
			}
		}

		pen += gl->advance;
		if(p[1])
			pen += font->Kern((unsigned char)p[0], (unsigned char)p[1], sf->scale);
''', '''		const int xs = g_ttXStretch > 1 ? g_ttXStretch : 1;
		if(gl->w > 0 && gl->h > 0)
		{
			const int gx = pen + gl->xoff * xs;
			const int gy = baseline + gl->yoff;
			for(int row = 0;row < gl->h;++row)
			{
				const int dy = gy + row;
				if(dy < 0 || dy >= ch)
					continue;
				const BYTE *src = &gl->cover[row * gl->w];
				BYTE *dst = buffer + dy * pitch;
				for(int col = 0;col < gl->w;++col)
				{
					const int a = src[col];
					if(a == 0)
						continue;
					const int bucket = (a * (kBuckets - 1) + 127) / 255;
					for(int k = 0;k < xs;++k)
					{
						const int dx = gx + col * xs + k;
						if(dx < 0 || dx >= cw)
							continue;
						dst[dx] = blend->map[bucket][dst[dx]];
					}
				}
			}
		}

		pen += gl->advance * xs;
		if(p[1])
			pen += font->Kern((unsigned char)p[0], (unsigned char)p[1], sf->scale) * xs;
'''),
])

edit('src/c7_menu.cpp', [
    ('''	int Scaled(double designPx)
	{
		const int px = (int)(designPx * SCREENHEIGHT / kDesignH + 0.5);
		return px < 1 ? 1 : px;
	}
''', '''	int Scaled(double designPx)
	{
		const int px = (int)(designPx * SCREENHEIGHT / kDesignH + 0.5);
		return px < 1 ? 1 : px;
	}

	// MiSTer: a text size on a screen of 240 lines or less (the core's modes) scales
	// against 600 lines instead of the 800 of the design, at least 6 pixels: the items
	// are 9 pixels tall on 200 lines (7 before). The layout keeps Scaled().
	int TextPx(double designPx)
	{
#ifdef MISTER_HYBRID
		if(SCREENHEIGHT <= 240)
		{
			const int px = (int)(designPx * SCREENHEIGHT / 600.0 + 0.5);
			return px < 6 ? 6 : px;
		}
#endif
		return Scaled(designPx);
	}

	// MiSTer: the glyph columns are doubled when a pixel of the screen is at least
	// twice as tall as wide (640x200, 640x240 shown 4:3)
	void SetTextStretch()
	{
#ifdef MISTER_HYBRID
		g_ttXStretch = (SCREENWIDTH * 3 >= SCREENHEIGHT * 4 * 2) ? 2 : 1;
#endif
	}
'''),
    ('''		const int titleSize = Scaled(54);''', '''		const int titleSize = TextPx(54);'''),
    ('''		V_TTDrawText(g_regular, Scaled(13), labelX + Scaled(3), ty + Scaled(62),''',
     '''		V_TTDrawText(g_regular, TextPx(13), labelX + Scaled(3), ty + Scaled(62),'''),
    ('''		V_TTDrawText(g_bold, Scaled(30), labelX, hy, head,''', '''		V_TTDrawText(g_bold, TextPx(30), labelX, hy, head,'''),
    ('''	const int textSize = isMain ? Scaled(26) : Scaled(23);
	const int valueSize = isMain ? Scaled(24) : Scaled(21);''',
     '''	const int textSize = isMain ? TextPx(26) : TextPx(23);
	const int valueSize = isMain ? TextPx(24) : TextPx(21);'''),
    ('''			V_TTDrawText(g_bold, Scaled(13), labelX, sy, head,''', '''			V_TTDrawText(g_bold, TextPx(13), labelX, sy, head,'''),
    ('''			const int hw = V_TTTextWidth(g_bold, Scaled(13), head);''', '''			const int hw = V_TTTextWidth(g_bold, TextPx(13), head);'''),
])

# the stretch is set whenever the menu draws (the resolution can change from the OSD)
edit('src/c7_menu.cpp', [
    ('''	if(menu == NULL || !LoadFonts() || screen == NULL)
		return false;
''', '''	if(menu == NULL || !LoadFonts() || screen == NULL)
		return false;
	SetTextStretch();
'''),
])

edit('src/id_in.h', [
    ('''int IN_JoyButtons (void);''', '''int IN_JoyButtons (void);
#ifdef MISTER_HYBRID
bool IN_MiSTerMenuPressed();   // the core's Menu button, pressed since the last call
#endif'''),
])

edit('src/wl_play.cpp', [
    ('''	const bool escAsked = Command::LocalUi().buttonstate[bt_esc] &&
		!Command::LocalUi().buttonheld[bt_esc];
''', '''#ifdef MISTER_HYBRID
	// The core's Menu button (Start) opens the menu like Esc. The press is taken here,
	// not through the command sample: the sample is rebuilt every tic and this check
	// runs once a frame, so a one-tic pulse in it was overwritten before it was read.
	const bool escAsked = (Command::LocalUi().buttonstate[bt_esc] &&
		!Command::LocalUi().buttonheld[bt_esc]) || IN_MiSTerMenuPressed();
	if(getenv("EC7_PADLOG") && escAsked) fprintf(stderr, "ec7 pad: menu asked\\n");
#else
	const bool escAsked = Command::LocalUi().buttonstate[bt_esc] &&
		!Command::LocalUi().buttonheld[bt_esc];
#endif
'''),
])

ORIG_JOY = '''	int res = 0;
	int i;
	for(i = 0; i < JoyNumButtons && i < 32; i++)
		res |= SDL_JoystickGetButton(Joystick, i) << i;
'''
V1_JOY = ORIG_JOY + '''#ifdef MISTER_HYBRID
	// The core's Menu button (Start, joystick button 7 on the hybrid driver) opens the
	// menu the way SDL_CONTROLLER_BUTTON_START does above: through bt_esc of the local
	// sample (a bt_esc bound in the cfg is dropped by the input finalization), and it is
	// not a bindable button
	if(res & (1 << 7))
	{
		control[ConsolePlayer].buttonstate[bt_esc] = true;
		res &= ~(1 << 7);
	}
#endif
'''
edit('src/id_in.cpp', [
    ('''int IN_JoyButtons()
{''', '''#ifdef MISTER_HYBRID
// The core's Menu button, pressed since the last call (IN_JoyButtons sets it)
static bool g_misterMenuEdge = false;
bool IN_MiSTerMenuPressed()
{
	const bool r = g_misterMenuEdge;
	g_misterMenuEdge = false;
	return r;
}
#endif

int IN_JoyButtons()
{'''),
    (V1_JOY, ORIG_JOY),   # the first version of this hunk (without the log) is taken back first
    (ORIG_JOY, '''	int res = 0;
	int i;
	for(i = 0; i < JoyNumButtons && i < 32; i++)
		res |= SDL_JoystickGetButton(Joystick, i) << i;
#ifdef MISTER_HYBRID
	// The core's Menu button (Start, joystick button 7 on the hybrid driver) opens the
	// menu the way SDL_CONTROLLER_BUTTON_START does above: through bt_esc of the local
	// sample (a bt_esc bound in the cfg is dropped by the input finalization), and it is
	// not a bindable button
	// On the press only, kept for PollJoystickButtons (wl_play.cpp): the raw buttons are
	// polled once before the tic clears its command, so a bt_esc set here was read as
	// held and the menu never opened
	{
		static int menuWas = 0;
		const int menuNow = (res >> 7) & 1;
		if(menuNow && !menuWas)
		{
			g_misterMenuEdge = true;
			if(getenv("EC7_PADLOG")) fprintf(stderr, "ec7 pad: menu press edge\\n");
		}
		menuWas = menuNow;
		res &= ~(1 << 7);
	}
	{
		// EC7_PADLOG=1: the raw joystick buttons to the log when they change (the pad test)
		static int logOn = -1, last = -1;
		if(logOn < 0) logOn = getenv("EC7_PADLOG") ? 1 : 0;
		if(logOn && res != last) { fprintf(stderr, "ec7 pad: joystick buttons %x\\n", res); last = res; }
	}
#endif
'''),
])
print('EC7Wolf menu text + Start OK')
